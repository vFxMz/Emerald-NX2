/*
 * Emerald NX entry point.
 *
 * The loader has already mapped this NRO and its heap/stack below 4 GiB and
 * supplied the libnx ConfigEntry table.  From here the game runs the real
 * Emerald engine through the Android single-screen backend adapted to Horizon.
 */
#include <switch.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "android_host.h"
#include "3ds_platform.h"
#include "3ds_video.h"

#define APP_DIR "sdmc:/switch/emerald-nx2"
#define LOG_PATH APP_DIR "/emerald-nx.log"

/* libnx only sends the applet's exit commands for an NSO by default.  This
 * is an NRO running in a title takeover: without them Horizon reports
 * "the software was closed because an error occurred" on the way back to
 * the launcher.  Mode 1 runs them for an NRO too. */
u32 __nx_applet_exit_mode = 1;

/* Boot stage word for the loader's watcher thread (switch_port/loader).  The
 * loader reserves the lowest page of the game's stack region (8 MiB below the
 * heap override that is the initial stack top) and polls it, so the stage
 * reached is logged even if the game dies before stdio or sdmc exist. */
#define LOADER_STACK_SIZE (8ULL * 1024ULL * 1024ULL)

volatile u64 g_dbg_note;

/* The diagnostic wrappers below pause around every IPC, nvdrv call and memory
 * svc: that slowed boot enough to avoid a startup race and lets the loader's
 * watcher log each step.  Once the platform is up the pauses only cost frame
 * time (about 33 fps instead of 60), so main() switches them off. */
static volatile bool g_trace_pause = true;
#define TRACE_PAUSE(ns) do { if (g_trace_pause) svcSleepThread(ns); } while (0)

static void boot_stage(u32 value) {
    if (envHasHeapOverride()) {
        volatile u32 *word = (volatile u32 *)((char *)envGetHeapOverrideAddr() - LOADER_STACK_SIZE);
        *word = value;
        if (value >= 3) {
            svcSleepThread(4000000ULL); /* let the watcher log it */
        }
    }
}

/* libounce's diagAbortWithResult (weak) only does svcBreak with the result, so
 * the cause of an abort during __appInit is lost.  Publish the result in the
 * stage word (read by the loader's watcher and logged in stage.log, in
 * decimal), give the watcher time to write it, then break as the original. */
/* Boot trace, linked with --wrap (switch.mk).  The loader's watcher reads
 * these variables (watch.txt offsets from the ELF) and logs each change. */
volatile u64 g_dbg_ipc_pre, g_dbg_ipc_post, g_dbg_brk, g_dbg_exit;
static volatile u32 g_dbg_ipc_count;

extern Result __real_svcSendSyncRequest(Handle session);
extern Result __real_svcBreak(u32 reason, uintptr_t address, uintptr_t size);
extern void __real_svcExitProcess(void);

/* pre  = (count << 48) | (handle << 24) | command   (before the request)
 * post = (count << 48) | (service result << 16) | transport result (after it)
 * The pauses give the loader's watcher time to log each value before the
 * process can die; the last "pre" without a matching "post" is the call that
 * ended it. */
Result __wrap_svcSendSyncRequest(Handle session) {
    const u32 *tls = (const u32 *)armGetTls();
    u32 cmd = 0xFFFFFFu;
    for (int i = 0; i < 32; i++) {
        if (tls[i] == 0x49434653u) { /* "SFCI" */
            cmd = tls[i + 2] & 0xFFFFFFu;
            break;
        }
    }
    const u64 n = ++g_dbg_ipc_count & 0xFFFFu;
    g_dbg_ipc_pre = (n << 48) | ((u64)(session & 0xFFFFFFu) << 24) | cmd;
    TRACE_PAUSE(2000000ULL);
    const Result rc = __real_svcSendSyncRequest(session);
    /* The service's own result sits after the "SFCO" magic of the reply. */
    u32 svc_rc = 0xFFFFFFFFu;
    for (int i = 0; i < 32; i++) {
        if (tls[i] == 0x4F434653u) { /* "SFCO" */
            svc_rc = tls[i + 2];
            break;
        }
    }
    g_dbg_ipc_post = (n << 48) | ((u64)svc_rc << 16) | (rc & 0xFFFFu);
    TRACE_PAUSE(2000000ULL);
    return rc;
}

