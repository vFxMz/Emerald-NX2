/* Part of 3ds_bottom_ui.c: the dock and the header walked with the buttons (X). */

/* ------------------------------------------------------------------------ */
/* The dock and the header by the buttons (X)                              */
/* ------------------------------------------------------------------------ */

/*
 * X gives the dock a focus: LEFT and RIGHT walk its buttons, UP goes to the
 * header (Y, the title while it is the wild list's toggle, RUN) and DOWN
 * back; A does what a tap would, B or X again gives the buttons back to the
 * game. While the dock has them the game sees none, so the player stands
 * still. Opened with A, the options take the focus into their panel (up and
 * down through the rows, left and right or A to change one, L and R through
 * the groups, B back to the dock) and the save screen takes A for YES and B
 * for NO; the game's own screens (party, bag, Pokédex, PokéNav) take the
 * buttons themselves, and X inside them brings the focus back to the dock
 * to go somewhere else.
 */
static bool8 NativeBackToDock(void);
static bool8 NativeListAtEnd(void);
static bool8 NativeListAtStart(void);
static u8 PokenavEnds(void);
static u8 HeaderFocus(void);

/* The bag's list, opened from the mart to sell. */
static bool8 SellListShown(void)
{
    return sShown.native == NATIVE_BAG && sShown.mode == MODE_BAG_MENU
        && sShown.bv.state == CTR_BAG_VIEW_LIST && gBagPosition.location == ITEMMENULOCATION_SHOP;
}

/* An answer to its question: YES closes the bag, as its CLOSE BAG. */
static void SellAnswer(bool8 yes)
{
    sSellAsk = FALSE;
    sSwallow = sForceRedraw = TRUE;
    if (yes)
        CtrBag_Close();
    else
        PlaySE(SE_SELECT);
}

#ifdef PLATFORM_SWITCH
static uint16_t NameShoulders(uint16_t held);   /* 3ds_bottom_naming.inc */
#endif

uint16_t CtrBottom_FilterKeys(uint16_t held)
{
#ifdef PLATFORM_SWITCH
    /* The restart question has every button, and the chord asks it instead of
     * resetting (3ds_bottom_restart.inc; YES presses it as an injected key). */
    if (sRestart)
        return 0;
    if ((held & CTR_SOFT_RESET_KEYS) == CTR_SOFT_RESET_KEYS && !gSoftResetDisabled && RestartAsks())
        return 0;
    held = NameShoulders(held);
#endif
#ifdef PLATFORM_SWITCH
    /* The mart's YES and NO stand side by side (3ds_bottom_shop.inc) and the
     * game's menu walks up and down: LEFT and RIGHT move between them. */
    /* So do the bag's and the party's ("teach this move?"). */
    if ((sShown.native == NATIVE_SHOP && sShown.sh.state == CTR_SHOP_VIEW_YESNO)
     || (sShown.native == NATIVE_BAG && sShown.bv.state == CTR_BAG_VIEW_YESNO)
     || (sShown.native == NATIVE_PARTY && sShown.pv.yesNo && !sShown.liveParty))
        held = (held & ~(DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT))
             | (held & DPAD_LEFT ? DPAD_UP : 0) | (held & DPAD_RIGHT ? DPAD_DOWN : 0);
#endif
    /* The soft reset's chord reaches the game whatever has the buttons
     * (main.c reads it from them), and only that; not while the game
     * forbids the reset (a link save). */
    if ((held & CTR_SOFT_RESET_KEYS) == CTR_SOFT_RESET_KEYS && !gSoftResetDisabled)
        return sFocus != FOCUS_NONE || sInside != INSIDE_NONE || sSwallow || sFmCancel ? CTR_SOFT_RESET_KEYS : held;
    if (sNativeBPass && (sFocus != FOCUS_NONE || sInside != INSIDE_NONE || !NativeBackToDock()))
        sNativeBPass = FALSE;
    /* The second B after the dock has the focus closes the game's screen;
     * not the B still held from the first press. */
    if (sNativeBPass && !sSwallow && (held & B_BUTTON))
    {
        sNativeBPass = FALSE;
        return held;
    }
    if (sSellAsk)
        return 0;
    if ((held & B_BUTTON) && !sSwallow && SellListShown())
    {
        sSellAsk = sSellAskNew = sSwallow = sForceRedraw = TRUE;
        sSellSel = 0;
        PlaySE(SE_SELECT);
        return 0;
    }
    /* A bag that goes back to the menu that opened it has no dock: its B
     * (and the list's ends) are the game's. */
    if (sFocus == FOCUS_NONE && sInside == INSIDE_NONE && !sSwallow && !sMapFly
        && CtrVideo_SingleScreen() && !BagReturnsToMenu(sShown.mode)
        && (((held & B_BUTTON) && NativeBackToDock())
            || ((held & DPAD_DOWN) && (NativeListAtEnd() || PokenavEnds() == 2))
            || ((held & DPAD_UP) && (NativeListAtStart() || PokenavEnds() == 1))))
    {
        u8 header = HeaderFocus();

        if ((held & DPAD_UP) && header == FOCUS_NONE)
            return held;
        sFocus = (held & DPAD_UP) ? header : sShown.screen < SCR_COUNT ? sShown.screen : SCR_BAG;
        sSwallow = TRUE;
        sNativeBFocus = (held & B_BUTTON) != 0;
        sNativeDownFocus = (held & DPAD_DOWN) != 0;
        sNativeUpFocus = (held & DPAD_UP) != 0;
        sForceRedraw = TRUE;
        PlaySE(SE_SELECT);
        return 0;
    }
    return sFocus != FOCUS_NONE || sInside != INSIDE_NONE || sSwallow || sMapFly || sFmCancel ? 0 : held;
}

