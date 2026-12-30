/*
 * RESTART (the Switch): the question before the game goes back to the title
 * without closing the application. Asked by the button under the running shoes
 * on the map and, unless RESET WARNING is off, by L+R+START+SELECT wherever a
 * game is on. It is drawn over the whole picture by the compositor, so it shows
 * in the field, in battle and in any menu. YES presses the chord for the game.
 * What was not saved is lost, so NO starts marked.
 *
 * sRestart: 0 no question, 1 up with NO marked, 2 with YES.
 */
#ifdef PLATFORM_SWITCH

static void PressOnce(u16 keys);
static void LeaveFocus(void);

/* The question had this frame's buttons and touches; the chord is still down. */
static bool8 sRestartOwns, sRestartLatch;

#define RESTART_Y (HEAD_Y + HEAD_H + 4)

static bool8 RestartShown(u8 mode, u8 screen, bool8 mapFly)
{
    return mode == MODE_FIELD && screen == SCR_MAP && !mapFly && CtrVideo_SingleScreen();
}

/* A circular arrow, as the approved mockup's: a bit a pixel, the left one
 * high. */
#define RESTART_ARROW_W 16
#define RESTART_ARROW_H 16
static const u32 sRestartArrow[RESTART_ARROW_H] = {
    0x00100, 0x001C0, 0x007E0, 0x01FF8, 0x03FFC, 0x079FF, 0x071FC, 0x0E1F0, 0x0E1DC, 0x0E11C, 0x0E01C, 0x07038, 0x07878, 0x03FF0, 0x01FE0, 0x00780,
};

static void DrawRestartButton(const ViewState *s)
{
    static const Rgb ink = {32, 120, 88}, lit = {255, 255, 255};
    const bool8 pressed = s->pressed == HIT_COLUMN + COL_RESTART;
    const u8 state = pressed ? PLATE_STATE_PRESSED : s->focus == COL_RESTART ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL;
    int oy = Plate(RUN_X, RESTART_Y, RUN_W, HEAD_H, pressed ? sEmerald : sLight, state);

    for (int row = 0; row < RESTART_ARROW_H; ++row)
        for (int col = 0; col < RESTART_ARROW_W; ++col)
            if (sRestartArrow[row] & (1u << (RESTART_ARROW_W - 1 - col)))
                FillRgb(RUN_X + (RUN_W - RESTART_ARROW_W) / 2 + col, oy + (HEAD_H - RESTART_ARROW_H) / 2 + row, 1, 1,
                        pressed ? lit : ink);
    AddHit(RUN_X - 1, RESTART_Y - 1, W - RUN_X + 1, HEAD_H + 4, HIT_COLUMN + COL_RESTART);
}

static void DrawRestart(const ViewState *s)
{
    /* Not over a choice menu (the market's BUY/SELL), which has the area. */
    if (RestartShown(s->mode, s->screen, s->mapFly) && !s->fm.count && !s->fl.count)
        DrawRestartButton(s);
}

/* L+R+START+SELECT asks first: a game on, and the warning not turned off. */
static bool8 RestartAsks(void)
{
    return sInGame && CtrVideo_SingleScreen() && CtrExtras_Get("reset_ask") != 0;
}

/* The question alone, on a canvas of its own for the compositor. */
static void DrawRestartAsk(u8 pressed)
{
    static u16 canvas[W * H] __attribute__((aligned(32)));
    static ViewState view;
    static u8 body[160];
    u16 *const dst = sDst;
    const int ox = sOX, oy0 = sOY, cx0 = sClipX0, cy0 = sClipY0, cx1 = sClipX1, cy1 = sClipY1, hits = sHitCount;
    int top = POP_Y + 6 + POP_TITLE_H + 6, room = POP_BUTTON_Y - 4 - top, lines, oy;
    const int bw = (POP_W - 12 - 6) / 2;
    const u8 *title;

    ResolveFonts();
    sDst = canvas;
    sOX = sOY = 0;
    sClipX0 = sClipY0 = 0;
    sClipX1 = W;
    sClipY1 = H;
    view.pressed = pressed;
    /* What shows round the plate's corners. */
    FillRect(POP_X, POP_Y, POP_W, POP_H, PackRgb(8, 16, 16));
    Plate(POP_X, POP_Y, POP_W, POP_H, sCreamPlate, PLATE_STATE_NORMAL);
    oy = PlateEx(POP_X + 6, POP_Y + 6, POP_W - 12, POP_TITLE_H, sRedPlate, PLATE_STATE_NORMAL, 0, 30, 3, 0);
    title = Ascii(CTR_TEXT("RESTART THE GAME?", "¿REINICIAR EL JUEGO?", "RELANCER LE JEU ?", "RIAVVIARE IL GIOCO?",
                           "REINICIAR O JOGO?", "SPIEL NEU STARTEN?", "RESTART THE GAME?"));
    TextIn(title, POP_X + 6, oy, POP_W - 12, POP_TITLE_H, FitFont(&sSmall, title, POP_W - 24), 'c', STYLE_WHITE, 6);
    CtrLocale_ToGame(body, sizeof(body), CTR_TEXT(
        "Progress you have not saved will be lost.", "Se perderá el progreso no guardado.",
        "La progression non sauvegardée sera perdue.", "I progressi non salvati andranno persi.",
        "O progresso não salvo será perdido.", "Nicht gespeicherter Fortschritt geht verloren.",
        "Progress you have not saved will be lost."));
    lines = TextLines(body, 0, 0, POP_W - 24, POP_LINE_H, room / POP_LINE_H, &sSmall, STYLE_INK, FALSE);
    TextLines(body, POP_X + 12, top + (room - lines * POP_LINE_H) / 2, POP_W - 24, POP_LINE_H, room / POP_LINE_H,
              &sSmall, STYLE_INK, TRUE);
    PopupButton(POP_X + 6, bw, sRestart == 2 ? sRedPlate : sCancelGrey, CTR_TEXT("YES", "SÍ", "OUI", "SÌ", "SIM", "JA", "YES"), HIT_YES,
                sRestart == 2, &view);
    PopupButton(POP_X + POP_W - 6 - bw, bw, sRestart == 1 ? sRedPlate : sCancelGrey, CTR_TEXT("NO", "NO", "NON", "NO", "NÃO", "NEIN", "NO"),
                HIT_NO, sRestart == 1, &view);
    sDst = dst;
    sOX = ox;
    sOY = oy0;
    sClipX0 = cx0;
    sClipY0 = cy0;
    sClipX1 = cx1;
    sClipY1 = cy1;
    sHitCount = hits; /* its taps are told apart by place (RestartTouch) */
    CtrVideo_SetAsk(canvas, POP_X, POP_Y, POP_W, POP_H);
}