/* GPU driver trace: the nvdrv requests all succeed at the IPC level, so the
 * failure sits in the NvError codes of nvOpen/nvIoctl. */
volatile u64 g_dbg_nv_path0, g_dbg_nv_path1, g_dbg_nv_path2, g_dbg_nv_open, g_dbg_nv_ioctl, g_dbg_nv_ioctl_rc;
static volatile u32 g_dbg_nv_count;

extern Result __real_nvOpen(u32 *fd, const char *devicepath);
extern Result __real_nvIoctl(u32 fd, u32 request, void *argp);
extern Result __real_nvIoctl2(u32 fd, u32 request, void *argp, const void *inbuf, size_t inbuf_size);
extern Result __real_nvIoctl3(u32 fd, u32 request, void *argp, void *outbuf, size_t outbuf_size);

Result __wrap_nvOpen(u32 *fd, const char *devicepath) {
    char path[24] = {0};
    strncpy(path, devicepath, sizeof(path) - 1);
    u64 w[3];
    memcpy(w, path, sizeof(w));
    g_dbg_nv_path0 = w[0];
    g_dbg_nv_path1 = w[1];
    g_dbg_nv_path2 = w[2];
    TRACE_PAUSE(3000000ULL);
    const Result rc = __real_nvOpen(fd, devicepath);
    g_dbg_nv_open = ((u64)rc << 32) | (fd ? *fd : 0xFFFFFFFFu);
    TRACE_PAUSE(3000000ULL);
    return rc;
}

static void nv_ioctl_pre(u32 kind, u32 fd, u32 request) {
    const u64 n = ++g_dbg_nv_count & 0xFFu;
    g_dbg_nv_ioctl = (n << 56) | ((u64)kind << 48) | ((u64)(fd & 0xFFFFu) << 32) | request;
    TRACE_PAUSE(2000000ULL);
}

static void early_log(const char *line);

static Result nv_ioctl_post(Result rc) {
    g_dbg_nv_ioctl_rc = ((u64)(g_dbg_nv_count & 0xFFu) << 56) | rc;
    TRACE_PAUSE(2000000ULL);
    return rc;
}

Result __wrap_nvIoctl(u32 fd, u32 request, void *argp) {
    nv_ioctl_pre(1, fd, request);
    return nv_ioctl_post(__real_nvIoctl(fd, request, argp));
}

Result __wrap_nvIoctl2(u32 fd, u32 request, void *argp, const void *inbuf, size_t inbuf_size) {
    nv_ioctl_pre(2, fd, request);
    return nv_ioctl_post(__real_nvIoctl2(fd, request, argp, inbuf, inbuf_size));
}

Result __wrap_nvIoctl3(u32 fd, u32 request, void *argp, void *outbuf, size_t outbuf_size) {
    nv_ioctl_pre(3, fd, request);
    const Result rc = __real_nvIoctl3(fd, request, argp, outbuf, outbuf_size);
    if (request == 0xc0e84705u && R_SUCCEEDED(rc)) {
        /* GPU characteristics. The driver's device whitelist wants the word at +0x80 to equal the one
         * at +0x0c (1); this console reports 0 there, which makes the driver
         * discard the GPU silently.  Present the value it expects. */
        if (outbuf && outbuf_size >= 0x84) {
            u32 *w = (u32 *)outbuf;
            if (w[0x80 / 4] == 0 && w[0x0c / 4] != 0) {
                w[0x80 / 4] = w[0x0c / 4];
                early_log("chr: patched word +0x80 to match +0x0c\n");
            }
        }
    }
    return nv_ioctl_post(rc);
}

/* Memory-related svc trace.  svc_a = (n<<56)|(id<<48)|size, svc_addr = address
 * (or the other pointer), svc_out = value returned through a pointer, svc_rc =
 * (n<<56)|result. */
volatile u64 g_dbg_svc_a, g_dbg_svc_addr, g_dbg_svc_out, g_dbg_svc_rc;
static volatile u32 g_dbg_svc_count;
static u64 g_svc_cur;

static void svc_pre(u32 id, u64 addr, u64 size) {
    const u64 n = ++g_dbg_svc_count & 0xFFu;
    g_svc_cur = n << 56;
    g_dbg_svc_addr = addr;
    g_dbg_svc_a = (n << 56) | ((u64)id << 48) | (size & 0xFFFFFFFFFFFFULL);
    TRACE_PAUSE(1500000ULL);
}