/* A game screen's main list takes B back to the dock, as OPTIONS does; its
 * submenus keep B for themselves (cancel, quantity, a question). */
static bool8 NativeBackToDock(void)
{
    /* Only a section in the dock, never a whole-screen menu or a battle's
     * hidden menu: there is no dock to go back to there. */
    if (!sShown.native || gMain.inBattle || sShown.screen >= SCR_COUNT)
        return FALSE;
    switch (sShown.native)
    {
    case NATIVE_BAG:
        return sShown.bagView == BAG_VIEW_SECTION && sShown.bv.state == CTR_BAG_VIEW_LIST;
    case NATIVE_PARTY:
        return sShown.bagView == BAG_VIEW_SECTION && sShown.pv.state == CTR_PARTY_VIEW_LIST
            && gPartyMenu.menuType == PARTY_MENU_TYPE_FIELD;
    case NATIVE_DEX:
    case NATIVE_SUMMARY:
        return TRUE;
    }
    return FALSE;
}

/* DOWN on the last row of a native list leaves for the dock, where the
 * categories are. */
static bool8 NativeListAtEnd(void)
{
    if (!sShown.native || gMain.inBattle || sShown.screen >= SCR_COUNT)
        return FALSE;
    switch (sShown.native)
    {
    case NATIVE_BAG:
        return sShown.bagView == BAG_VIEW_SECTION && sShown.bv.state == CTR_BAG_VIEW_LIST
            && sShown.bv.cursor + 1 >= sShown.bv.numRows
            && sShown.bv.scroll + sShown.bv.numRows >= sShown.bv.total;
    case NATIVE_DEX:
        return sShown.dx.state == CTR_DEX_VIEW_LIST && sShown.dx.count > 0
            && sShown.dx.selected + 1 >= sShown.dx.count;
    case NATIVE_PARTY:
        /* PARTY_SIZE + 1 is the party menu's CANCEL, its last entry.  Read
         * the game's cursor live: the drawn snapshot is one frame behind
         * the input, and a DOWN just after UP out of CANCEL saw CANCEL
         * still and left for the dock instead of moving within the party. */
        {
            static struct CtrPartyView view;

            return sShown.bagView == BAG_VIEW_SECTION && CtrParty_GetView(&view)
                && view.state == CTR_PARTY_VIEW_LIST && view.cursor >= PARTY_SIZE + 1;
        }
    }
    return FALSE;
}

/* The section's bag list is on show and can take a row from the dock. */
static bool8 BagListEnterable(void)
{
    return sShown.native == NATIVE_BAG && !gMain.inBattle && sShown.screen < SCR_COUNT
        && sShown.bagView == BAG_VIEW_SECTION && sShown.bv.state == CTR_BAG_VIEW_LIST
        && sShown.bv.total > 0;
}

/* The tracker's controls, row by row: its three status buttons, the party
 * slots with a Pokémon, then FALLEN MARK and MARK FAINTED.  Only what a tap
 * could use is focusable. */
static int NuzlockeRow(u8 row, u8 *ids, int max)
{
    int n = 0;

    switch (row)
    {
    case 0:
        if (sShown.nuzStatus >= 0)
            for (int i = 0; i < 3 && n < max; ++i)
                ids[n++] = HIT_NUZ_STATUS + i;
        break;
    case 1:
        for (int i = 0; i < PARTY_SIZE && n < max; ++i)
            if (sShown.party[i].species)
                ids[n++] = HIT_NUZ_SLOT + i;
        break;
    case 2:
        if (n < max)
            ids[n++] = HIT_NUZ_FALLEN;
        if (n < max)
            ids[n++] = HIT_NUZ_FAINTED;
        break;
    }
    return n;
}

/* The focused control's row and place in it, or -1 when it is gone. */
static int NuzlockeFocusRow(int *col)
{
    u8 ids[PARTY_SIZE];

    for (int row = 0; row < 3; ++row)
    {
        int n = NuzlockeRow(row, ids, PARTY_SIZE);

        for (int i = 0; i < n; ++i)
            if (ids[i] == sNuzFocus)
            {
                *col = i;
                return row;
            }
    }
    return -1;
}

/* The last control on the tracker: MARK FAINTED. */
static void NuzlockeFocusLast(void)
{
    u8 ids[PARTY_SIZE];
    int n;

    for (int row = 2; row >= 0; --row)
        if ((n = NuzlockeRow(row, ids, PARTY_SIZE)) > 0)
        {
            sNuzFocus = ids[n - 1];
            return;
        }
    sNuzFocus = HIT_NUZ_FAINTED;
}

/* UP and DOWN between the tracker's rows: the first row goes to the header,
 * the last row back to the dock. */
