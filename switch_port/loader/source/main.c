/*
 * Emerald NX two-stage loader.
 *
 * hbloader maps NROs with virtmemFindCodeMemory, which can return an address
 * above 4 GiB. Emerald keeps 32-bit addresses in its data, so this loader
 * reserves a low range (128 MiB..2 GiB), maps emerald-game.nro there with
 * svcMapProcessCodeMemory, provides a low heap/stack through the homebrew ABI,
 * and jumps to the game entrypoint.
 *
 * Based on nx-hbloader's loadNro (MIT) and toniisound/smbr-nx's so_util.
 */
#include <switch.h>
#include <kaihen.h>

#include <inttypes.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "jump.h"

#define APP_DIR "sdmc:/switch/emerald-nx2"
#define GAME_NRO APP_DIR "/emerald-game.nro"
#define LOADER_LOG APP_DIR "/loader.log"

#define LOW_START 0x08000000ULL
#define LOW_END 0x80000000ULL
#define PAGE 0x1000ULL
/* GPU buffers come out of the game heap too: 1080p needs more than 256 MiB.
 * The minimum is the fallback where the loader cannot get the larger block. */
#define HEAP_SIZE (512ULL * 1024ULL * 1024ULL)
#define HEAP_SIZE_MIN (256ULL * 1024ULL * 1024ULL)
#define STACK_SIZE (8ULL * 1024ULL * 1024ULL)

static FILE *g_log;
static u8 sSavedTls[0x100];

static void log_line(const char *fmt, ...) {
    va_list args;
    if (g_log) {
        va_start(args, fmt);
        vfprintf(g_log, fmt, args);
        va_end(args);
        fputc('\n', g_log);
        fflush(g_log);
    }
}