static void OpenRestart(void)
{
    sRestart = 1;
    PlaySE(SE_SELECT);
}

static void AnswerRestart(bool8 yes)
{
    sRestart = 0;
    CtrVideo_SetAsk(NULL, 0, 0, 0, 0);
    sForceRedraw = TRUE;
    PlaySE(SE_SELECT);
    if (yes)
    {
        LeaveFocus();
        PressOnce(CTR_SOFT_RESET_KEYS);
    }
    /* The button that answered is not the game's too. */
    sSwallow = TRUE;
}

/* The button of the question under a touch, or HIT_NONE. */
static u8 RestartTouch(int x, int y)
{
    const int bw = (POP_W - 12 - 6) / 2;

    if (y < POP_BUTTON_Y || y >= POP_BUTTON_Y + POP_BUTTON_H + 2)
        return HIT_NONE;
    if (x >= POP_X + 6 && x < POP_X + 6 + bw)
        return HIT_YES;
    if (x >= POP_X + POP_W - 6 - bw && x < POP_X + POP_W - 6)
        return HIT_NO;
    return HIT_NONE;
}

/*
 * Every frame: the chord asks, and while the question is up it has the
 * buttons and the touches. LEFT and RIGHT mark YES or NO, A presses the marked
 * one, B (or X) is NO.
 */
static void RestartTick(void)
{
    static u8 drawn, drawnPressed, held = HIT_NONE;
    const CtrInput *in = CtrInput_Get();
    const bool8 chord = (in->held & CTR_SOFT_RESET_KEYS) == CTR_SOFT_RESET_KEYS;
    u8 pressed = HIT_NONE;

    sRestartOwns = sRestart != 0;
    if (!chord)
        sRestartLatch = FALSE;
    else if (!sRestartLatch && !sRestart && !gSoftResetDisabled && RestartAsks())
    {
        sRestartLatch = TRUE;
        sRestartOwns = TRUE;
        OpenRestart();
    }
    if (!sRestart)
    {
        drawn = 0;
        held = HIT_NONE;
        return;
    }
    sRestartOwns = TRUE;
    if (in->touchActive)
    {
        /* A touch that began before the question does not answer it. */
        const u8 at = RestartTouch(in->touchX, in->touchY);

        if (in->touchDown)
            held = at;
        else if (at != held)
            held = HIT_NONE;
        pressed = held;
    }
    else if (held != HIT_NONE)
    {
        const bool8 yes = held == HIT_YES;

        held = HIT_NONE;
        AnswerRestart(yes);
        return;
    }
    if (drawn)
    {
        if (in->down & (DPAD_LEFT | DPAD_RIGHT))
        {
            sRestart = 3 - sRestart;
            PlaySE(SE_SELECT);
        }
        else if (in->down & A_BUTTON)
        {
            AnswerRestart(sRestart == 2);
            return;
        }
        else if ((in->down & B_BUTTON) || (in->physicalDown & CTR_KEY_X))
        {
            AnswerRestart(FALSE);
            return;
        }
    }
    if (drawn != sRestart || drawnPressed != pressed)
    {
        drawn = sRestart;
        drawnPressed = pressed;
        DrawRestartAsk(pressed);
    }
}

#endif