static void NuzlockeMove(int dir)
{
    u8 ids[PARTY_SIZE];
    int col = 0, row = NuzlockeFocusRow(&col), n;

    if (row < 0)
    {
        NuzlockeFocusLast();
        sForceRedraw = TRUE;
        return;
    }
    for (int r = row + dir; r >= 0 && r < 3; r += dir)
    {
        n = NuzlockeRow(r, ids, PARTY_SIZE);
        if (n <= 0)
            continue;
        sNuzFocus = ids[col < n ? col : n - 1];
        PlaySE(SE_SELECT);
        sForceRedraw = TRUE;
        return;
    }
    if (dir < 0)
    {
        /* Above the first row: the header's Y/RUN. */
        u8 header = HeaderFocus();

        if (header != FOCUS_NONE)
        {
            sInside = INSIDE_NONE;
            sFocus = header;
        }
    }
    else
    {
        /* Below the last row: the dock's NUZLOCKE button. */
        sInside = INSIDE_NONE;
        sFocus = SCR_NUZLOCKE;
    }
    sForceRedraw = TRUE;
    PlaySE(SE_SELECT);
}

/* LEFT and RIGHT within a row, round. */
static void NuzlockeSide(int dir)
{
    u8 ids[PARTY_SIZE];
    int col = 0, row = NuzlockeFocusRow(&col), n;

    if (row < 0)
    {
        NuzlockeFocusLast();
        sForceRedraw = TRUE;
        return;
    }
    n = NuzlockeRow(row, ids, PARTY_SIZE);
    if (n <= 1)
        return;
    col = (col + dir + n) % n;
    sNuzFocus = ids[col];
    PlaySE(SE_SELECT);
    sForceRedraw = TRUE;
}

static void NuzlockeKeys(u16 down)
{
    if (down & B_BUTTON)
    {
        sInside = INSIDE_NONE;
        sFocus = SCR_NUZLOCKE;
        sForceRedraw = TRUE;
        PlaySE(SE_SELECT);
    }
    else if (down & DPAD_UP)
        NuzlockeMove(-1);
    else if (down & DPAD_DOWN)
        NuzlockeMove(1);
    else if (down & DPAD_LEFT)
        NuzlockeSide(-1);
    else if (down & DPAD_RIGHT)
        NuzlockeSide(1);
    else if (down & A_BUTTON)
    {
        int col;

        if (NuzlockeFocusRow(&col) >= 0)
        {
            NuzlockeTap(sNuzFocus);
            sForceRedraw = TRUE;
        }
    }
}

/* The PokéNav screens with a menu of options: the main menu and the
 * Condition search's. */
static bool8 PokenavMenuScreen(u32 screen)
{
    switch (screen)
    {
    case POKENAV_MAIN_MENU:
    case POKENAV_MAIN_MENU_CURSOR_ON_MAP:
    case POKENAV_CONDITION_MENU:
    case POKENAV_CONDITION_SEARCH_MENU:
    case POKENAV_MAIN_MENU_CURSOR_ON_MATCH_CALL:
    case POKENAV_MAIN_MENU_CURSOR_ON_RIBBONS:
        return TRUE;
    }
    return FALSE;
}

/* The PokéNav list screens: their item there is a row of the game's list. */
static bool8 PokenavListScreen(u32 screen)
{
    return screen == POKENAV_CONDITION_SEARCH_RESULTS || screen == POKENAV_RIBBONS_MON_LIST;
}

/* Put the PokéNav on its last item: a menu option at once, a list or the
 * Match Call's options walked to with the presses the touch path uses. */
static bool8 PokenavSelectLast(void)
{
    bool8 ready;
    u32 screen = CtrPokenav_Screen(&ready);
    int cursor, count;
    u8 x, y, width;
    u16 top, selected, shown, total, option, options;

    if (!ready)
        return FALSE;
    if (PokenavMenuScreen(screen))
    {
        count = CtrPokenavMenu_Options(&cursor);
        if (count <= 0)
            return FALSE;
        CtrPokenavMenu_Select(count - 1);
        return TRUE;
    }
    if (PokenavListScreen(screen)
        && CtrPokenavList_View(&x, &y, &width, &top, &selected, &shown, &total) && total > 0)
    {
        if (selected + 1 < total)
            NavStart(NAV_LIST, (s16)(total - 1), 0);
        return TRUE;
    }
    if (screen == POKENAV_MATCH_CALL && CtrPokenavMatchCall_Input(&option, &options) == 1 && options > 0)
    {
        if (option + 1 < options)
            NavStart(NAV_OPTION, (s16)(options - 1), 0);
        return TRUE;
    }
    return FALSE;
}

