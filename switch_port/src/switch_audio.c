/*
 * Switch audio: the Android backend's 42060 Hz mixer ring and linear
 * resampler, fed to Horizon's audout service at 48000 Hz.
 *
 * The game mixes 701 stereo frames per 60 Hz frame on its own thread.  A
 * feeder thread resamples to the device rate and keeps a few 1024-frame
 * audout buffers in flight.  This mirrors smbr-nx's audout feeder and keeps
 * the Android ring/drift logic.
 */
#include <switch.h>

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>

#include "3ds_audio.h"
#include "3ds_platform.h"

#define RING_FRAMES 8192u
#define RING_MASK (RING_FRAMES - 1u)
#define TARGET_FRAMES (CTR_AUDIO_TARGET_DEPTH * 701.0f)
#define OUT_FRAMES 1024u
#define OUT_BYTES (OUT_FRAMES * 2u * sizeof(int16_t))
#define BUFFERS 4
#define TRIM 0.0025f
#define TRIM_MAX 0.0100f

typedef struct {
    AudioOutBuffer buffer;
    int16_t *data;
    bool busy;
} OutBuffer;

static int16_t sRing[RING_FRAMES * 2];
static atomic_uint sWritten, sRead;
static OutBuffer sOut[BUFFERS];
static Thread sFeeder;
static atomic_bool sQuit;
static atomic_bool sPaused;
static bool sStarted;
static float sPhase;
static unsigned sOutRate = 48000;
static CtrAudioStats sStats;

/* Feeder health, written by the feeder thread and logged every 10 s by the
 * game thread (CtrAudio_Queue): short buffers (the ring ran dry), times every
 * buffer was in flight, the longest gap between two appends and the lowest
 * ring depth seen, in 701-frame game frames. */
static atomic_uint sStatShort, sStatNoSlot, sStatAppendFail, sStatMaxGapUs, sStatMinAvail;
static u64 sLastAppendTick;
CtrAudioStats *CtrAudio_Stats(void) { return &sStats; }

static void reclaim(void) {
    for (;;) {
        AudioOutBuffer *released = NULL;
        u32 count = 0;
        if (R_FAILED(audoutGetReleasedAudioOutBuffer(&released, &count)) || released == NULL) {
            break;
        }
        for (int i = 0; i < BUFFERS; ++i) {
            if (&sOut[i].buffer == released) {
                sOut[i].busy = false;
                break;
            }
        }
        if (count <= 1) {
            break;
        }
    }
}

