/*
 * SCREEN CLOCK (the Switch): the hour, with the sun rising, up or setting, or the moon, at the top right of the field while the panel is closed, in one of
 * five looks (3ds_bottom_clock_draw.inc), laid over the picture by the
 * compositor (CtrVideo_SetClock).
 */
#ifdef PLATFORM_SWITCH

#include "3ds_bottom_clock_draw.inc"

bool CtrBottom_PanelShown(void);

/* The menu's own font writes the hour on a corner of a scratch canvas, which
 * is read back as a mask of its glyphs. */
static void ClockMask(const char *time, ClockText *t)
{
    static u16 canvas[W * H] __attribute__((aligned(32)));
    u16 *const dst = sDst;
    const int ox = sOX, oy = sOY, cx0 = sClipX0, cy0 = sClipY0, cx1 = sClipX1, cy1 = sClipY1;
    const u16 key = PackRgb(255, 0, 255);
    const u8 *str;

    ResolveFonts();
    str = Ascii(time);
    sDst = canvas;
    sOX = sOY = 0;
    sClipX0 = sClipY0 = 0;
    sClipX1 = W;
    sClipY1 = H;
    FillRect(0, 0, 50, 20, key);
    StyledStr(&sNormal, str, 1, 1, STYLE_INK);
    sDst = dst;
    sOX = ox;
    sOY = oy;
    sClipX0 = cx0;
    sClipY0 = cy0;
    sClipX1 = cx1;
    sClipY1 = cy1;

    memset(t->px, 0, sizeof(t->px));
    t->width = StrWidth(&sNormal, str) + 1;
    t->top = -1;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 48; ++x)
        {
            const u16 c = canvas[(x + 1) * H + (H - 1 - (y + 1))];

            if (c == key)
                continue;
            /* The dark of STYLE_INK is the ink, the light its shadow. */
            t->px[y][x] = ((c >> 5) & 63u) < 32u ? 1 : 2;
            if (t->px[y][x] == 1 && t->top < 0)
                t->top = y;
        }
    if (t->top < 0)
        t->top = 3;
}

static void ScreenClockTick(void)
{
    static uint32_t picture[CLK_W * CLK_H];
    static ViewState view;
    static u32 drawn = 0xFFFFFFFF;
    static ClockText text;
    char time[8];
    int style = CtrExtras_Get("screen_clock");
    unsigned part;
    u32 now;

    /* The field alone: nothing over a battle, a menu or a fade to black. */
    if (!sInGame || gMain.inBattle || gMain.callback2 != CB2_Overworld || gPaletteFade.active
     || !CtrVideo_SingleScreen() || style <= 0 || style > 5 || CtrBottom_PanelShown())
    {
        CtrVideo_SetClock(NULL, 0.0f);
        drawn = 0xFFFFFFFF;
        return;
    }
    SnapshotClock(&view);
    part = ClockPart(&view); /* 0 dawn, 1 day, 2 dusk, 3 night */
    now = (view.clockValid ? view.clockMinute * 4u + part : 0xFFF0u) * 8u + (u32)style;
    if (now == drawn)
        return;
    drawn = now;
    if (view.clockValid)
        snprintf(time, sizeof(time), "%02u:%02u", view.clockMinute / 60u, view.clockMinute % 60u);
    else
        strcpy(time, "--:--");
    ClockMask(time, &text);
    CtrVideo_SetClock(picture, ClockPaint(picture, style, part == 0 ? CLK_DAWN : part == 1 ? CLK_DAY : part == 2 ? CLK_DUSK : CLK_NIGHT, &text));
}

#endif