static Result svc_post(Result rc) {
    g_dbg_svc_rc = g_svc_cur | rc;
    TRACE_PAUSE(1500000ULL);
    return rc;
}

#define REAL(name) extern Result __real_##name
REAL(svcGetInfo)(u64 *out, u32 id0, Handle handle, u64 id1);
REAL(svcMapMemory)(void *dst, void *src, u64 size);
REAL(svcUnmapMemory)(void *dst, void *src, u64 size);
REAL(svcMapPhysicalMemory)(void *address, u64 size);
REAL(svcUnmapPhysicalMemory)(void *address, u64 size);
REAL(svcSetHeapSize)(void **out, u64 size);
REAL(svcCreateTransferMemory)(Handle *out, void *addr, size_t size, u32 perm);
REAL(svcMapTransferMemory)(Handle h, void *addr, size_t size, u32 perm);
REAL(svcUnmapTransferMemory)(Handle h, void *addr, size_t size);
REAL(svcMapSharedMemory)(Handle h, void *addr, size_t size, u32 perm);
REAL(svcUnmapSharedMemory)(Handle h, void *addr, size_t size);
REAL(svcCreateSharedMemory)(Handle *out, size_t size, u32 local_perm, u32 other_perm);
REAL(svcSetMemoryAttribute)(void *addr, u64 size, u32 val0, u32 val1);
REAL(svcSetMemoryPermission)(void *addr, u64 size, u32 perm);
REAL(svcCreateDeviceAddressSpace)(Handle *handle, u64 dev_addr, u64 dev_size);
REAL(svcMapDeviceAddressSpaceAligned)(Handle handle, Handle proc, u64 map_addr, u64 dev_size, u64 dev_addr, u32 option);
REAL(svcMapDeviceAddressSpaceByForce)(Handle handle, Handle proc, u64 map_addr, u64 dev_size, u64 dev_addr, u32 option);

Result __wrap_svcGetInfo(u64 *out, u32 id0, Handle handle, u64 id1) {
    svc_pre(1, id1, id0);
    const Result rc = __real_svcGetInfo(out, id0, handle, id1);
    g_dbg_svc_out = out ? *out : 0;
    return svc_post(rc);
}
Result __wrap_svcMapMemory(void *dst, void *src, u64 size) {
    svc_pre(2, (u64)(uintptr_t)dst, size);
    g_dbg_svc_out = (u64)(uintptr_t)src;
    return svc_post(__real_svcMapMemory(dst, src, size));
}
Result __wrap_svcUnmapMemory(void *dst, void *src, u64 size) {
    svc_pre(3, (u64)(uintptr_t)dst, size);
    return svc_post(__real_svcUnmapMemory(dst, src, size));
}
Result __wrap_svcMapPhysicalMemory(void *address, u64 size) {
    svc_pre(4, (u64)(uintptr_t)address, size);
    return svc_post(__real_svcMapPhysicalMemory(address, size));
}
Result __wrap_svcUnmapPhysicalMemory(void *address, u64 size) {
    svc_pre(5, (u64)(uintptr_t)address, size);
    return svc_post(__real_svcUnmapPhysicalMemory(address, size));
}
Result __wrap_svcSetHeapSize(void **out, u64 size) {
    svc_pre(6, 0, size);
    const Result rc = __real_svcSetHeapSize(out, size);
    g_dbg_svc_out = out ? (u64)(uintptr_t)*out : 0;
    return svc_post(rc);
}
Result __wrap_svcCreateTransferMemory(Handle *out, void *addr, size_t size, u32 perm) {
    svc_pre(7, (u64)(uintptr_t)addr, size);
    g_dbg_svc_out = perm;
    return svc_post(__real_svcCreateTransferMemory(out, addr, size, perm));
}
Result __wrap_svcMapTransferMemory(Handle h, void *addr, size_t size, u32 perm) {
    svc_pre(8, (u64)(uintptr_t)addr, size);
    return svc_post(__real_svcMapTransferMemory(h, addr, size, perm));
}
Result __wrap_svcUnmapTransferMemory(Handle h, void *addr, size_t size) {
    svc_pre(9, (u64)(uintptr_t)addr, size);
    return svc_post(__real_svcUnmapTransferMemory(h, addr, size));
}
Result __wrap_svcMapSharedMemory(Handle h, void *addr, size_t size, u32 perm) {
    svc_pre(10, (u64)(uintptr_t)addr, size);
    return svc_post(__real_svcMapSharedMemory(h, addr, size, perm));
}
Result __wrap_svcUnmapSharedMemory(Handle h, void *addr, size_t size) {
    svc_pre(11, (u64)(uintptr_t)addr, size);
    return svc_post(__real_svcUnmapSharedMemory(h, addr, size));
}
Result __wrap_svcCreateSharedMemory(Handle *out, size_t size, u32 local_perm, u32 other_perm) {
    svc_pre(12, 0, size);
    return svc_post(__real_svcCreateSharedMemory(out, size, local_perm, other_perm));
}
/* The GPU driver registers its 64 MiB region with svcQueryMemory (must be plain
 * Heap, RW, no attribute) and the Switch 2 svc 0x80. */