/* 0 not at an end, 1 at the first item, 2 at the last. */
static u8 PokenavEnds(void)
{
    bool8 ready;
    u32 screen = CtrPokenav_Screen(&ready);
    int cursor, count;
    u8 x, y, width;
    u16 top, selected, shown, total, option, options;

    if (!ready)
        return 0;
    if (PokenavMenuScreen(screen))
    {
        count = CtrPokenavMenu_Options(&cursor);
        if (count <= 0)
            return 0;
        if (cursor <= 0)
            return 1;
        return cursor + 1 >= count ? 2 : 0;
    }
    if (PokenavListScreen(screen)
        && CtrPokenavList_View(&x, &y, &width, &top, &selected, &shown, &total) && total > 0)
    {
        if (selected == 0)
            return 1;
        return selected + 1 >= total ? 2 : 0;
    }
    if (screen == POKENAV_MATCH_CALL && CtrPokenavMatchCall_Input(&option, &options) == 1 && options > 0)
    {
        if (option == 0)
            return 1;
        return option + 1 >= options ? 2 : 0;
    }
    return 0;
}

/* UP on the first row of a native list goes to the header's Y/RUN. */
static bool8 NativeListAtStart(void)
{
    if (!sShown.native || gMain.inBattle || sShown.screen >= SCR_COUNT)
        return FALSE;
    switch (sShown.native)
    {
    case NATIVE_BAG:
        return sShown.bagView == BAG_VIEW_SECTION && sShown.bv.state == CTR_BAG_VIEW_LIST
            && sShown.bv.scroll == 0 && sShown.bv.cursor == 0;
    case NATIVE_DEX:
        return sShown.dx.state == CTR_DEX_VIEW_LIST && sShown.dx.selected == 0;
    }
    return FALSE;
}


/* Whether the dock is on screen: not in battle, not under the boxes or the
 * bag or party menu that a battle, a shop or the PC opens. */
static bool8 ColumnShown(u8 mode)
{
    if (gMain.inBattle)
        return FALSE;
    switch (mode)
    {
    case MODE_FIELD:
    case MODE_POKENAV:
    case MODE_POKEDEX:
    case MODE_CARD:
        return TRUE;
    case MODE_SUMMARY:
        return !ChoosesForScript(mode);
    case MODE_PARTY_MENU:
        return gPartyMenu.menuType == PARTY_MENU_TYPE_FIELD;
    case MODE_BAG_MENU:
        return CtrBag_InWindow() && !BagReturnsToMenu(mode);
    }
    return FALSE;
}

static bool8 ColumnItemAvailable(u8 item)
{
    if (item < SCR_COUNT)
        return (EnabledScreens() >> item) & 1;
    if (item == COL_Y)
        return gSaveBlock1Ptr->registeredItem != ITEM_NONE;
    if (item == COL_TITLE)
        return TitleToggles(&sShown);
#ifdef PLATFORM_SWITCH
    if (item == COL_RESTART)
        return RestartShown(sShown.mode, sShown.screen, sShown.mapFly);
#endif
    return FlagGet(FLAG_SYS_B_DASH);
}

/* The next available button left (dir < 0) or right on the focus's row - the
 * dock's, or the header's - or `from`. */
static u8 ColumnStep(u8 from, int dir)
{
    static const u8 header[] = {COL_Y, COL_TITLE, COL_RUN};

    if (from >= SCR_COUNT)
    {
        int i = 0;

        while (i < (int)ARRAY_COUNT(header) && header[i] != from)
            ++i;
        for (i += dir; i >= 0 && i < (int)ARRAY_COUNT(header); i += dir)
            if (ColumnItemAvailable(header[i]))
                return header[i];
        return from;
    }
    for (int i = from + dir; i >= 0 && i < SCR_COUNT; i += dir)
        if (ColumnItemAvailable(i))
            return i;
    return from;
}

/* UP from the dock: the header's middle (the title), or what of it there is. */
static u8 HeaderFocus(void)
{
    if (ColumnItemAvailable(COL_TITLE))
        return COL_TITLE;
    if (ColumnItemAvailable(COL_Y))
        return COL_Y;
    if (ColumnItemAvailable(COL_RUN))
        return COL_RUN;
    return FOCUS_NONE;
}

static void MoveFocus(u8 *focus, u8 to)
{
    if (to != *focus)
    {
        *focus = to;
        PlaySE(SE_SELECT);
    }
}

/* Gives the buttons back to the game once they are let go. */
static void LeaveFocus(void)
{
    sFocus = FOCUS_NONE;
    sInside = INSIDE_NONE;
    sSwallow = TRUE;
}

/* A on a dock or header button: what a tap on it does, and where the focus
 * goes. */
static void ChooseColumnItem(u8 mode, u8 item)
{
    bool8 gameScreen = IsGameScreenItem(item);

    if (item == COL_RUN || item == COL_RESTART)
    {
        Activate(HIT_COLUMN + item, mode);
        return;
    }
    if (item == COL_TITLE)
    {
        Activate(HIT_MAP_INFO, mode);
        return;
    }
    if (item == COL_Y)
    {
        LeaveFocus();
        Activate(HIT_COLUMN + COL_Y, mode);
        return;
    }
    /* The game's screen on show already: back to it. */
    if (gameScreen && item == sShown.screen && mode != MODE_FIELD)
    {
        LeaveFocus();
        return;
    }
    Activate(HIT_COLUMN + item, mode);
    if (gameScreen)
        LeaveFocus();
    else if (item == SCR_OPTION || item == SCR_SAVE || item == SCR_MAP || item == SCR_CARD
          || item == SCR_NUZLOCKE)
    {
        sFocus = FOCUS_NONE;
        sInside = item == SCR_OPTION ? INSIDE_OPTIONS : item == SCR_SAVE ? INSIDE_SAVE
                : item == SCR_MAP ? INSIDE_MAP : item == SCR_CARD ? INSIDE_CARD : INSIDE_NUZLOCKE;
        sForceRedraw = TRUE;
        if (item == SCR_NUZLOCKE)
            NuzlockeFocusLast();
        if (item == SCR_OPTION)
        {
            sOptLevel = 0;
            sOptFocus = (u8)(OptionStep(0xFF, 1) == 0xFF ? 0 : OptionStep(0xFF, 1));
            sOptBack = OPT_BACK_DOCK;
        }
        if (item == SCR_SAVE)
            sSaveSel = 0;
        if (item == SCR_MAP)
        {
            sMapFocus = 0;
            sMapMoving = FALSE;
        }
    }
}

