/*
 * The one libnx facility the 3DS-compatible shim needs without including
 * switch.h: the virtual counter.  libnx implements armGetSystemTick the same
 * way; keeping it in its own unit avoids pulling switch/types.h (whose Result
 * is u32) into sources that use the 3DS shim's Result (s32).
 */
#include <errno.h>
#include <malloc.h>
#include <stddef.h>
#include <stdint.h>

/* Everything above this unit (engine timers, frame pacing, log timestamps,
 * libnx's armTicksToNs) assumes the counter runs at 19.2 MHz.  The Switch 2
 * counter does not, so ticks are rescaled to a virtual 19.2 MHz clock. */
#define ASSUMED_FREQ 19200000ULL
extern void svcSleepThread(int64_t nano);

static volatile uint64_t sRealFreq = ASSUMED_FREQ;
uint64_t g_arm_cntfrq = 0;   /* what cntfrq_el0 said */
uint64_t g_arm_measured = 0; /* what a kernel-timed sleep measured */

static inline uint64_t rawTick(void) {
    uint64_t tick;
    /* libnx uses the physical counter; the virtual counter can be disabled
     * for user mode on Horizon.  This is the same instruction libnx's
     * armGetSystemTick emits. */
    __asm__ volatile("mrs %0, cntpct_el0" : "=r"(tick));
    return tick;
}

uint64_t armGetSystemTick(void) {
    const uint64_t tick = rawTick();
    const uint64_t freq = sRealFreq;
    if (freq == ASSUMED_FREQ) {
        return tick;
    }
    return (tick / freq) * ASSUMED_FREQ + (tick % freq) * ASSUMED_FREQ / freq;
}

/* Call once, early, from the main thread before timing matters. */
void switch_arm_calibrate(void) {
    uint64_t cnt;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(cnt));
    g_arm_cntfrq = cnt;

    /* The kernel sleeps in real nanoseconds, so ticks across a sleep give the
     * true counter rate (a little low: sleeps overshoot). */
    const uint64_t t0 = rawTick();
    svcSleepThread(500000000LL);
    const uint64_t t1 = rawTick();
    g_arm_measured = (t1 - t0) * 2ULL;

    uint64_t chosen = ASSUMED_FREQ;
    if (cnt >= 1000000ULL && cnt != ASSUMED_FREQ) {
        chosen = cnt;
    } else if (g_arm_measured > ASSUMED_FREQ * 115 / 100 || g_arm_measured < ASSUMED_FREQ * 85 / 100) {
        chosen = g_arm_measured;
    }
    sRealFreq = chosen;
}

uint64_t switch_arm_freq(void) { return sRealFreq; }

/* devkitA64's newlib does not export posix_memalign; the GLES pool allocator
 * in android_c3d.c uses it.  Keep the same alignment and error contract. */
int posix_memalign(void **memptr, size_t alignment, size_t size) {
    if (alignment < sizeof(void *) || (alignment & (alignment - 1)) != 0) {
        return EINVAL;
    }
    void *ptr = memalign(alignment, size);
    if (ptr == NULL) {
        return ENOMEM;
    }
    *memptr = ptr;
    return 0;
}