extern Result __real_svcQueryMemory(MemoryInfo *info, u32 *page_info, u64 addr);
extern Result __real_svcUnknown80(void *address, u64 size, u32 mask, u32 value);

Result __wrap_svcQueryMemory(MemoryInfo *info, u32 *page_info, u64 addr) {
    const Result rc = __real_svcQueryMemory(info, page_info, addr);
    /* The GPU driver wants its arena in "Heap" memory (type 5).  Our game heap
     * is mapped through RO and reported as type 9, so present it as Heap. */
    if (R_SUCCEEDED(rc) && info->type == 9 && g_dbg_nv_count > 0) {
        const u64 hb = (u64)(uintptr_t)envGetHeapOverrideAddr();
        const u64 hs = envGetHeapOverrideSize();
        if (hs && addr >= hb && addr < hb + hs)
            info->type = 5;
    }
    return rc;
}

Result __wrap_svcUnknown80(void *address, u64 size, u32 mask, u32 value) {
    return __real_svcUnknown80(address, size, mask, value);
}

Result __wrap_svcSetMemoryAttribute(void *addr, u64 size, u32 val0, u32 val1) {
    svc_pre(13, (u64)(uintptr_t)addr, size);
    g_dbg_svc_out = ((u64)val0 << 32) | val1;
    return svc_post(__real_svcSetMemoryAttribute(addr, size, val0, val1));
}
Result __wrap_svcSetMemoryPermission(void *addr, u64 size, u32 perm) {
    svc_pre(14, (u64)(uintptr_t)addr, size);
    g_dbg_svc_out = perm;
    return svc_post(__real_svcSetMemoryPermission(addr, size, perm));
}
Result __wrap_svcCreateDeviceAddressSpace(Handle *handle, u64 dev_addr, u64 dev_size) {
    svc_pre(15, dev_addr, dev_size);
    return svc_post(__real_svcCreateDeviceAddressSpace(handle, dev_addr, dev_size));
}
Result __wrap_svcMapDeviceAddressSpaceAligned(Handle handle, Handle proc, u64 map_addr, u64 dev_size, u64 dev_addr, u32 option) {
    svc_pre(16, map_addr, dev_size);
    g_dbg_svc_out = dev_addr;
    return svc_post(__real_svcMapDeviceAddressSpaceAligned(handle, proc, map_addr, dev_size, dev_addr, option));
}
Result __wrap_svcMapDeviceAddressSpaceByForce(Handle handle, Handle proc, u64 map_addr, u64 dev_size, u64 dev_addr, u32 option) {
    svc_pre(17, map_addr, dev_size);
    g_dbg_svc_out = dev_addr;
    return svc_post(__real_svcMapDeviceAddressSpaceByForce(handle, proc, map_addr, dev_size, dev_addr, option));
}

Result __wrap_svcBreak(u32 reason, uintptr_t address, uintptr_t size) {
    g_dbg_brk = ((u64)reason << 32) | (u32)(uintptr_t)__builtin_return_address(0);
    svcSleepThread(300000000ULL);
    return __real_svcBreak(reason, address, size);
}