static void Feeder(void *arg) {
    (void)arg;
    while (!atomic_load_explicit(&sQuit, memory_order_acquire)) {
        if (atomic_load_explicit(&sPaused, memory_order_acquire)) {
            svcSleepThread(5000000ULL);
            continue;
        }

        reclaim();
        int slot = -1;
        for (int i = 0; i < BUFFERS; ++i) {
            if (!sOut[i].busy) {
                slot = i;
                break;
            }
        }
        if (slot < 0) {
            atomic_fetch_add_explicit(&sStatNoSlot, 1, memory_order_relaxed);
            svcSleepThread(1000000ULL);
            continue;
        }

        unsigned read = atomic_load_explicit(&sRead, memory_order_acquire);
        unsigned written = atomic_load_explicit(&sWritten, memory_order_acquire);
        unsigned avail = written - read;
        {
            const unsigned lo = atomic_load_explicit(&sStatMinAvail, memory_order_relaxed);
            if (avail < lo) {
                atomic_store_explicit(&sStatMinAvail, avail, memory_order_relaxed);
            }
        }
        /* Whole buffers only, with a cushion in the ring.  The game thread
         * delivers 701 frames per game frame; a hitch in it must not reach the
         * device.  So a buffer is made only once the ring holds a whole buffer
         * plus one game frame (two when nothing is playing: re-priming after
         * an underrun), and the rate servo aims a frame above that.  The game
         * runs at 59.73 Hz and the mixer assumes 60, so the servo must be able
         * to slow the device side by about half a percent. */
        const float baseStep = (float)CTR_AUDIO_SAMPLE_RATE / (float)sOutRate;
        const unsigned need = (unsigned)((float)OUT_FRAMES * baseStep * 1.02f) + 3u;
        bool playing = false;
        for (int i = 0; i < BUFFERS; ++i) {
            if (sOut[i].busy) {
                playing = true;
                break;
            }
        }
        {
            static bool sPrevPlaying;
            if (sPrevPlaying && !playing) {
                /* Every buffer finished before the next was ready: an underrun. */
                atomic_fetch_add_explicit(&sStatShort, 1, memory_order_relaxed);
            }
            sPrevPlaying = playing;
        }
        const unsigned gate = need + (playing ? 701u : 1402u);
        if (avail < gate) {
            svcSleepThread(500000ULL);
            continue;
        }
        const float trim = ((float)avail - (float)(need + 1402u)) / 701.0f * 0.010f;
        const float clamped = trim > 0.02f ? 0.02f : trim < -0.02f ? -0.02f : trim;
        const float step = baseStep * (1.0f + clamped);
        int frames = 0;
        int16_t *out = sOut[slot].data;

        while (frames < (int)OUT_FRAMES && avail >= 2) {
            const int16_t *a = &sRing[(read & RING_MASK) * 2];
            const int16_t *b = &sRing[((read + 1) & RING_MASK) * 2];
            out[frames * 2 + 0] = (int16_t)(a[0] + (b[0] - a[0]) * sPhase);
            out[frames * 2 + 1] = (int16_t)(a[1] + (b[1] - a[1]) * sPhase);
            sPhase += step;
            while (sPhase >= 1.0f && avail >= 2) {
                sPhase -= 1.0f;
                ++read;
                --avail;
            }
            ++frames;
        }
        atomic_store_explicit(&sRead, read, memory_order_release);

        if (frames == 0) {
            svcSleepThread(1000000ULL);
            continue;
        }
        if (frames < (int)OUT_FRAMES) {
            atomic_fetch_add_explicit(&sStatShort, 1, memory_order_relaxed);
        }

        sOut[slot].buffer.data_size = (u64)frames * 2u * sizeof(int16_t);
        sOut[slot].buffer.data_offset = 0;
        sOut[slot].buffer.next = NULL;
        const Result rc = audoutAppendAudioOutBuffer(&sOut[slot].buffer);
        {
            const u64 now_tick = armGetSystemTick();
            if (sLastAppendTick) {
                const unsigned gap = (unsigned)(armTicksToNs(now_tick - sLastAppendTick) / 1000ULL);
                if (gap > atomic_load_explicit(&sStatMaxGapUs, memory_order_relaxed)) {
                    atomic_store_explicit(&sStatMaxGapUs, gap, memory_order_relaxed);
                }
            }
            sLastAppendTick = now_tick;
        }
        if (R_SUCCEEDED(rc)) {
            sOut[slot].busy = true;
            sStats.rateHz = (float)sOutRate / step;
        } else {
            ++sStats.drops;
            atomic_fetch_add_explicit(&sStatAppendFail, 1, memory_order_relaxed);
        }
    }
}

static bool OpenAudio(void) {
    Result rc = audoutInitialize();
    if (R_FAILED(rc)) {
        CtrLog_Write(CTR_LOG_AUDIO, "audoutInitialize: 0x%08x", rc);
        return false;
    }

    rc = audoutStartAudioOut();
    if (R_FAILED(rc)) {
        CtrLog_Write(CTR_LOG_AUDIO, "audoutStartAudioOut: 0x%08x", rc);
        audoutExit();
        return false;
    }
    sOutRate = audoutGetSampleRate();
    const u32 channels = audoutGetChannelCount();
    const PcmFormat format = audoutGetPcmFormat();
    if (sOutRate == 0) {
        sOutRate = 48000;
    }

    for (int i = 0; i < BUFFERS; ++i) {
        memset(&sOut[i], 0, sizeof(sOut[i]));
        sOut[i].data = memalign(0x1000, OUT_BYTES);
        if (!sOut[i].data) {
            CtrLog_Write(CTR_LOG_AUDIO, "audio: out of memory");
            audoutExit();
            return false;
        }
        memset(sOut[i].data, 0, OUT_BYTES);
        sOut[i].buffer.buffer = sOut[i].data;
        sOut[i].buffer.buffer_size = OUT_BYTES;
        sOut[i].buffer.data_size = 0;
        sOut[i].buffer.data_offset = 0;
        sOut[i].buffer.next = NULL;
    }

    CtrLog_Write(CTR_LOG_AUDIO, "audout: %u Hz, %u channels (format %d), mixer %d Hz",
                 sOutRate, channels, (int)format, CTR_AUDIO_SAMPLE_RATE);
    return true;
}