static void fail(const char *fmt, ...) {
    va_list args;
    if (g_log) {
        va_start(args, fmt);
        vfprintf(g_log, fmt, args);
        va_end(args);
        fputc('\n', g_log);
        fflush(g_log);
    }
    svcSleepThread(5'000'000'000ULL);
    svcExitProcess();
}

static uint64_t align_up(uint64_t value, uint64_t alignment) {
    return (value + alignment - 1) & ~(alignment - 1);
}

static void *find_low_gap(size_t size) {
    uint64_t addr = LOW_START;
    while (addr < LOW_END) {
        MemoryInfo info;
        u32 page_info = 0;
        if (R_FAILED(svcQueryMemory(&info, &page_info, addr))) {
            return NULL;
        }
        const uint64_t region_end = info.addr + info.size;
        if (region_end <= addr) {
            return NULL;
        }
        if (info.type == MemType_Unmapped) {
            uint64_t start = info.addr < LOW_START ? LOW_START : info.addr;
            start = align_up(start, PAGE);
            if (start + size <= region_end) {
                return (void *)(uintptr_t)start;
            }
        }
        addr = region_end;
    }
    return NULL;
}

/*
 * Switch 2 / kaiHEN: the privileged svcMapProcessCodeMemory and
 * svcSetProcessMemoryPermission are not available to homebrew, so the image is
 * mapped by RO (kaihenMapJitImage) at an address chosen here.  RO takes the
 * pages of `source` (they are inaccessible until unmapped) and maps them at
 * `destination` with the per-range permissions; pages no range covers are R.
 */
static void *map_low(void *source, size_t size, const KaihenJitImageRange *ranges,
                     size_t num_ranges, const char *what) {
    if ((size & (PAGE - 1)) != 0 || size == 0) {
        fail("loader: %s size is not page aligned", what);
    }

    log_line("loader: mapping %s (%" PRIu64 " bytes, %" PRIu64 " ranges)...", what,
             (uint64_t)size, (uint64_t)num_ranges);
    armDCacheFlush(source, size);

    virtmemLock();
    void *destination = find_low_gap(size);
    VirtmemReservation *reservation = destination ? virtmemAddReservation(destination, size) : NULL;
    virtmemUnlock();
    if (!destination || !reservation) {
        fail("loader: no low address gap for %s (%" PRIu64 " bytes)", what, (uint64_t)size);
    }
    log_line("loader: %s destination %p", what, destination);

    Result rc = kaihenMapJitImage(destination, source, size, ranges, num_ranges);
    if (R_FAILED(rc)) {
        fail("loader: kaihenMapJitImage(%s) at %p failed: 0x%08x (module %u, desc %u)", what,
             destination, rc, R_MODULE(rc), R_DESCRIPTION(rc));
    }
    log_line("loader: %s at %p (%" PRIu64 " bytes)", what, destination, (uint64_t)size);
    return destination;
}

static void *load_nro_file(const char *path, size_t *out_total, NroHeader *out_header) {
    FILE *file = fopen(path, "rb");
    if (!file) {
        fail("loader: cannot open %s", path);
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        fail("loader: cannot seek %s", path);
    }
    const long file_size = ftell(file);
    NroStart start;
    NroHeader header;
    if (file_size < (long)(sizeof(NroStart) + sizeof(NroHeader))) {
        fclose(file);
        fail("loader: %s is too small", path);
    }
    rewind(file);
    if (fread(&start, 1, sizeof(start), file) != sizeof(start) ||
        fread(&header, 1, sizeof(header), file) != sizeof(header)) {
        fclose(file);
        fail("loader: short read on %s header", path);
    }
    (void)start;
    if (header.magic != NROHEADER_MAGIC) {
        fclose(file);
        fail("loader: %s is not an NRO (magic 0x%08x)", path, header.magic);
    }
    if (header.size < sizeof(NroStart) + sizeof(NroHeader) ||
        (size_t)file_size < (size_t)header.size) {
        fclose(file);
        fail("loader: %s is truncated (image %u, file %ld)", path, header.size, file_size);
    }

    /* Only header.size bytes belong to the image; the icon/NACP and any other
     * NRO assets follow it and must not end up in the bss area. */
    const size_t total = (size_t)align_up((uint64_t)header.size + header.bss_size, PAGE);
    void *buffer = aligned_alloc(PAGE, total);
    if (!buffer) {
        fclose(file);
        fail("loader: out of memory for %s", path);
    }
    memset(buffer, 0, total);
    rewind(file);
    if (fread(buffer, 1, (size_t)header.size, file) != (size_t)header.size) {
        free(buffer);
        fclose(file);
        fail("loader: short read on %s", path);
    }
    fclose(file);

    *out_total = total;
    *out_header = header;
    log_line("loader: %s: file %ld, image %u, bss %u, total %" PRIu64,
             path, file_size, header.size, header.bss_size, (uint64_t)total);
    return buffer;
}

void switch_after_game(void) {
    log_line("loader: game returned; ending the process to keep hbloader safe");
    fflush(g_log);
    svcExitProcess();
}

/*
 * NRO segment permissions, following smbr-nx's so_util: the kernel never
 * allows a W -> X transition on code memory, so set every executable page RX
 * first, straight from the freshly mapped state, then every other page RW.
 * A page map (rather than three independent ranges) also covers the padding
 * between segments and a segment that shares a page with the next one.
 */
enum { PAGE_RW = 0, PAGE_RX = 1, PAGE_R = 2 };

static void mark_pages(uint8_t *kind, size_t num_pages, uint64_t offset, uint64_t size,
                       uint8_t value) {
    const uint64_t first = offset / PAGE;
    const uint64_t last = (offset + size + PAGE - 1) / PAGE;
    for (uint64_t pg = first; pg < last && pg < num_pages; ++pg) {
        if (kind[pg] == PAGE_RX) {
            continue; /* an executable page wins a shared boundary */
        }
        kind[pg] = value;
    }
}

/* Page ranges for kaihenMapJitImage: RX for text, RW for data/bss and the
 * alignment gaps; pages no range covers (rodata) are R.  Ranges ascend and do
 * not overlap, and an executable page wins a shared boundary. */
static KaihenJitImageRange *build_image_ranges(const NroHeader *header, size_t image_size,
                                               size_t *out_count) {
    const size_t num_pages = image_size / PAGE;
    uint8_t *kind = calloc(num_pages, 1);
    KaihenJitImageRange *ranges = calloc(num_pages + 1, sizeof(*ranges));
    if (!kind || !ranges) {
        fail("loader: out of memory for the page map");
    }

    mark_pages(kind, num_pages, header->segments[0].file_off, header->segments[0].size, PAGE_RX);
    mark_pages(kind, num_pages, header->segments[1].file_off, header->segments[1].size, PAGE_R);
    mark_pages(kind, num_pages, header->segments[2].file_off,
               (uint64_t)header->segments[2].size + header->bss_size, PAGE_RW);

    size_t count = 0;
    size_t pg = 0;
    while (pg < num_pages) {
        if (kind[pg] == PAGE_R) {
            ++pg;
            continue;
        }
        size_t end = pg;
        while (end < num_pages && kind[end] == kind[pg]) {
            ++end;
        }
        ranges[count].offset = (uint64_t)pg * PAGE;
        ranges[count].size = (uint64_t)(end - pg) * PAGE;
        ranges[count].permission = kind[pg] == PAGE_RX ? Perm_Rx : Perm_Rw;
        ranges[count].reserved = 0;
        ++count;
        pg = end;
    }
    free(kind);
    log_line("loader: image %" PRIu64 " pages, text %" PRIu64 ", rodata %" PRIu64 ", %" PRIu64
             " ranges",
             (uint64_t)num_pages, align_up(header->segments[0].size, PAGE),
             align_up(header->segments[1].size, PAGE), (uint64_t)count);
    *out_count = count;
    return ranges;
}

/*
 * Watcher thread: the game cannot write a log before its libnx/libounce init
 * finishes, so it publishes a boot stage word (see switch_main.c) in the lowest
 * page of its stack region.  This thread polls the word and appends every
 * change to sdmc:/switch/emerald-nx2/stage.log through an FsFile that stays
 * open after the loader closes its services (a file object is its own session).
 * It also writes a few "alive" lines so a hang can be told from a crash.
 */
static FsFile g_stage_file;
static volatile u32 *g_stage_word;
static s64 g_stage_offset;
static u64 g_stage_t0;

static void stage_put(const char *text, size_t length) {
    if (R_SUCCEEDED(fsFileWrite(&g_stage_file, g_stage_offset, text, length, FsWriteOption_Flush))) {
        g_stage_offset += (s64)length;
    }
}

typedef struct {
    char name[24];
    volatile u64 *addr;
    u64 last;
} Watch;
static Watch g_watch[16];
static unsigned g_num_watch;
/* Experiment switches, set with "NAME 0" lines in watch.txt. */
enum {
    FLAG_SKIPFS = 1u << 0,
    FLAG_SKIPAPPLET = 1u << 1,
    FLAG_SKIPHID = 1u << 2,
    FLAG_SKIPTIME = 1u << 3,
    FLAG_SKIPSETSYS = 1u << 4,
    FLAG_SKIPSM = 1u << 5,
    FLAG_NOFWD = 1u << 7,
    FLAG_NOJUMP = 1u << 6,
};
static unsigned g_flags;
static const struct {
    const char *name;
    unsigned flag;
} kFlagNames[] = {
    {"SKIPFS", FLAG_SKIPFS},       {"SKIPAPPLET", FLAG_SKIPAPPLET}, {"SKIPHID", FLAG_SKIPHID},
    {"SKIPTIME", FLAG_SKIPTIME},   {"SKIPSETSYS", FLAG_SKIPSETSYS}, {"SKIPSM", FLAG_SKIPSM},
    {"NOJUMP", FLAG_NOJUMP},       {"NOFWD", FLAG_NOFWD},
};
static uint64_t g_call_memset, g_call_dyn;
static uint64_t g_shrink_mib; /* SHRINK <hex MiB>: shrink the process heap before the jump */
static uint64_t g_call_set, g_call_get; /* optional probe functions, offsets from watch.txt */

static size_t put_str(char *out, size_t n, const char *s) {
    while (*s) {
        out[n++] = *s++;
    }
    return n;
}

static size_t put_num(char *out, size_t n, u64 v, unsigned base) {
    char digits[20];
    int count = 0;
    do {
        digits[count++] = "0123456789abcdef"[v % base];
        v /= base;
    } while (v);
    while (count) {
        out[n++] = digits[--count];
    }
    return n;
}

/* The kernel delivers a CPU exception of any thread of the process to the
 * process entry point, which is this loader's: libnx's handler stores the dump
 * in the loader's own __nx_exceptiondump (not the game's).  Watch its fields. */
extern ThreadExceptionDump __nx_exceptiondump;

static void add_abs_watch(const char *name, const void *addr) {
    if (g_num_watch >= 16) {
        return;
    }
    Watch *w = &g_watch[g_num_watch++];
    memset(w, 0, sizeof(*w));
    strncpy(w->name, name, sizeof(w->name) - 1);
    w->addr = (volatile u64 *)addr;
}

static void add_exception_watches(void) {
    const u8 *dump = (const u8 *)&__nx_exceptiondump;
    add_abs_watch("exc_desc", dump + 0x0);
    add_abs_watch("exc_x0", dump + 0x10);
    add_abs_watch("exc_x1", dump + 0x18);
    add_abs_watch("exc_fp", dump + 0xF8);
    add_abs_watch("exc_lr", dump + 0x100);
    add_abs_watch("exc_sp", dump + 0x108);
    add_abs_watch("exc_pc", dump + 0x110);
    add_abs_watch("exc_esr", dump + 0x328);
    add_abs_watch("exc_far", dump + 0x330);
}

static void stage_log(const char *label, u64 value, unsigned base, u64 millis) {
    char line[96];
    size_t n = put_str(line, 0, label);
    n = put_str(line, n, base == 16 ? " = 0x" : " = ");
    n = put_num(line, n, value, base);
    n = put_str(line, n, " t=");
    n = put_num(line, n, millis, 10);
    n = put_str(line, n, "ms\n");
    stage_put(line, n);
}

static void stage_watcher(void *arg) {
    (void)arg;
    u32 last = 0xFFFFFFFFu;
    u64 next_alive = 500;
    unsigned alive_lines = 0;
    for (;;) {
        const u64 millis = armTicksToNs(armGetSystemTick() - g_stage_t0) / 1000000ULL;
        const u32 now = *g_stage_word;
        if (now != last) {
            last = now;
            stage_log("stage", now, 10, millis);
        }
        for (unsigned i = 0; i < g_num_watch; ++i) {
            const u64 value = *g_watch[i].addr;
            if (value != g_watch[i].last) {
                g_watch[i].last = value;
                stage_log(g_watch[i].name, value, 16, millis);
            }
        }
        if (millis >= next_alive && alive_lines < 40) {
            stage_log("alive", now, 10, millis);
            ++alive_lines;
            next_alive = millis + 500;
        }
        /* The watcher is a boot diagnostic: stop it after 30 s so it does not
         * keep polling (and taking CPU time) while the game plays. */
        /* With a watch.txt (a crash hunt) it goes on for the whole run: the
         * exception dump only changes when the game dies, minutes in. */
        if (millis > 30000 && g_num_watch == 0) {
            return;
        }
        /* Busy-poll (yield only) for the first seconds: the game may die within
         * a millisecond of the jump. */
        svcSleepThread(millis < 3000 ? 0 : 1000000ULL);
    }
}

/* sdmc:/switch/emerald-nx2/watch.txt: lines "name hex-offset"; each offset (from
 * the game base) is a 64-bit word to log whenever it changes. */
/* Memory picture of the process: the GPU driver needs free application memory
 * and a libnx loader normally takes nearly all of it for its own heap. */
static void log_meminfo(const char *tag) {
    static const u32 ids[] = {4, 5, 6, 7, 21, 22};
    uint64_t v[6];
    for (unsigned i = 0; i < 6; ++i) {
        if (R_FAILED(svcGetInfo(&v[i], ids[i], CUR_PROCESS_HANDLE, 0))) {
            v[i] = ~0ULL;
        }
    }
    log_line("loader: mem %s: heap region 0x%" PRIx64 "+0x%" PRIx64 ", total 0x%" PRIx64 " used 0x%" PRIx64
             ", non-system total 0x%" PRIx64 " used 0x%" PRIx64 " (free 0x%" PRIx64 ")",
             tag, v[0], v[1], v[2], v[3], v[4], v[5], v[4] - v[5]);
    log_line("loader: mem %s: heap override %d addr %p size 0x%" PRIx64, tag, (int)envHasHeapOverride(),
             envGetHeapOverrideAddr(), (uint64_t)envGetHeapOverrideSize());
}

static void load_watch_list(void *game_base) {
    FILE *file = fopen(APP_DIR "/watch.txt", "r");
    if (!file) {
        log_line("loader: no watch.txt (stage word only)");
        return;
    }
    char name[24];
    unsigned long long off;
    while (g_num_watch < 16 && fscanf(file, "%23s %llx", name, &off) == 2) {
        {
            bool is_flag = false;
            for (unsigned k = 0; k < sizeof(kFlagNames) / sizeof(kFlagNames[0]); ++k) {
                if (strcmp(name, kFlagNames[k].name) == 0) {
                    g_flags |= kFlagNames[k].flag;
                    log_line("loader: switch %s on", name);
                    is_flag = true;
                }
            }
            if (is_flag) {
                continue;
            }
        }
        if (strcmp(name, "SHRINK") == 0) {
            g_shrink_mib = off;
            log_line("loader: SHRINK requested: keep %llu MiB of heap", (unsigned long long)off);
            continue;
        }
        if (strcmp(name, "EXCDUMP") == 0) {
            add_exception_watches();
            log_line("loader: watching the loader's own __nx_exceptiondump at %p", (void *)&__nx_exceptiondump);
            continue;
        }
        if (strcmp(name, "CALLMEMSET") == 0) {
            g_call_memset = off;
            continue;
        }
        if (strcmp(name, "CALLDYN") == 0) {
            g_call_dyn = off;
            continue;
        }
        if (strcmp(name, "CALLSET") == 0) {
            g_call_set = off;
            continue;
        }
        if (strcmp(name, "CALLGET") == 0) {
            g_call_get = off;
            continue;
        }
        Watch *w = &g_watch[g_num_watch++];
        memcpy(w->name, name, sizeof(w->name));
        w->addr = (volatile u64 *)((uintptr_t)game_base + (uintptr_t)off);
        w->last = 0;
    }
    fclose(file);
    log_line("loader: %u watch entries", g_num_watch);
}

static void start_stage_watcher(void *stage_word, void *game_base) {
    FsFileSystem fs;
    const char *path = "/switch/emerald-nx2/stage.log";
    load_watch_list(game_base);
    if (R_FAILED(fsOpenSdCardFileSystem(&fs))) {
        log_line("loader: stage watcher: cannot open the SD card filesystem");
        return;
    }
    fsFsDeleteFile(&fs, path);
    fsFsCreateFile(&fs, path, 0, 0);
    Result rc = fsFsOpenFile(&fs, path, FsOpenMode_Write | FsOpenMode_Append, &g_stage_file);
    if (R_FAILED(rc)) {
        log_line("loader: stage watcher: cannot open stage.log (0x%08x)", rc);
        fsFsClose(&fs);
        return;
    }
    g_stage_word = (volatile u32 *)stage_word;
    *g_stage_word = 0;
    g_stage_t0 = armGetSystemTick();
    static Thread thread;
    const size_t stack_size = 0x4000;
    void *stack = aligned_alloc(PAGE, stack_size);
    log_line("loader: watcher thread stack at %p", stack);
    if (!stack || R_FAILED(rc = threadCreate(&thread, stage_watcher, NULL, stack, stack_size, 0x2C, -2)) ||
        R_FAILED(rc = threadStart(&thread))) {
        log_line("loader: stage watcher: thread failed (0x%08x)", rc);
        return;
    }
    log_line("loader: stage watcher running, stage word at %p", stage_word);
}
static void log_mem(const char *label, uint64_t addr) {
    MemoryInfo info;
    u32 page_info = 0;
    const Result rc = svcQueryMemory(&info, &page_info, addr);
    if (R_FAILED(rc)) {
        log_line("loader: query %s @0x%" PRIx64 " failed 0x%08x", label, addr, rc);
        return;
    }
    log_line("loader: query %s @0x%" PRIx64 ": region 0x%" PRIx64 "+0x%" PRIx64 " type %u perm %u attr %u",
             label, addr, (uint64_t)info.addr, (uint64_t)info.size, info.type, info.perm, info.attr);
}
/* Writes one of the built-in defaults (defaults.s) when the SD card has no such
 * file: the Switch 2 settings are part of the game, not an optional extra. A
 * file already there, the player's own choices, is never touched. */
extern const char default_settings[], default_settings_end[];
extern const char default_resolution[], default_resolution_end[];

static void ensure_default(const char *path, const char *data, const char *end) {
    struct stat st;
    if (stat(path, &st) == 0) {
        return;
    }
    FILE *file = fopen(path, "wb");
    if (!file) {
        log_line("loader: cannot create %s", path);
        return;
    }
    const size_t size = (size_t)(end - data);
    const bool ok = fwrite(data, 1, size, file) == size;
    if (fclose(file) != 0 || !ok) {
        remove(path);
        log_line("loader: cannot write %s", path);
        return;
    }
    log_line("loader: %s was missing, wrote the defaults", path);
}

int main(int argc, char **argv) {    (void)argc;
    (void)argv;

    /* No console here: libnx's console renderer uses nv and framebufferClose
     * calls nvExit(), which leaves the game's EGL surface unable to present.
     * Keep the loader's report in loader.log only. */
    memcpy(sSavedTls, (u8 *)armGetTls() + 0x100, sizeof(sSavedTls));
    fsdevMountSdmc();
    mkdir("sdmc:/switch", 0777);
    mkdir(APP_DIR, 0777);
    g_log = fopen(LOADER_LOG, "w");
    if (g_log) {
        setvbuf(g_log, NULL, _IOLBF, 0);
    }

    log_line("Emerald NX loader (direct CRT0 entry, no console, 2026-11-25d)");
    log_line("loader: applet type %d, own process handle 0x%x, main thread 0x%x",
             appletGetAppletType(), envGetOwnProcessHandle(), envGetMainThreadHandle());

    ensure_default(APP_DIR "/settings.txt", default_settings, default_settings_end);
    ensure_default(APP_DIR "/resolution.txt", default_resolution, default_resolution_end);

    const Handle process = envGetOwnProcessHandle();
    if (process == INVALID_HANDLE) {
        fail("loader: no own-process handle; launch as a title takeover from hbmenu");
    }
    /* Switch 2: code is mapped by kaiHEN's RO session, not by privileged svcs.
     * The syscall hints are logged for diagnosis only. */
    log_line("loader: syscall hints 0x77=%d 0x73=%d (informational)",
             (int)envIsSyscallHinted(0x77), (int)envIsSyscallHinted(0x73));
    {
        Service ro;
        const Result ro_rc = kaihenGetRoSession(&ro);
        log_line("loader: kaihenGetRoSession -> 0x%08x", ro_rc);
        if (R_FAILED(ro_rc)) {
            fail("loader: no ldr:ro session from kaiHEN; launch from hbloader/hbmenu");
        }
    }
    (void)process;

    size_t image_size = 0;
    NroHeader header;
    void *image = load_nro_file(GAME_NRO, &image_size, &header);
    {
        uint32_t crc = 0xFFFFFFFFu;
        const uint8_t *bytes = (const uint8_t *)image;
        for (size_t i = 0; i < header.size; ++i) {
            crc ^= bytes[i];
            for (int k = 0; k < 8; ++k) {
                crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
            }
        }
        log_line("loader: game image crc32 0x%08x over %u bytes", ~crc, header.size);
    }
    /* libnx/libounce's __nx_dynamic ends with an LNY0/LNY1 step that makes the
     * RELRO region read-only with svcSetMemoryPermission and aborts the process
     * if that fails.  RO's image mapping may not allow it, and without RELRO
     * protection the game works the same, so turn the LNY0 tag off here, in the
     * file image, before it is mapped. */
    {
        const uint32_t *words = (const uint32_t *)image;
        const uint32_t mod0 = words[1];
        if (mod0 + 0x30 <= image_size && *(const uint32_t *)((const uint8_t *)image + mod0) == 0x30444f4dU) {
            uint32_t *tag = (uint32_t *)((uint8_t *)image + mod0 + 0x1c);
            if (*tag == 0x30594e4cU) {
                *tag = 0;
                log_line("loader: LNY0 (RELRO lock) tag at +0x%x neutralised", mod0 + 0x1c);
            } else {
                log_line("loader: no LNY0 tag at +0x%x (found 0x%08x)", mod0 + 0x1c, *tag);
            }
        } else {
            log_line("loader: MOD0 not found at +0x%x", mod0);
        }
    }    static uint8_t image_head[0x1000];
    memcpy(image_head, image, sizeof(image_head)); /* source pages are gone after the map */
    size_t num_ranges = 0;
    KaihenJitImageRange *image_ranges = build_image_ranges(&header, image_size, &num_ranges);
    void *game_base = map_low(image, image_size, image_ranges, num_ranges, "game image");
    free(image_ranges);
    armICacheInvalidate((void *)((uintptr_t)game_base + header.segments[0].file_off),
                        (size_t)align_up(header.segments[0].size, PAGE));

    log_mem("text", (uint64_t)(uintptr_t)game_base + header.segments[0].file_off);
    log_mem("rodata", (uint64_t)(uintptr_t)game_base + header.segments[1].file_off);
    log_mem("data", (uint64_t)(uintptr_t)game_base + header.segments[2].file_off);
    log_mem("bss-end", (uint64_t)(uintptr_t)game_base + image_size - PAGE);
    {
        MemoryInfo info;
        u32 page_info = 0;
        if (R_SUCCEEDED(svcQueryMemory(&info, &page_info, (uint64_t)(uintptr_t)game_base)) &&
            (info.perm & Perm_R)) {
            const uint32_t *words = (const uint32_t *)game_base;
            log_line("loader: image head %s the file (first words %08x %08x, at +0x80 %08x %08x %08x)",
                     memcmp(game_base, image_head, sizeof(image_head)) == 0 ? "MATCHES" : "DIFFERS from",
                     words[0], words[1], words[0x80 / 4], words[0x84 / 4], words[0x88 / 4]);
        } else {
            log_line("loader: image head is not readable, cannot compare");
        }
    }    log_line("loader: allocating game heap...");
    /* EXPERIMENT (1440p and up): 1 GiB first - the swapchain and the scaled
     * targets are GPU buffers out of this heap, and 512 MiB ran out at 1440p
     * (VK_ERROR_OUT_OF_DEVICE_MEMORY).  It sits well under the 2 GiB low range. */
    uint64_t heap_size = 1024ULL * 1024ULL * 1024ULL;
    void *heap_source = aligned_alloc(PAGE, (size_t)heap_size);
    if (!heap_source) {
        heap_size = HEAP_SIZE;
        heap_source = aligned_alloc(PAGE, (size_t)heap_size);
    }
    if (!heap_source) {
        heap_size = HEAP_SIZE_MIN;
        heap_source = aligned_alloc(PAGE, (size_t)heap_size);
    }
    if (!heap_source) {
        fail("loader: out of memory for game heap");
    }
    memset(heap_source, 0, (size_t)heap_size);
    const KaihenJitImageRange heap_range = {0, heap_size, Perm_Rw, 0};
    void *heap_base = map_low(heap_source, (size_t)heap_size, &heap_range, 1, "game heap");

    void *stack_top = (char *)heap_base + STACK_SIZE;
    void *game_heap = stack_top;
    const uint64_t game_heap_size = heap_size - STACK_SIZE;

    log_line("loader: game base %p, stack top %p, heap %p..%p", game_base, stack_top,
             game_heap, (char *)game_heap + game_heap_size);

    if ((uint64_t)(uintptr_t)game_base >= 0x100000000ULL ||
        (uint64_t)(uintptr_t)stack_top >= 0x100000000ULL ||
        (uint64_t)(uintptr_t)game_heap + game_heap_size > 0x100000000ULL) {
        fail("loader: low mapping escaped the 32-bit range");
    }

    static AccountUid user_id;
    static char loader_info[] = "Emerald NX loader";
    static char next_path[512] = "";
    static char next_argv[512] = "";
    static char game_argv[8] = "";
    ConfigEntry entries[32];
    size_t index = 0;

    const AppletType current_applet = appletGetAppletType();
    const u64 applet_type = current_applet == AppletType_LibraryApplet
                                ? AppletType_LibraryApplet
                                : AppletType_SystemApplication;
    const u64 applet_flags = applet_type == AppletType_SystemApplication
                                 ? EnvAppletFlags_ApplicationOverride
                                 : 0;

    entries[index++] = (ConfigEntry){EntryType_MainThreadHandle, 0, {envGetMainThreadHandle(), 0}};
    entries[index++] = (ConfigEntry){EntryType_ProcessHandle, 0, {process, 0}};
    entries[index++] = (ConfigEntry){EntryType_OverrideHeap, EntryFlag_IsMandatory, {(u64)(uintptr_t)game_heap, game_heap_size}};
    /* Pass kaiHEN's ldr:ro session on, as hbloader does: libounce/libkaihen in the
     * game look it up with smGetServiceOverride. */
    {
        const Handle ro_session = smGetServiceOverride(smEncodeName("ldr:ro"));
        if (ro_session != INVALID_HANDLE) {
            const SmServiceName ro_name = smEncodeName("ldr:ro");
            u64 ro_name_u64 = 0;
            memcpy(&ro_name_u64, ro_name.name, sizeof(ro_name_u64));
            entries[index++] = (ConfigEntry){EntryType_OverrideService, 0,
                                             {ro_name_u64, ro_session}};
            log_line("loader: forwarding ldr:ro override (handle 0x%x)", ro_session);
        }
        /* Any other service kaiHEN's hbloader overrode for the loader (its own
         * filesystem proxy, set:sys, ...) must reach the game too: without them
         * the game talks to the real services, and fsp-srv refuses it. */
        static const char *const kExtra[] = {
            "fsp-srv", "fsp-ldr", "fsp-pr", "set:sys", "sm:", "pm:dmnt", "pm:shell", "pm:info", "pm:bm",
            "ns:am2", "ns:am", "lr", "spl:", "spl:mig", "ncm", "hid", "time:u", "time:s", "appletOE", "appletAE",
            "nvdrv", "nvdrv:a", "nvdrv:s", "nvdrv:t", "vi:m", "vi:u", "vi:s", "psm", "acc:u0", "pctl:s",
        };
        for (size_t i = 0; i < sizeof(kExtra) / sizeof(kExtra[0]); ++i) {
            const SmServiceName name = smEncodeName(kExtra[i]);
            const Handle h = smGetServiceOverride(name);
            if (h == INVALID_HANDLE) {
                continue;
            }
            u64 name_u64 = 0;
            memcpy(&name_u64, name.name, sizeof(name_u64));
            log_line("loader: override %s (handle 0x%x)%s", kExtra[i], h,
                     (g_flags & FLAG_NOFWD) ? " [not forwarded]" : " [forwarded]");
            if (!(g_flags & FLAG_NOFWD) && index < 24) {
                entries[index++] = (ConfigEntry){EntryType_OverrideService, 0, {name_u64, h}};
            }
        }
    }
    entries[index++] = (ConfigEntry){EntryType_Argv, 0, {0, (u64)(uintptr_t)game_argv}};
    entries[index++] = (ConfigEntry){EntryType_NextLoadPath, 0, {(u64)(uintptr_t)next_path, (u64)(uintptr_t)next_argv}};
    entries[index++] = (ConfigEntry){EntryType_AppletType, 0, {applet_type, applet_flags}};
    entries[index++] = (ConfigEntry){EntryType_SyscallAvailableHint, 0, {UINT64_MAX, UINT64_MAX}};
    entries[index++] = (ConfigEntry){EntryType_SyscallAvailableHint2, 0, {UINT64_MAX, 0}};
    entries[index++] = (ConfigEntry){EntryType_LastLoadResult, 0, {0, 0}};
    entries[index++] = (ConfigEntry){EntryType_RandomSeed, 0, {randomGet64(), randomGet64()}};
    entries[index++] = (ConfigEntry){EntryType_UserIdStorage, 0, {(u64)(uintptr_t)&user_id, 0}};
    entries[index++] = (ConfigEntry){EntryType_HosVersion, 0, {hosversionGet(), 0x41544d4f53504852ULL}};
    entries[index++] = (ConfigEntry){EntryType_EndOfList, 0, {(u64)(uintptr_t)loader_info, sizeof(loader_info)}};

    /* Probe: can the kernel re-protect pages of RO's mapping?  Use the last page
     * of the (still unused) heap and restore it. */
    {
        const uint64_t page = (uint64_t)(uintptr_t)heap_base + heap_size - PAGE;
        const Result r1 = svcSetMemoryPermission((void *)(uintptr_t)page, PAGE, Perm_R);
        const Result r2 = R_SUCCEEDED(r1) ? svcSetMemoryPermission((void *)(uintptr_t)page, PAGE, Perm_Rw) : 0;
        log_line("loader: probe svcSetMemoryPermission R -> 0x%08x, back to RW -> 0x%08x", r1, r2);
    }    log_mem("stack word", (uint64_t)(uintptr_t)heap_base);
    log_mem("stack top", (uint64_t)(uintptr_t)stack_top - PAGE);
    start_stage_watcher(heap_base, game_base);
    /* Probe: run two tiny PC-relative functions of the mapped image (set/get a
     * global) to prove that the image executes and its data is writable. */
    if (g_call_set && g_call_get) {
        void (*probe_set)(u32) = (void (*)(u32))((uintptr_t)game_base + g_call_set);
        u32 (*probe_get)(void) = (u32 (*)(void))((uintptr_t)game_base + g_call_get);
        log_line("loader: probe: calling game hosversionSet(0x00ABCDEF) at %p ...", (void *)probe_set);
        probe_set(0x00ABCDEFu);
        log_line("loader: probe: hosversionSet returned; calling hosversionGet at %p ...", (void *)probe_get);
        const u32 got = probe_get();
        log_line("loader: probe: hosversionGet returned 0x%08x (%s)", got,
                 got == 0x00ABCDEFu ? "image code runs, data writable" : "UNEXPECTED value");
    }
    /* Diagnostic run (watch.txt has CALLMEMSET and CALLDYN): replay the first
     * steps of the game's crt0 here, one by one, and stop before the jump. */
    if (g_call_memset && g_call_dyn) {
        u64 dczid;
        __asm__ volatile("mrs %0, dczid_el0" : "=r"(dczid));
        log_line("loader: diag: DCZID_EL0 = 0x%" PRIx64, dczid);

        void *(*game_memset)(void *, int, size_t) =
            (void *(*)(void *, int, size_t))((uintptr_t)game_base + g_call_memset);
        void (*game_dynamic)(void *, const void *) =
            (void (*)(void *, const void *))((uintptr_t)game_base + g_call_dyn);

        u8 *scratch = (u8 *)heap_base + heap_size - 0x200000;
        log_line("loader: diag: game memset(0) on %p +1 MiB (small, then large) ...", scratch);
        game_memset(scratch, 0, 0x80);
        log_line("loader: diag: memset 0x80 ok");
        game_memset(scratch, 0, 0x100000);
        log_line("loader: diag: memset 1 MiB ok");

        const uint32_t mod0 = *(const uint32_t *)((const u8 *)game_base + 4);
        const int32_t bss_a = *(const int32_t *)((const u8 *)game_base + mod0 + 8);
        const int32_t bss_b = *(const int32_t *)((const u8 *)game_base + mod0 + 12);
        u8 *bss = (u8 *)game_base + mod0 + bss_a;
        const size_t bss_len = (size_t)(bss_b - bss_a);
        log_line("loader: diag: game memset(0) on the real bss %p +0x%zx ...", bss, bss_len);
        game_memset(bss, 0, bss_len);
        log_line("loader: diag: bss memset ok");

        log_line("loader: diag: calling __nx_dynamic(%p, %p) ...", game_base,
                 (u8 *)game_base + mod0);
        game_dynamic(game_base, (u8 *)game_base + mod0);
        log_line("loader: diag: __nx_dynamic returned");
        fail("loader: diagnostic run finished; not jumping to the game");
    }
    log_meminfo("before jump");
    log_line("loader: buffers: game file image %p, game heap source %p (moved into the game heap)", image, heap_source);

    log_line("loader: jumping to game (applet %" PRIu64 ", flags %" PRIu64 ", heap %" PRIu64 ")",
             applet_type, applet_flags, game_heap_size);
    if (g_log) {
        fclose(g_log);
        g_log = NULL;
    }

    /* nx-hbloader closes every service it opened and restores its TLS before
     * handing control to the NRO, so the NRO's libnx sees a clean process:
     * __appInit opens SM, applet, HID, time and FS itself.  Leaving the
     * loader's sessions open made the NRO abort before main. */
    if (!(g_flags & FLAG_SKIPFS)) {
        fsdevUnmountAll();
        fsExit();
    }
    if (!(g_flags & FLAG_SKIPAPPLET)) {
        appletExit();
    }
    if (!(g_flags & FLAG_SKIPHID)) {
        hidExit();
    }
    if (!(g_flags & FLAG_SKIPTIME)) {
        timeExit();
    }
    if (!(g_flags & FLAG_SKIPSETSYS)) {
        setsysExit();
    }
    if (!(g_flags & FLAG_SKIPSM)) {
        smExit();
    }
    memcpy((u8 *)armGetTls() + 0x100, sSavedTls, sizeof(sSavedTls));

    /* NOJUMP: do only the cleanup above, then wait.  The watcher thread keeps
     * writing "alive" lines to stage.log; if they stop early, the cleanup (and
     * not the game) is what ends the process. */
    if (g_flags & FLAG_NOJUMP) {
        svcSleepThread(6'000'000'000ULL);
        svcExitProcess();
    }
    /* SHRINK: give the process's unused heap back to the system as the very last
     * step, when the loader has nothing left to allocate or free.  The GPU
     * driver needs free application memory and libnx's heap takes nearly all.
     * The result goes through the stage word (200 before, 201 on success, or
     * 0x70000000 | the low bits of the error). */
    if (g_shrink_mib && g_stage_word) {
        *g_stage_word = 200;
        svcSleepThread(3'000'000ULL);
        void *shrunk = NULL;
        const Result sr = svcSetHeapSize(&shrunk, g_shrink_mib << 20);
        *g_stage_word = R_SUCCEEDED(sr) ? 201u : (0x70000000u | (sr & 0xFFFFFFu));
        svcSleepThread(3'000'000ULL);
    }
    /* The NRO starts with a branch to its CRT0 at +0x80. */
    switch_jump_to_nro(entries, (char *)game_base + 0x80, stack_top, process);
    fail("loader: game returned unexpectedly");
    return 0;
}