void __wrap_svcExitProcess(void) {
    g_dbg_exit = (u32)(uintptr_t)__builtin_return_address(0);
    svcSleepThread(300000000ULL);
    __real_svcExitProcess();
    for (;;) {
    }
}

void diagAbortWithResult(Result rc) {
    if (envHasHeapOverride()) {
        volatile u32 *word = (volatile u32 *)((char *)envGetHeapOverrideAddr() - LOADER_STACK_SIZE);
        word[1] = (u32)rc;
        word[0] = (u32)rc;
    }
    svcSleepThread(300000000ULL);
    svcBreak(0, (u64)(uintptr_t)&rc, sizeof(rc));
    for (;;) {
    }
}

/* 1: static constructors of the game image have started to run. */
__attribute__((constructor(101))) static void boot_stage_constructors(void) {
    boot_stage(1);
}

/* 2: libounce's __appInit has called the user hook. */
void userAppInit(void) {
    boot_stage(2);
}

/* libnx's own exit path: runs __appExit (which arms the applet exit) and
 * then the loader's exit function.  newlib's exit()/_exit() bypasses it, and
 * svcExitProcess skips the applet's exit command entirely. */
void __libnx_exit(int rc) __attribute__((noreturn));

void CtrPlatform_ExitProcess(void) {
    CtrPlatform_Shutdown();
    __libnx_exit(0);
}

/* stderr may not exist yet when the game starts; write a breadcrumb through
 * the FS service, as Dusklight's exit trace does, so the last reached stage
 * is readable even if stdio never opens. */
#define BOOT_LOG_MAX 4096

static void early_log(const char *line) {
    static bool boot_log_started;
    FsFileSystem fs;
    FsFile file;
    s64 size = 0;
    const char *path = "/switch/emerald-nx2/boot.log";

    const Result open_rc = fsOpenSdCardFileSystem(&fs);
    g_dbg_note = (g_dbg_note << 8) ^ open_rc; /* last opens' results, folded */
    if (R_FAILED(open_rc)) {
        g_dbg_note = 0xF000000000000000ULL | open_rc;
        return;
    }
    fsFsCreateDirectory(&fs, "/switch");
    fsFsCreateDirectory(&fs, "/switch/emerald-nx2");
    /* boot.log is only the breadcrumb of this launch: recreate it on the first
     * line, so repeated launches cannot grow it. */
    if (!boot_log_started) {
        boot_log_started = true;
        fsFsDeleteFile(&fs, path);
        fsFsCreateFile(&fs, path, 0, 0);
    }
    if (R_SUCCEEDED(fsFsOpenFile(&fs, path, FsOpenMode_Write | FsOpenMode_Append, &file))) {
        fsFileGetSize(&file, &size);
        if (size + (s64)strlen(line) <= BOOT_LOG_MAX) {
            fsFileWrite(&file, size, line, strlen(line), FsWriteOption_Flush);
        }
        fsFileClose(&file);
    }
    fsFsClose(&fs);
}