bool CtrAudio_Init(void) {
    if (!OpenAudio()) {
        return false;
    }
    atomic_store(&sQuit, false);
    atomic_store(&sPaused, false);
    atomic_store(&sStatMinAvail, 0xFFFFFFFFu);
    /* libnx threadCreate, as smbr-nx's audout feeder: no newlib pthread
     * state before the engine has initialized its own heap and TLS. */
    if (R_FAILED(threadCreate(&sFeeder, Feeder, NULL, NULL, 64 * 1024, 0x2C, -2))
        || R_FAILED(threadStart(&sFeeder))) {
        CtrLog_Write(CTR_LOG_AUDIO, "audio: feeder thread failed");
        audoutExit();
        return false;
    }
    sStarted = true;
    return true;
}

void CtrAudio_Shutdown(void) {
    if (!sStarted) {
        return;
    }
    atomic_store(&sQuit, true);
    threadWaitForExit(&sFeeder);
    threadClose(&sFeeder);
    sStarted = false;
    audoutStopAudioOut();
    for (int i = 0; i < BUFFERS; ++i) {
        free(sOut[i].data);
        sOut[i].data = NULL;
    }
    audoutExit();
}

void AndroidAudio_SetPaused(bool paused) {
    atomic_store(&sPaused, paused);
}

void CtrAudio_Queue(const int32_t *interleaved, int frames) {
    if (!sStarted || !interleaved || frames <= 0) {
        return;
    }
    unsigned written = atomic_load_explicit(&sWritten, memory_order_relaxed);
    const unsigned read = atomic_load_explicit(&sRead, memory_order_acquire);
    unsigned room = RING_FRAMES - 1u - (written - read);
    if ((unsigned)frames > room) {
        ++sStats.drops;
        return;
    }

    int32_t peak = 0;
    for (int i = 0; i < frames; ++i) {
        int16_t *dst = &sRing[((written + (unsigned)i) & RING_MASK) * 2];
        for (int c = 0; c < 2; ++c) {
            int32_t sample = (interleaved[i * 2 + c] + 128) >> 8;
            if (sample > 32767) sample = 32767;
            else if (sample < -32768) sample = -32768;
            dst[c] = (int16_t)sample;
            const int32_t magnitude = sample < 0 ? -sample : sample;
            if (magnitude > peak) peak = magnitude;
        }
    }
    atomic_store_explicit(&sWritten, written + (unsigned)frames, memory_order_release);
    ++sStats.frames;
    if (sStats.frames % 600u == 0) {
        const unsigned minAvail = atomic_exchange(&sStatMinAvail, 0xFFFFFFFFu);
        CtrLog_Write(CTR_LOG_AUDIO,
                     "feeder 10 s: short buffers %u, all in flight %u, append failures %u, longest gap %u us, "
                     "lowest ring %u frames (%.1f game frames), ring drops %u",
                     atomic_exchange(&sStatShort, 0), atomic_exchange(&sStatNoSlot, 0),
                     atomic_exchange(&sStatAppendFail, 0), atomic_exchange(&sStatMaxGapUs, 0),
                     minAvail == 0xFFFFFFFFu ? 0u : minAvail,
                     minAvail == 0xFFFFFFFFu ? 0.0 : (double)minAvail / 701.0, (unsigned)sStats.drops);
    }
    sStats.lowest = (written + (unsigned)frames - read) / 701u;
    (void)peak;
}

bool CtrAudio_StartWorker(void (*mix)(void)) { (void)mix; return false; }
bool CtrAudio_Kick(void) { return false; }
void CtrAudio_SetClock(bool on) { (void)on; }
void CtrAudio_LockSound(void) {}
void CtrAudio_UnlockSound(void) {}
