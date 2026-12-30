/* The box screen's view (struct CtrStorageView), read from the game's own
 * state: part of pokemon_storage_system.c, nothing here changes anything. */

static void CtrStorage_Card(struct CtrStorageView *v, struct Pokemon *mon)
{
    static const u8 stat[6] = {MON_DATA_MAX_HP, MON_DATA_ATK, MON_DATA_DEF,
                               MON_DATA_SPEED, MON_DATA_SPATK, MON_DATA_SPDEF};

    v->species = GetMonData(mon, MON_DATA_SPECIES);
    if (v->species == SPECIES_NONE || v->species >= NUM_SPECIES)
    {
        v->species = SPECIES_NONE;
        return;
    }
    v->personality = GetMonData(mon, MON_DATA_PERSONALITY);
    v->egg = GetMonData(mon, MON_DATA_IS_EGG);
    v->shiny = IsMonShiny(mon);
    v->level = GetMonData(mon, MON_DATA_LEVEL);
    v->gender = GetMonGender(mon);
    v->item = GetMonData(mon, MON_DATA_HELD_ITEM);
    v->nature = GetNature(mon);
    v->ability = GetMonAbility(mon);
    v->types[0] = gSpeciesInfo[v->species].types[0];
    v->types[1] = gSpeciesInfo[v->species].types[1];
    GetMonData(mon, MON_DATA_NICKNAME, v->nick);
    StringGet_Nickname(v->nick);
    for (int i = 0; i < 6; ++i)
        v->stats[i] = GetMonData(mon, stat[i]);
}

static u16 CtrStorage_Icon(struct BoxPokemon *mon)
{
    u16 species = GetBoxMonData(mon, MON_DATA_SPECIES_OR_EGG);

    if (species == SPECIES_NONE)
        return SPECIES_NONE;
    return GetIconSpecies(species, GetBoxMonData(mon, MON_DATA_PERSONALITY));
}

bool8 CtrStorage_GetView(struct CtrStorageView *v)
{
    static struct Pokemon mon;
    TaskFunc func;
    const struct Wallpaper *wallpaper;
    const u8 *name;
    int i;

    memset(v, 0, sizeof(*v));
    if (!CtrStorage_IsOpen())
        return FALSE;
    func = gTasks[sStorage->taskId].func;
    /* Its other windows are left to the game's picture: coming in and going
     * out, the markings, an item's description, several mons picked up. */
    if (func == Task_InitPokeStorage || func == Task_ChangeScreen || func == Task_ShowPokeStorage
     || func == Task_ReshowPokeStorage)
    {
        v->loading = TRUE;
        return TRUE;
    }
    if (func == Task_ShowMarkMenu || func == Task_ShowItemInfo
     || sStorage->inBoxMovingMode != MOVE_MODE_NORMAL)
        return FALSE;

    v->box = StorageGetCurrentBox();
    v->option = sStorage->boxOption;
    v->area = sCursorArea;
    v->pos = sCursorPosition;
    v->inParty = sInPartyMenu;
    v->holding = sIsMonBeingMoved;
    name = GetBoxNamePtr(v->box);
    for (i = 0; i < 9 && name[i] != EOS; ++i)
        v->boxName[i] = name[i];
    v->boxName[i] = EOS;

    v->wallpaper = GetBoxWallpaper(v->box);
    v->walda = v->wallpaper == WALLPAPER_FRIENDS;
    if (v->walda)
    {
        wallpaper = &sWaldaWallpapers[GetWaldaWallpaperPatternId()];
        v->wallColors[0] = GetWaldaWallpaperColorsPtr()[0];
        v->wallColors[1] = GetWaldaWallpaperColorsPtr()[1];
    }
    else
    {
        wallpaper = &sWallpapers[v->wallpaper];
    }
    v->wallTiles = wallpaper->tiles;
    v->wallMap = wallpaper->tilemap;
    v->wallPal = wallpaper->palettes;

    for (i = 0; i < IN_BOX_COUNT; ++i)
        v->icon[i] = CtrStorage_Icon(&gPokemonStoragePtr->boxes[v->box][i]);
    for (i = 0; i < PARTY_SIZE; ++i)
        v->partyIcon[i] = CtrStorage_Icon(&gPlayerParty[i].box);
    if (v->holding)
    {
        v->heldIcon = CtrStorage_Icon(&sStorage->movingMon.box);
        CtrStorage_Card(v, &sStorage->movingMon);
    }
    else if (v->area == CURSOR_AREA_IN_PARTY)
    {
        if (v->pos < PARTY_SIZE && v->partyIcon[v->pos])
            CtrStorage_Card(v, &gPlayerParty[v->pos]);
    }
    else if (v->area == CURSOR_AREA_IN_BOX && v->pos < IN_BOX_COUNT && v->icon[v->pos])
    {
        BoxMonToMon(&gPokemonStoragePtr->boxes[v->box][v->pos], &mon);
        CtrStorage_Card(v, &mon);
    }
    if (IsMovingItem())
        v->heldItem = sStorage->movingItemId;

    if (sCtrMenuOpen || sCtrYesNoOpen)
        v->menuCursor = Menu_GetCursorPos();
    if (sCtrYesNoOpen)
    {
        v->menuCount = 2;
        v->yesNo = TRUE;
        v->leaving = func == Task_OnCloseBoxPressed;
        StringCopy(v->menu[0], gText_Yes);
        StringCopy(v->menu[1], gText_No);
    }
    else if (sCtrMenuOpen)
    {
        v->menuCount = min(sStorage->menuItemsCount, CTR_STORAGE_MENU);
        for (i = 0; i < v->menuCount; ++i)
        {
            const u8 *text = sStorage->menuItems[i].text;
            int n = 0;

            while (n < 19 && text[n] != EOS)
            {
                v->menu[i][n] = text[n];
                ++n;
            }
            v->menu[i][n] = EOS;
        }
    }
    if (sCtrMsgOpen)
    {
        for (i = 0; i < (int)sizeof(sStorage->messageText) - 1 && sStorage->messageText[i] != EOS; ++i)
            v->message[i] = sStorage->messageText[i];
        v->message[i] = EOS;
    }
    else
    {
        v->message[0] = EOS;
    }
    v->choosing = sCtrChoosing && sChooseBoxMenu != NULL;
    if (v->choosing)
    {
        u8 box = sChooseBoxMenu->curBox;

        name = GetBoxNamePtr(box);
        for (i = 0; i < 9 && name[i] != EOS; ++i)
            v->chooseName[i] = name[i];
        v->chooseName[i] = EOS;
        for (i = 0; i < IN_BOX_COUNT; ++i)
            v->chooseCount += GetBoxMonData(&gPokemonStoragePtr->boxes[box][i], MON_DATA_SPECIES) != SPECIES_NONE;
    }
    return TRUE;
}