/* UP from the dock's POKEMON: the party menu's cursor on CANCEL, its last
 * entry, then the game's buttons back. Only once its list is drawn: leaving
 * the focus while the menu was still coming in kept the cursor on the first
 * slot, so the next UP left for the header's RUN without entering the
 * party. */
static bool8 PartyEnterLast(void)
{
    static struct CtrPartyView view;

    if (sNativeStale || sShown.native != NATIVE_PARTY || sShown.pv.state != CTR_PARTY_VIEW_LIST)
        return FALSE;
    CtrParty_SelectLast();
    return CtrParty_GetView(&view) && view.state == CTR_PARTY_VIEW_LIST && view.cursor == PARTY_SIZE + 1;
}

static void SaveKeys(u8 mode, u16 down)
{
    /* NO is the last choice: DOWN from it returns to the dock's SAVE. */
    if (sSaveStep != SAVE_DONE && sSaveStep != SAVE_CLOSE && sSaveStep != SAVE_SAVING && (down & DPAD_DOWN) && sSaveSel == 1)
    {
        sInside = INSIDE_NONE;
        sFocus = SCR_SAVE;
        sForceRedraw = TRUE;
        PlaySE(SE_SELECT);
        return;
    }
    /* YES is the first choice: UP from it goes to the header. */
    if (sSaveStep != SAVE_DONE && sSaveStep != SAVE_CLOSE && sSaveStep != SAVE_SAVING && (down & DPAD_UP) && sSaveSel == 0)
    {
        u8 header = HeaderFocus();

        if (header != FOCUS_NONE)
        {
            sInside = INSIDE_NONE;
            sFocus = header;
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
            return;
        }
    }

    if (sSaveStep != SAVE_DONE && FieldIdle() && (down & (DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT)))
        MoveFocus(&sSaveSel, !sSaveSel);
    else if (down & A_BUTTON)
        Activate(sSaveStep == SAVE_DONE ? HIT_OK : sSaveSel ? HIT_NO : HIT_YES, mode);
    else if (down & B_BUTTON)
        Activate(sSaveStep == SAVE_DONE ? HIT_OK : HIT_NO, mode);
    /* Done or declined, the screen goes back to the map: so does the focus,
     * to the dock. */
    if (sScreen != SCR_SAVE)
    {
        sInside = INSIDE_NONE;
        sFocus = sScreen;
    }
}

/*
 * The CANCEL plate of a menu of the game's drawn as buttons, walked onto with
 * the +Control Pad: DOWN from the last entry takes the cursor there (the
 * game's own menu has no entry for it), A or B chooses it as a tap on it
 * does, and any other direction gives it back to the entries. The game sees
 * no buttons while it is there (CtrBottom_FilterKeys) and none of the presses
 * that walk in or out, so its cursor stays where the player left it.
 *
 * TRUE while the plate has the focus: the dock is not walked meanwhile, there
 * being a menu waiting on the area it would take.
 */
static u8 sFmCancelSerial;      /* the menu the plate took the focus on */

static bool8 FieldMenuCancelKeys(u8 mode, u16 down)
{
    const struct CtrFieldMenuView *v = &sShown.fm;
    bool8 plate = (mode == MODE_FIELD || mode == MODE_PAD || mode == MODE_OFF)
               && v->count && !sShown.fl.count && !v->locked && !v->yesNo && !v->noCancel;

    /* The menu it was on answered or gone. */
    if (sFmCancel && (!plate || v->serial != sFmCancelSerial))
        sFmCancel = FALSE;
    if (!plate)
        return FALSE;
    if (!sFmCancel)
    {
        if (!(down & DPAD_DOWN) || v->cursor + 1 != v->count)
            return FALSE;
        sFmCancel = TRUE;
        sFmCancelSerial = v->serial;
        sSwallow = TRUE;        /* that DOWN is not also a move of the game's cursor */
        PlaySE(SE_SELECT);
        return TRUE;
    }
    if (down & (A_BUTTON | B_BUTTON))
    {
        sFmCancel = FALSE;
        sSwallow = TRUE;
        FieldMenuTap(HIT_FM_CANCEL);
    }
    else if (down & (DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT))
    {
        sFmCancel = FALSE;
        sSwallow = TRUE;
        PlaySE(SE_SELECT);
    }
    return TRUE;
}