/* The process's free memory in bytes (for the video log's state changes). */
unsigned long long SwitchFreeMem(void) {
    u64 total = 0, used = 0;
    svcGetInfo(&total, 21, CUR_PROCESS_HANDLE, 0);
    svcGetInfo(&used, 22, CUR_PROCESS_HANDLE, 0);
    return total > used ? total - used : 0;
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    boot_stage(3); /* main entered */

    /* Breadcrumbs through the FS service, before stdio needs a mounted sdmc:
     * if the process dies before the log exists, these say how far it got. */
    early_log("Emerald NX: main entered\n");
    {
        u64 total = 0, used = 0;
        char line[128];
        svcGetInfo(&total, 21, CUR_PROCESS_HANDLE, 0);
        svcGetInfo(&used, 22, CUR_PROCESS_HANDLE, 0);
        snprintf(line, sizeof(line), "Emerald NX: app memory total 0x%llx used 0x%llx free 0x%llx\n",
                 (unsigned long long)total, (unsigned long long)used, (unsigned long long)(total - used));
        early_log(line);
    }
    {
        extern void switch_arm_calibrate(void);
        extern uint64_t switch_arm_freq(void);
        extern uint64_t g_arm_cntfrq, g_arm_measured;
        char line[160];
        switch_arm_calibrate();
        snprintf(line, sizeof(line), "Emerald NX: counter cntfrq %llu Hz, measured %llu Hz, using %llu Hz\n",
                 (unsigned long long)g_arm_cntfrq, (unsigned long long)g_arm_measured,
                 (unsigned long long)switch_arm_freq());
        early_log(line);
    }
    boot_stage(4);
    fsdevMountSdmc();
    boot_stage(5);
    early_log("Emerald NX: sdmc mounted\n");
    boot_stage(6);
    mkdir("sdmc:/switch", 0777);
    mkdir(APP_DIR, 0777);
    mkdir(APP_DIR "/data", 0777);

    /* One rotation per launch: the previous run stays available for support,
     * and the current log is capped in switch_log.c. */
    boot_stage(7);
    remove(APP_DIR "/emerald-nx-prev.log");
    rename(LOG_PATH, APP_DIR "/emerald-nx-prev.log");
    if (freopen(LOG_PATH, "w", stderr)) {
        setvbuf(stderr, NULL, _IOLBF, 0);
        early_log("Emerald NX: emerald-nx.log opened\n");
    }
    boot_stage(8);
    fprintf(stderr, "Emerald NX: log capped at 1 MiB, previous run at emerald-nx-prev.log\n");
    fprintf(stderr, "Emerald NX: starting (applet %d)\n", appletGetAppletType());
    fflush(stderr);

    fprintf(stderr, "Emerald NX: operation mode\n");
    fflush(stderr);
    boot_stage(9);
    const AppletOperationMode mode = appletGetOperationMode();
    boot_stage(10);
    /* The docked height: 1080 unless sdmc:/switch/emerald-nx2/resolution.txt
     * holds another number, 720 to 2160 (1440 or 2160 for more pixels). */
    extern int gNxDockedHeight, gNxHandheldHeight;
    {
        /* resolution.txt: the docked height, then (optional) the handheld one,
         * e.g. "2160 1080". The handheld screen is 720p: a larger window is
         * drawn at that size and scaled down by the system. */
        FILE *rf = fopen("sdmc:/switch/emerald-nx2/resolution.txt", "r");
        int docked = 0, handheld = 0, got = 0;

        if (rf != NULL) {
            got = fscanf(rf, "%d %d", &docked, &handheld);
            fclose(rf);
            if (got >= 1 && docked >= 720 && docked <= 2160)
                gNxDockedHeight = docked;
            if (got >= 2 && handheld >= 720 && handheld <= 2160)
                gNxHandheldHeight = handheld;
            fprintf(stderr, "Emerald NX: resolution.txt: docked %d, handheld %d lines\n",
                    gNxDockedHeight, gNxHandheldHeight);
        }
    }
    const int height = mode == AppletOperationMode_Console ? gNxDockedHeight : gNxHandheldHeight;
    const int width = ((height * 16 / 9) + 1) / 2 * 2;

    fprintf(stderr, "Emerald NX: video size %dx%d\n", width, height);
    fflush(stderr);
    AndroidVideo_ChooseWidth(width, height);
    AndroidVideo_SetSingleScreen(true);
    fprintf(stderr, "Emerald NX: video configured\n");
    fflush(stderr);

    fprintf(stderr, "Emerald NX: platform init\n");
    fflush(stderr);
    /* Mesa (OunceVK/Zink) reports its GPU, driver and shader-cache lines in the log. */
    setenv("MESA_LOG_LEVEL", "debug", 1);
    boot_stage(11);
    if (!CtrPlatform_Init()) {
        boot_stage(90);
        CtrPlatform_Fatal("platform initialization failed");
    }
    boot_stage(12);
    fprintf(stderr, "Emerald NX: platform initialized\n");
    fflush(stderr);
    g_trace_pause = false; /* boot is over: stop pausing around every IPC/svc */

    CtrPlatformHooks hooks = {0};
    hooks.vblank = CtrGame_VBlank;
    hooks.videoPresent = CtrVideo_Present;
    CtrPlatform_SetHooks(&hooks);

    if (!CtrPlatform_BeginFrame()) {
        boot_stage(91);
        CtrPlatform_Shutdown();
        return 0;
    }

    /* AgbMain owns the loop; this returns only through the platform's exit
     * path (soft reset or quit). */
    boot_stage(13);
    CtrGame_Init();
    boot_stage(92);
    CtrPlatform_Shutdown();
    return 0;
}
