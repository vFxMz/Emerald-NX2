/*
 * Features of the 3DS backend not on Android yet, answered as the 3DS
 * answers when they are off: local wireless (no adapter session), the
 * Pokédex device on the top screen, the frame profiler.
 */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "3ds_platform.h"
#include "3ds_dex_top.h"

/* ── The Pokédex on the top screen (3ds_dex_top.c) ─────────────────────── */
void CtrDexTop_Show(uint16_t national, const uint16_t *picture, unsigned frames, const char *name)
{
    (void)national; (void)picture; (void)frames; (void)name;
}
void CtrDexTop_BackdropBegin(void) {}
void CtrDexTop_BackdropRow(unsigned y, const uint16_t *row) { (void)y; (void)row; }
bool CtrDexTop_BackdropComplete(void) { return true; }
void CtrDexTop_Hide(void) {}
bool CtrDexTop_Active(void) { return false; }

/* ── Profiler (3ds_prof.c) ────────────────────────────────────────────── */
struct CtrVideoFrameReport;
void CtrProf_EndFrame(float workMs, unsigned kind, unsigned flags, uint64_t frame,
                      const struct CtrVideoFrameReport *report)
{
    (void)workMs; (void)kind; (void)flags; (void)frame; (void)report;
}
void CtrProf_LogIdentity(void)
{
    extern const char gCtrBuildVersion[], gCtrBuildCommit[];
    (void)gCtrBuildCommit;
    CtrLog_Write(CTR_LOG_BOOT, "Emerald %s", gCtrBuildVersion);
}
static uintptr_t sScene;
uintptr_t CtrProf_Scene(void) { return sScene; }
void CtrProf_Close(void) {}
uint32_t Port_ProfTick(void) { return 0; }
void Port_ProfAdd(unsigned section, uint32_t start) { (void)section; (void)start; }
void Port_ProfScene(const void *callback2) { sScene = (uintptr_t)callback2; }

/* -- The top screen's panels (3ds_top_panel.c, 3ds_dex_top.c): not drawn here. */
#include "3ds_top_panel.h"
static uint16_t sTopPanel[CTR_TOP_PANEL_W * CTR_TOP_PANEL_H];
uint16_t *CtrTopPanel_Canvas(void) { return sTopPanel; }
void CtrTopPanel_Show(void) {}
void CtrTopPanel_Keep(unsigned dark) { (void)dark; }
void CtrTopPanel_KeepWhite(unsigned light) { (void)light; }
bool CtrTopPanel_Active(void) { return false; }
void CtrDexTop_Pose(int dx, int dy, float a, float b, float c, float d, bool hidden, bool second)
{
    (void)dx; (void)dy; (void)a; (void)b; (void)c; (void)d; (void)hidden; (void)second;
}

/* -- Frame profiler hooks the game calls (3ds_prof.c). */
unsigned Port_ProfOn(void) { return 0; }
void Port_ProfBattle(unsigned animKind, unsigned animId, unsigned battle, unsigned sprites)
{
    (void)animKind; (void)animId; (void)battle; (void)sprites;
}

/* -- Video features of the 3DS backend this one does not have yet (3ds_video.c's
 * fly cutscene, scanline alpha/window effects, the stage's cover and the
 * counters of the GPU work): answered as the 3DS answers with them off. */
#include <stddef.h>
bool CtrVideo_FlyActive(void) { return false; }
bool CtrVideo_FlyBegin(float dirX, float dirZ) { (void)dirX; (void)dirZ; return false; }
bool CtrVideo_FlyBusy(void) { return false; }
void CtrVideo_FlyCancel(void) {}
bool CtrVideo_FlyHovers(void) { return false; }
bool CtrVideo_FlyLanding(float *share) { (void)share; return false; }
bool CtrVideo_FlyPossible(void) { return false; }
bool CtrVideo_FlyProgress(float *share) { (void)share; return false; }
bool CtrVideo_FlySky(unsigned *frame, unsigned *frames) { (void)frame; (void)frames; return false; }
bool CtrVideo_FlySkyShown(void) { return false; }
void CtrVideo_GpuOpsFlush(void) {}
void CtrVideo_LookDown(bool on) { (void)on; }
void CtrVideo_NoteLineDropped(void) {}
bool CtrVideo_ObjVramSyncChanged(unsigned offset, unsigned bytes, uint32_t token, bool *changed)
{
    (void)offset; (void)bytes; (void)token; (void)changed;
    return false;
}
void CtrVideo_PagesGapRevoke(void) {}
void CtrVideo_SetLineAlpha(const uint16_t *values, unsigned lines) { (void)values; (void)lines; }
void CtrVideo_SetLineWindowInside(const uint16_t *values) { (void)values; }
void CtrVideo_SetStageContest(bool contest) { (void)contest; }
void CtrVideo_TexelsWritten(void) {}
void CtrVideo_VoxelTerrainPart(void) {}
void CtrVideo_VoxelTerrainRecorded(void) {}
uint32_t CtrVideo_VramToken(void) { return 0; }
struct C3D_Tex;
struct C3D_Tex *CtrVideo_LogicalTexture(void) { return NULL; }