static void CardKeys(u8 mode, u16 down)
{
    (void)mode;
    if ((down & B_BUTTON) || (down & DPAD_DOWN))
    {
        sInside = INSIDE_NONE;
        sFocus = SCR_CARD;
        sForceRedraw = TRUE;
        PlaySE(SE_SELECT);
    }
    else if (down & DPAD_UP)
    {
        /* The card is the section's only control: UP reaches the header. */
        u8 header = HeaderFocus();

        if (header != FOCUS_NONE)
        {
            sInside = INSIDE_NONE;
            sFocus = header;
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
        }
    }
    else if (down & A_BUTTON)
    {
        sCardBack = !sCardBack;
        PlaySE(SE_SELECT);
    }
}

static void MapKeys(u8 mode, u16 down)
{
    if (sMapMoving)
    {
        /* A picked the map: now the directions walk its cursor. */
        if (down & (A_BUTTON | B_BUTTON))
        {
            sMapMoving = FALSE;
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
        }
        else if (down & DPAD_UP)
            MapMovePick(0, -1);
        else if (down & DPAD_DOWN)
            MapMovePick(0, 1);
        else if (down & DPAD_LEFT)
            MapMovePick(-1, 0);
        else if (down & DPAD_RIGHT)
            MapMovePick(1, 0);
        return;
    }
    if (down & B_BUTTON)
    {
        sInside = INSIDE_NONE;
        sFocus = SCR_MAP;
        PlaySE(SE_SELECT);
        return;
    }
    /* The map itself is the first of the two: UP from it reaches the
     * header. */
    if (sMapFocus == 0 && (down & DPAD_UP))
    {
        u8 header = HeaderFocus();

        if (header != FOCUS_NONE)
        {
            sInside = INSIDE_NONE;
            sFocus = header;
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
            return;
        }
    }
    /* The zoom lens is the last of the two: DOWN from it returns to the
     * dock's MAP; UP still switches back to the map itself. */
    if (sMapFocus == 1 && (down & DPAD_DOWN))
    {
        sInside = INSIDE_NONE;
        sFocus = SCR_MAP;
        sForceRedraw = TRUE;
        PlaySE(SE_SELECT);
        return;
    }
    /* Choosing: the directions switch the red frame between the map and the
     * zoom lens; A uses the chosen one. */
    if (down & (DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT))
    {
        sMapFocus ^= 1;
        sForceRedraw = TRUE;
        PlaySE(SE_SELECT);
    }
    else if (down & A_BUTTON)
    {
        if (sMapFocus == 0)
            sMapMoving = TRUE;
        else
            MapTap(HIT_MAP_ZOOM);
        sForceRedraw = TRUE;
        PlaySE(SE_SELECT);
    }
}

/* The bottom panel's switch: X, and START too where both screens share one
 * display (the Switch).  SELECT stays the game's SELECT: the registered
 * item, and the quick ball in a battle's action menu. */
static bool8 PanelKey(const CtrInput *in)
{
    if (in->physicalDown & CTR_KEY_X)
        return TRUE;
    return CtrVideo_SingleScreen() && (in->physicalDown & CTR_KEY_START) != 0;
}

/* X/START closes the whole panel.  A game screen open in it - the bag, the
 * party, the Dex, the PokeNav, the classic card - has to close too: only
 * dropping the dock focus kept its window up, and the next X put the focus
 * back on the category. */
static bool8 CloseGameScreen(u8 mode)
{
    if (mode == MODE_FIELD || sShown.screen >= SCR_COUNT || !IsGameScreenItem(sShown.screen))
        return FALSE;
    Activate(HIT_COLUMN + sShown.screen, mode);
    return TRUE;
}

static void ProcessKeys(u8 mode)
{
    const CtrInput *in = CtrInput_Get();
    u16 down = in->down;

#ifdef PLATFORM_SWITCH
    if (sRestartOwns)
        return;
#endif
    /* The B that put the dock in focus is not a dock command too. */
    if (sNativeBFocus)
    {
        sNativeBFocus = FALSE;
        down &= ~B_BUTTON;
    }
    if (sNativeDownFocus)
    {
        sNativeDownFocus = FALSE;
        down &= ~DPAD_DOWN;
    }
    if (sNativeUpFocus)
    {
        sNativeUpFocus = FALSE;
        down &= ~DPAD_UP;
    }
    /* Without a second screen START is X: it opens the bottom screen's
     * window with the buttons in it (CtrBottom_PanelShown), and closes it. */
    bool8 x = PanelKey(in);

    if (sSwallow && !(in->held & CTR_KEY_GAME) && !(in->physicalHeld & (CTR_KEY_X | CTR_KEY_Y)))
        sSwallow = FALSE;
    if (sSellAsk)
    {
        /* The press that asked is not an answer too. */
        if (sSellAskNew)
            sSellAskNew = FALSE;
        else if (!SellListShown())
            sSellAsk = FALSE;
        else if (down & (DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT))
        {
            sSellSel = !sSellSel;
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
        }
        else if (down & (A_BUTTON | B_BUTTON))
            SellAnswer((down & A_BUTTON) && sSellSel == 0);
        return;
    }
    /* The OPTIONS page opened from the main menu has no dock to take the focus
     * from: its rows have the buttons from the start. B closes a window over
     * it, else the page (main_menu.c, CB2_CtrOptionMenu, then fades out); it
     * is kept from OptionKeys, which would send the focus to a dock that is
     * not there. */
    if (sMenuOptions)
    {
        if ((down & B_BUTTON) && sOptPopup == OPT_POPUP_NONE)
            CtrBottom_MenuOptions(FALSE);
        else
            OptionKeys(down);
        return;
    }
    if (FieldMenuCancelKeys(mode, down))
        return;
    if (!ColumnShown(mode))
    {
        if (sFocus != FOCUS_NONE || sInside != INSIDE_NONE)
            LeaveFocus();
        return;
    }
    if (sMapFly)
    {
        if (sShown.mapFly && (down & A_BUTTON))
            FlyFromMap();
        else if (sShown.mapFly && (down & B_BUTTON))
            CancelFlyMap();
        else if (sShown.mapFly)
            FlyMapDpad(in->held & DPAD_ANY, down & DPAD_ANY);
        return;
    }
    /* A tap took the screen elsewhere. */
    if ((sInside == INSIDE_OPTIONS && sScreen != SCR_OPTION)
     || (sInside == INSIDE_SAVE && sScreen != SCR_SAVE)
     || (sInside == INSIDE_MAP && sScreen != SCR_MAP)
     || (sInside == INSIDE_CARD && sScreen != SCR_CARD)
     || (sInside == INSIDE_NUZLOCKE && sScreen != SCR_NUZLOCKE))
    {
        sInside = INSIDE_NONE;
        sFocus = sScreen;
    }
    /* The save screen opened by a tap on its dock button takes the buttons as
     * the one opened with A does: otherwise A would talk to whoever is in
     * front of the player and B go unheard. */
    if (sInside == INSIDE_NONE && sFocus == FOCUS_NONE && !sSwallow && !x && sScreen == SCR_SAVE
        && mode == MODE_FIELD && FieldIdle())
        sInside = INSIDE_SAVE;
    if (sLeaveKeep && (mode == MODE_FIELD || mode >= MODE_BATTLE_INFO))
    {
        /* Back from a game screen to a section of the panel: keep the
         * window up, with the focus on it (as the save screen's). */
        sLeaveKeep = FALSE;
        if (sInside == INSIDE_NONE && sFocus == FOCUS_NONE && sScreen < SCR_COUNT)
            sFocus = sScreen;
    }
    if (sInside != INSIDE_NONE)
    {
        if (x)
        {
            /* X is the panel's switch: with a subpanel open, close the
             * whole panel instead of dropping the focus back on its
             * category. */
            sInside = INSIDE_NONE;
            sFocus = FOCUS_NONE;
            sSwallow = TRUE;
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
            return;
        }
        else if (sInside == INSIDE_OPTIONS)
            OptionKeys(down);
        else if (sInside == INSIDE_SAVE)
            SaveKeys(mode, down);
        else if (sInside == INSIDE_MAP)
            MapKeys(mode, down);
        else if (sInside == INSIDE_CARD)
            CardKeys(mode, down);
        else
            NuzlockeKeys(down);
        return;
    }
    if (sFocus == FOCUS_NONE)
    {
        /* X opens the bottom screen even during a conversation; the screens
         * that need an idle field still wait for one when chosen. */
        if (!x || (mode == MODE_FIELD && gMain.callback2 != CB2_Overworld))
            return;
        if (CloseGameScreen(mode))
        {
            LeaveFocus();
            PlaySE(SE_SELECT);
            return;
        }
        if (mode == MODE_FIELD && sScreen == SCR_OPTION)
        {
            sInside = INSIDE_OPTIONS;
            sOptLevel = 0;
            sOptFocus = 0xFF;
            sOptBack = OPT_BACK_DOCK;
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
            return;
        }
        if (mode == MODE_FIELD && sScreen == SCR_SAVE)
        {
            sInside = INSIDE_SAVE;
            sSaveChoice = 0;
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
            return;
        }
        if (mode == MODE_FIELD && sScreen == SCR_MAP)
        {
            sInside = INSIDE_MAP;
            sMapFocus = 0;
            sMapMoving = FALSE;
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
            return;
        }
        if (mode == MODE_FIELD && sScreen == SCR_CARD)
        {
            sInside = INSIDE_CARD;
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
            return;
        }
        if (mode == MODE_FIELD && sScreen == SCR_NUZLOCKE)
        {
            sInside = INSIDE_NUZLOCKE;
            NuzlockeFocusLast();
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
            return;
        }
        sFocus = sShown.screen < SCR_COUNT && ColumnItemAvailable(sShown.screen) ? sShown.screen : SCR_MAP;
        PlaySE(SE_SELECT);
        return;
    }
    if (!ColumnItemAvailable(sFocus))
        sFocus = sFocus >= SCR_COUNT && HeaderFocus() != FOCUS_NONE ? HeaderFocus() : SCR_MAP;
    if (x || (down & B_BUTTON))
    {
        if (x)
            CloseGameScreen(mode);
        if (!x && NativeBackToDock())
        {
            /* The next B is the game's: close the screen, not the panel.
             * The one still held from this press is not it. */
            sFocus = FOCUS_NONE;
            sInside = INSIDE_NONE;
            sSwallow = TRUE;
            sNativeBPass = TRUE;
        }
        else
            LeaveFocus();
        PlaySE(SE_SELECT);
    }
    /* Options handles R above. Cancel and the soft reset chord take priority. */
    else if (mode == MODE_FIELD && (down & R_BUTTON)
             && (in->held & CTR_SOFT_RESET_KEYS) != CTR_SOFT_RESET_KEYS
             && RemotePcAvailable())
    {
        if (CtrStorage_OpenRemote())
            LeaveFocus();
    }
#ifdef PLATFORM_SWITCH
    /* The restart button, under the shoes: DOWN from them, or RIGHT from the
     * title before the player has them; UP or LEFT goes back. */
    else if (sFocus == COL_RESTART && (down & (DPAD_UP | DPAD_LEFT)))
    {
        MoveFocus(&sFocus, ColumnItemAvailable(COL_RUN) ? COL_RUN : HeaderFocus());
        sForceRedraw = TRUE;
    }
    else if (((sFocus == COL_RUN && (down & DPAD_DOWN))
              || (sFocus == COL_TITLE && (down & DPAD_RIGHT) && !ColumnItemAvailable(COL_RUN)))
             && ColumnItemAvailable(COL_RESTART))
    {
        MoveFocus(&sFocus, COL_RESTART);
        sForceRedraw = TRUE;
    }
#endif
    else if (down & DPAD_LEFT)
        MoveFocus(&sFocus, ColumnStep(sFocus, -1));
    else if (down & DPAD_RIGHT)
        MoveFocus(&sFocus, ColumnStep(sFocus, 1));
    else if ((down & DPAD_UP) && sFocus < SCR_COUNT)
    {
        /* The category is on show: UP enters it at its last item. */
        if (sFocus == SCR_OPTION && sShown.screen == SCR_OPTION)
        {
            sInside = INSIDE_OPTIONS;
            sFocus = FOCUS_NONE;
            sOptLevel = 0;
            sOptFocus = (u8)OptionLast();
            sOptBack = OPT_BACK_DOCK;
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
        }
        else if (sFocus == SCR_BAG && sShown.screen == SCR_BAG && BagListEnterable())
        {
            /* The bag takes the buttons again, on its last row. */
            CtrBag_SelectIndex(sShown.bv.total - 1);
            LeaveFocus();
            PlaySE(SE_SELECT);
        }
        else if (sFocus == SCR_POKEDEX && sShown.screen == SCR_POKEDEX)
        {
            /* The list goes to its last species; an entry or a menu keeps
             * where it is. */
            CtrPokedex_SelectLast();
            LeaveFocus();
            PlaySE(SE_SELECT);
        }
        else if (sFocus == SCR_POKEMON && sShown.screen == SCR_POKEMON)
        {
            /* The party menu goes to CANCEL, its last entry; a summary keeps
             * its page. Without its list drawn there is no party to enter:
             * the focus stays here for the next press. */
            if (PartyEnterLast())
            {
                LeaveFocus();
                PlaySE(SE_SELECT);
            }
        }
        else if (sFocus == SCR_POKENAV && sShown.screen == SCR_POKENAV)
        {
            PokenavSelectLast();
            LeaveFocus();
            PlaySE(SE_SELECT);
        }
        else if (sFocus == SCR_MAP && sShown.screen == SCR_MAP)
        {
            /* The zoom lens is the map's last control. */
            sInside = INSIDE_MAP;
            sFocus = FOCUS_NONE;
            sMapFocus = 1;
            sMapMoving = FALSE;
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
        }
        else if (sFocus == SCR_CARD && sShown.screen == SCR_CARD)
        {
            sInside = INSIDE_CARD;
            sFocus = FOCUS_NONE;
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
        }
        else if (sFocus == SCR_SAVE && sShown.screen == SCR_SAVE)
        {
            /* NO is the save question's last choice. */
            sInside = INSIDE_SAVE;
            sFocus = FOCUS_NONE;
            sSaveChoice = 1;
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
        }
        else if (sFocus == SCR_NUZLOCKE && sShown.screen == SCR_NUZLOCKE)
        {
            sInside = INSIDE_NUZLOCKE;
            sFocus = FOCUS_NONE;
            NuzlockeFocusLast();
            sForceRedraw = TRUE;
            PlaySE(SE_SELECT);
        }
        else if (HeaderFocus() != FOCUS_NONE)
            MoveFocus(&sFocus, HeaderFocus());
    }
    else if ((down & DPAD_UP) && sFocus >= SCR_COUNT && sScreen == SCR_OPTION)
    {
        /* From the header, UP reaches the OPTIONS groups. */
        sInside = INSIDE_OPTIONS;
        sFocus = FOCUS_NONE;
        sOptLevel = 1;
        sForceRedraw = TRUE;
        PlaySE(SE_SELECT);
    }
    else if ((down & DPAD_DOWN) && sFocus >= SCR_COUNT)
        MoveFocus(&sFocus, sShown.screen < SCR_COUNT && ColumnItemAvailable(sShown.screen) ? sShown.screen : SCR_MAP);
    else if (down & A_BUTTON)
        ChooseColumnItem(mode, sFocus);
}
