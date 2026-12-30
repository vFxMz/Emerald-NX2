/* The Pokemon boxes, drawn here from the storage system's view
 * (CtrStorage_GetView): the card of the mon on the left, the box on its own
 * wallpaper on the right. The game keeps the cursor and every change; a tap
 * goes to it as a tap on its own picture. */

#define BOX_GRID_X 112
#define BOX_GRID_Y 25
#define BOX_GRID_W 204
#define BOX_GRID_H 190
#define BOX_BAN_W 156
#define BOX_BAN_H 24
#define BOX_CARD_X 4
#define BOX_CARD_W 104

enum { BOX_AREA_GRID, BOX_AREA_PARTY, BOX_AREA_TITLE, BOX_AREA_BUTTONS };
enum {
    BOXHIT_SLOT = 0x99,   /* + 30; clear of the header's and the map's ids */
    BOXHIT_PARTY = BOXHIT_SLOT + 30, /* + 7, the last CANCEL */
    BOXHIT_TOPARTY = BOXHIT_PARTY + 8, BOXHIT_CLOSE, BOXHIT_LEFT, BOXHIT_RIGHT, BOXHIT_TITLE,
    BOXHIT_MENU,          /* + CTR_STORAGE_MENU */
    BOXHIT_ACK = BOXHIT_MENU + CTR_STORAGE_MENU, BOXHIT_PREV, BOXHIT_NEXT, BOXHIT_PICK,
};

/* The wallpaper's own 160x144, and the two pieces made of it: the banner of
 * the title and the grid's ground, stretched by repeating their middles. */
static struct
{
    bool8 loaded, ok;
    u8 wallpaper;
    u16 colors[2];
    u16 ban[BOX_BAN_H][BOX_BAN_W];
    u16 grid[BOX_GRID_H][BOX_GRID_W];
} sBoxWall;

#define BOX_CLEAR 0xF81F /* magenta: nothing drawn */

/* The source column of column x: both ends as they are, the middle repeated. */
static int BoxStretch(int x, int out, int in, int edge, int step)
{
    if (x < edge)
        return x;
    if (x >= out - edge)
        return in - (out - x);
    return edge + (x - edge) % step;
}

static void BoxWallpaper(const struct CtrStorageView *v)
{
    static u16 art[144][160];
    u32 tilesSize = 0, mapSize = 0;
    u8 *tiles;
    u16 *map;
    const u16 *pal;
    int top = 0, bottom = 0;

    if (sBoxWall.loaded && sBoxWall.wallpaper == v->wallpaper && sBoxWall.colors[0] == v->wallColors[0]
     && sBoxWall.colors[1] == v->wallColors[1])
        return;
    sBoxWall.loaded = TRUE;
    sBoxWall.wallpaper = v->wallpaper;
    sBoxWall.colors[0] = v->wallColors[0];
    sBoxWall.colors[1] = v->wallColors[1];
    sBoxWall.ok = FALSE;
    tiles = Unlz(v->wallTiles, &tilesSize);
    map = Unlz(v->wallMap, &mapSize);
    pal = v->wallPal ? Port_ResolveAssetPointer(v->wallPal) : NULL;
    if (!tiles || !map || !pal || mapSize < 20 * 18 * 2)
    {
        free(tiles);
        free(map);
        return;
    }
    for (int i = 0; i < 20 * 18; ++i)
    {
        const u16 e = map[i];
        const int second = (e >> 12) == 2; /* the ground's palette */
        const u32 at = (e & 0x3FF) * 32;

        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
            {
                const int sx = e & 0x400 ? 7 - x : x, sy = e & 0x800 ? 7 - y : y;
                u16 c = BOX_CLEAR, raw;
                u8 b, n;

                if (at + 32 <= tilesSize)
                {
                    b = tiles[at + sy * 4 + sx / 2];
                    n = sx & 1 ? b >> 4 : b & 15;
                    if (n)
                    {
                        raw = v->walda && n == 1 ? v->wallColors[second] : pal[second * 16 + n];
                        c = PackRgb((raw & 31) * 255 / 31, ((raw >> 5) & 31) * 255 / 31, ((raw >> 10) & 31) * 255 / 31);
                    }
                }
                art[(i / 20) * 8 + y][(i % 20) * 8 + x] = c;
            }
    }
    free(tiles);
    free(map);

    /* The banner is the picture's first three rows of tiles, the ground the
     * rest: each cut to what is drawn in it. */
    {
        int x0 = 160, x1 = 0, y0 = 24, y1 = 0;

        for (int y = 0; y < 24; ++y)
            for (int x = 0; x < 160; ++x)
                if (art[y][x] != BOX_CLEAR)
                {
                    if (x < x0) x0 = x;
                    if (x >= x1) x1 = x + 1;
                    if (y < y0) y0 = y;
                    if (y >= y1) y1 = y + 1;
                }
        for (int y = 0; y < BOX_BAN_H; ++y)
            for (int x = 0; x < BOX_BAN_W; ++x)
            {
                const int w = x1 - x0, half = w / 2;
                int sx;

                if (w <= 0 || y >= y1 - y0)
                {
                    sBoxWall.ban[y][x] = BOX_CLEAR;
                    continue;
                }
                if (x < half)
                    sx = x;
                else if (x >= BOX_BAN_W - (w - half))
                    sx = w - (BOX_BAN_W - x);
                else
                    sx = half - 8 + (x - half) % 16;
                sBoxWall.ban[y][x] = art[y0 + y][x0 + sx];
            }
        x0 = 160, x1 = 0;
        for (int y = 24; y < 144; ++y)
            for (int x = 0; x < 160; ++x)
                if (art[y][x] != BOX_CLEAR)
                {
                    if (x < x0) x0 = x;
                    if (x >= x1) x1 = x + 1;
                    if (!top) top = y;
                    bottom = y + 1;
                }
        if (x1 - x0 < 48 || bottom - top < 32)
            return;
        for (int y = 0; y < BOX_GRID_H; ++y)
            for (int x = 0; x < BOX_GRID_W; ++x)
                sBoxWall.grid[y][x] = art[top + BoxStretch(y, BOX_GRID_H, bottom - top, 6, 16)]
                                         [x0 + BoxStretch(x, BOX_GRID_W, x1 - x0, 6, 32)];
    }
    sBoxWall.ok = TRUE;
}

static void BoxBlit(const u16 *px, int w, int h, int x, int y)
{
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w;)
        {
            const u16 c = px[j * w + i];
            int n = 1;

            while (i + n < w && px[j * w + i + n] == c)
                ++n;
            if (c != BOX_CLEAR)
                FillRect(x + i, y + j, n, 1, c);
            i += n;
        }
}

static void BoxBackdrop(void)
{
    for (int y = sOY ? -sOY : 0; y < H - sOY; ++y)
    {
        int t = y < 0 ? 0 : y, k = (y & 3) < 2 ? 4 : 0;
        Rgb c = {176 - t / 8 - k, 224 - t / 8 - k, 196 - t / 8 - k};

        FillRgb(0, y, W, 1, c);
    }
}

static void BoxIcon(u16 species, int x, int y)
{
    const u8 *tiles;
    u8 pal;

    if (species == SPECIES_NONE)
        return;
    tiles = MonIcon(species, FALSE);
    pal = gMonIconPaletteIndices[species];
    if (tiles && pal < ARRAY_COUNT(sRes.monIconPal))
        DrawSprite(tiles, 4, 4, x, y, sRes.monIconPal[pal].c);
}

/* A held item's mark, at a slot's corner. */
static void BoxItemMark(int x, int y)
{
    static const Rgb edge = {40, 40, 48}, face = {248, 200, 48};

    FillRgb(x, y, 8, 8, edge);
    FillRgb(x + 2, y + 2, 4, 4, face);
}

static void BoxTriangle(int x, int y, int dir)
{
    static const Rgb white = {255, 255, 255}, dark = {40, 48, 56};

    for (int i = 0; i < 6; ++i)
        FillRgb((dir < 0 ? x + i : x + 5 - i) + 1, y + 5 - i + 1, 1, 2 * i + 1, dark);
    for (int i = 0; i < 6; ++i)
        FillRgb(dir < 0 ? x + i : x + 5 - i, y + 5 - i, 1, 2 * i + 1, white);
}

static void BoxButton(const ViewState *s, int x, int y, int w, int h, const u8 *label, Rgb colour,
                      bool8 focus, u8 hit)
{
    int oy = Plate(x, y, w, h, colour,
                   s->pressed == hit ? PLATE_STATE_PRESSED : focus ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);

    TextIn(label, x, oy, w, h, &sNormal, 'c', STYLE_WHITE, 2);
    AddHit(x, y, w, h, hit);
}

/* A button's name in a black round (A, B) or a pill (L, R). */
static void BoxKey(int x, int y, char letter)
{
    static const Rgb edge = {0, 0, 0}, face = {57, 57, 57};
    char name[2] = {letter, 0};

    FillRgb(x + 2, y, 8, 10, edge);
    FillRgb(x, y + 2, 12, 6, edge);
    FillRgb(x + 2, y + 1, 8, 8, face);
    FillRgb(x + 1, y + 2, 10, 6, face);
    TextIn(Ascii(name), x, y - 3, 12, 16, &sSmall, 'c', STYLE_WHITE, 0);
}

static void DrawBoxCard(const ViewState *s)
{
    const struct CtrStorageView *v = &s->box;
    static const Rgb sky = {168, 214, 240};
    static const u8 order[6] = {0, 1, 2, 4, 5, 3}; /* HP ATK DEF | SPATK SPDEF SPEED */
    u8 text[24];
    int i;

    FlatPlate(BOX_CARD_X, 25, BOX_CARD_W, 211);
    Plate(10, 30, 92, 70, sky, PLATE_STATE_NORMAL);
    if (v->species == SPECIES_NONE)
    {
        if (v->heldItem != ITEM_NONE)
            TextIn(GetItemName(v->heldItem), 8, 110, 96, 16, &sNormal, 'c', STYLE_INK, 2);
        return;
    }
    i = FrontPic(v->egg ? SPECIES_EGG : v->species, v->egg ? FALSE : v->shiny);
    if (i >= 0)
        DrawSprite(sFronts[i].tiles, 8, 8, 24, 33, sFronts[i].pal.c);
    TextIn(v->nick, 10, 102, 66, 16, &sNormal, 'l', STYLE_INK, 0);
    if (v->egg)
        return;
    if (v->gender != MON_GENDERLESS)
    {
        static const Rgb male = {72, 144, 232}, female = {232, 96, 136};

        text[0] = v->gender == MON_FEMALE ? CHAR_FEMALE : CHAR_MALE;
        text[1] = EOS;
        DrawSmoothStr(&sNormal, text, 68, 102, 4, v->gender == MON_FEMALE ? female : male,
                      (Rgb){216, 208, 196}, NULL);
    }
    StringCopy(text, Ascii(CTR_TEXT("Lv.", "Nv.", "N.", "Lv.", "Nv.", "Lv.", "Lv.")));
    ConvertIntToDecimalStringN(text + StringLength(text), v->level, STR_CONV_MODE_LEFT_ALIGN, 3);
    TextIn(text, 76, 103, 26, 14, &sSmall, 'r', STYLE_INK, 0);
    DrawTypeIcon(v->types[0], 10, 120);
    if (v->types[1] != v->types[0])
        DrawTypeIcon(v->types[1], 46, 120);

    TextIn(Ascii(CTR_TEXT("NATURE", "NATURAL.", "NATURE", "NATURA", "NATUREZA", "WESEN", "せいかく")),
           10, 136, 36, 13, &sSmall, 'l', STYLE_GRAY, 0);
    TextIn(gNatureNamePointers[v->nature], 46, 136, 56, 13, &sSmall, 'r', STYLE_INK, 0);
    TextIn(Ascii(CTR_TEXT("ABILITY", "HABIL.", "TALENT", "ABILITÀ", "HABIL.", "FÄHIGK.", "とくせい")),
           10, 149, 36, 13, &sSmall, 'l', STYLE_GRAY, 0);
    TextIn(gAbilityNames[v->ability], 44, 149, 58, 13, &sSmall, 'r', STYLE_INK, 0);
    TextIn(Ascii(CTR_TEXT("ITEM", "OBJETO", "OBJET", "STRUM.", "ITEM", "ITEM", "もちもの")),
           10, 162, 36, 13, &sSmall, 'l', STYLE_GRAY, 0);
    TextIn(v->item != ITEM_NONE ? GetItemName(v->item) : Ascii("-----"), 40, 162, 62, 13, &sSmall, 'r', STYLE_INK, 0);
    for (i = 0; i < 6; ++i)
    {
        const u8 *label =
            i == 0 ? Ascii(CTR_TEXT("HP", "PS", "PV", "PS", "PS", "KP", "HP"))
            : i == 1 ? Ascii(CTR_TEXT("ATK", "ATQ", "ATQ", "ATT", "ATQ", "ANG", "こう"))
            : i == 2 ? Ascii(CTR_TEXT("DEF", "DEF", "DÉF", "DIF", "DEF", "VER", "ぼう"))
            : i == 3 ? Ascii(CTR_TEXT("SP.A", "AT.E", "A.SPÉ", "AT.S", "AT.E", "SP.A", "とこ"))
            : i == 4 ? Ascii(CTR_TEXT("SP.D", "DF.E", "D.SPÉ", "DI.S", "DF.E", "SP.V", "とぼ"))
            : Ascii(CTR_TEXT("SPE", "VEL", "VIT", "VEL", "VEL", "INIT", "すば"));
        int x = 10 + i / 3 * 49, y = 179 + i % 3 * 17, oy = Plate(x, y, 43, 14, sLight, PLATE_STATE_NORMAL);

        TextIn(label, x + 3, oy, 22, 14, &sSmall, 'l', STYLE_GRAY, 0);
        ConvertIntToDecimalStringN(text, v->stats[order[i]], STR_CONV_MODE_LEFT_ALIGN, 3);
        TextIn(text, x + 20, oy, 20, 14, &sSmall, 'r', STYLE_INK, 0);
    }
}

static void DrawBoxGrid(const ViewState *s)
{
    const struct CtrStorageView *v = &s->box;
    static const Rgb chosen = {255, 226, 150}, plain = {150, 206, 120};

    BoxWallpaper(v);
    if (sBoxWall.ok)
        BoxBlit(&sBoxWall.grid[0][0], BOX_GRID_W, BOX_GRID_H, BOX_GRID_X, BOX_GRID_Y);
    else
        Plate(BOX_GRID_X, BOX_GRID_Y, BOX_GRID_W, BOX_GRID_H, plain, PLATE_STATE_NORMAL);
    for (int i = 0; i < 30; ++i)
    {
        int x = BOX_GRID_X + 3 + i % 6 * 33, y = BOX_GRID_Y + 3 + i / 6 * 37;
        bool8 cursor = v->area == BOX_AREA_GRID && v->pos == i && !v->inParty;

        if (cursor)
            Plate(x, y, 32, 35, chosen, PLATE_STATE_FOCUS);
        if (!(cursor && v->holding))
            BoxIcon(v->icon[i], x, y);
        if (cursor && v->holding)
            BoxIcon(v->heldIcon, x, y - 6);
        if (cursor && v->heldItem != ITEM_NONE)
            BoxItemMark(x + 23, y + 24);
        AddHit(x, y, 32, 35, BOXHIT_SLOT + i);
    }
}

/* The party, where the box is, laid out as the game's: the first on the left,
 * the other five down the right, CANCEL under them. */
static void DrawBoxParty(const ViewState *s)
{
    const struct CtrStorageView *v = &s->box;
    static const Rgb slot = {228, 236, 232}, chosen = {255, 226, 150};

    FlatPlate(BOX_GRID_X, BOX_GRID_Y, BOX_GRID_W, BOX_GRID_H);
    for (int i = 0; i < PARTY_SIZE; ++i)
    {
        int x = i ? BOX_GRID_X + 108 : BOX_GRID_X + 12, y = i ? BOX_GRID_Y + 6 + (i - 1) * 32 : BOX_GRID_Y + 54;
        int w = i ? 84 : 84, h = i ? 30 : 56;
        bool8 cursor = v->area == BOX_AREA_PARTY && v->pos == i;
        int oy = Plate(x, y, w, h, cursor ? chosen : slot, cursor ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);
        int ix = x + (w - 32) / 2, iy = oy + (h - 32) / 2 - 2;

        if (!(cursor && v->holding))
            BoxIcon(v->partyIcon[i], ix, iy);
        if (cursor && v->holding)
            BoxIcon(v->heldIcon, ix, iy - 4);
        if (cursor && v->heldItem != ITEM_NONE)
            BoxItemMark(ix + 24, iy + 22);
        AddHit(x, y, w, h, BOXHIT_PARTY + i);
    }
    BoxButton(s, BOX_GRID_X + 108, BOX_GRID_Y + 168, 84, 18,
              Ascii(CTR_TEXT("CANCEL", "SALIR", "RETOUR", "ANNULLA", "VOLTAR", "ZURÜCK", "やめる")),
              sCancelGrey, v->area == BOX_AREA_PARTY && v->pos == PARTY_SIZE, BOXHIT_PARTY + PARTY_SIZE);
}

/* The game's menu (or YES/NO) over the box. */
static void DrawBoxMenu(const ViewState *s)
{
    const struct CtrStorageView *v = &s->box;
    static const Rgb orange = {216, 112, 40};
    int rowH = v->menuCount > 6 ? 18 : 21;
    int h = v->menuCount * rowH + 8, x = 214, w = 100, y = BOX_GRID_Y + BOX_GRID_H - h - 4;

    FlatPlate(x, y, w, h);
    for (int i = 0; i < v->menuCount; ++i)
    {
        int ry = y + 4 + i * rowH;
        bool8 cursor = i == v->menuCursor;
        int oy = Plate(x + 6, ry, w - 12, rowH - 3, cursor ? orange : sLight,
                       s->pressed == BOXHIT_MENU + i ? PLATE_STATE_PRESSED
                       : cursor ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);

        TextIn(v->menu[i], x + 6, oy, w - 12, rowH - 3, &sNormal, 'c', cursor ? STYLE_WHITE : STYLE_INK, 2);
        AddHit(x + 6, ry, w - 12, rowH - 3, BOXHIT_MENU + i);
    }
}

/* YES/NO, the whole screen as the field's, with the question over it. */
static void DrawBoxQuestion(const ViewState *s)
{
    const struct CtrStorageView *v = &s->box;
    const u8 *question = v->leaving
        ? Ascii(CTR_TEXT("Do you want to leave the BOX?", "¿Quieres salir de la CAJA?", "Voulez-vous quitter la BOÎTE ?",
                         "Vuoi uscire dal BOX?", "Deseja sair da CAIXA?", "Möchtest du die BOX verlassen?", "ボックスを とじますか?"))
        : v->message;

    BoxBackdrop();
    FlatPlate(AREA_X, 44, AREA_W, 36);
    TextIn(question, AREA_X, 44, AREA_W, 36, &sNormal, 'c', STYLE_INK, 6);
    for (int i = 0; i < 2; ++i)
    {
        int y = 92 + i * 46;
        int oy = Plate(AREA_X, y, AREA_W, 40, i ? sCancelGrey : sSlate,
                       s->pressed == BOXHIT_MENU + i ? PLATE_STATE_PRESSED
                       : i == v->menuCursor ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);

        TextIn(v->menu[i], AREA_X, oy, AREA_W, 40, &sNormal, 'c', STYLE_WHITE, 4);
        AddHit(AREA_X, y, AREA_W, 40, BOXHIT_MENU + i);
    }
}

static void DrawStorage(const ViewState *s)
{
    const struct CtrStorageView *v = &s->box;
    static const Rgb emerald = {56, 144, 104};
    u8 text[24];

    if (v->yesNo)
    {
        DrawBoxQuestion(s);
        return;
    }
    BoxBackdrop();
    /* Coming in or going out: the backdrop alone. */
    if (v->loading)
        return;
    BoxButton(s, 4, 3, 76, 18, Ascii(CTR_TEXT("PARTY", "EQUIPO", "ÉQUIPE", "SQUADRA", "EQUIPE", "TEAM", "てもち")),
              emerald, v->area == BOX_AREA_BUTTONS && v->pos == 0, BOXHIT_TOPARTY);
    BoxButton(s, 274, 3, 42, 18, Ascii(CTR_TEXT("EXIT", "SALIR", "SORTIR", "ESCI", "SAIR", "ENDE", "とじる")),
              sCancelGrey, v->area == BOX_AREA_BUTTONS && v->pos == 1, BOXHIT_CLOSE);

    /* The title on the wallpaper's banner, its arrows at the ends. */
    BoxWallpaper(v);
    if (v->area == BOX_AREA_TITLE && !v->inParty)
        Plate(BOX_GRID_X - 2, 0, BOX_BAN_W + 4, BOX_BAN_H, sCreamPlate, PLATE_STATE_FOCUS);
    if (sBoxWall.ok)
        BoxBlit(&sBoxWall.ban[0][0], BOX_BAN_W, BOX_BAN_H, BOX_GRID_X, 1);
    else
        Plate(BOX_GRID_X, 3, BOX_BAN_W, 18, sLight, PLATE_STATE_NORMAL);
    BoxTriangle(BOX_GRID_X + 6, 6, -1);
    BoxTriangle(BOX_GRID_X + BOX_BAN_W - 12, 6, 1);
    TextIn(v->boxName, BOX_GRID_X + 30, 3, BOX_BAN_W - 60, 18, &sNormal, 'c', STYLE_WHITE, 2);
    AddHit(BOX_GRID_X, 1, 24, BOX_BAN_H, BOXHIT_LEFT);
    AddHit(BOX_GRID_X + BOX_BAN_W - 24, 1, 24, BOX_BAN_H, BOXHIT_RIGHT);
    AddHit(BOX_GRID_X + 24, 1, BOX_BAN_W - 48, BOX_BAN_H, BOXHIT_TITLE);
    if (v->holding && v->area == BOX_AREA_TITLE)
        BoxIcon(v->heldIcon, BOX_GRID_X + 24, -2);

    DrawBoxCard(s);
    if (v->inParty)
        DrawBoxParty(s);
    else
        DrawBoxGrid(s);

    /* The foot: the game's message, the box popup, or the buttons' names. */
    FlatPlate(BOX_GRID_X, 219, BOX_GRID_W, 17);
    if (v->choosing)
    {
        static const Rgb orange = {216, 112, 40};
        int oy;

        FlatPlate(150, 80, 128, 62);
        oy = Plate(166, 90, 96, 30, orange, PLATE_STATE_FOCUS);
        TextIn(v->chooseName, 166, oy + 2, 96, 14, &sNormal, 'c', STYLE_WHITE, 2);
        ConvertIntToDecimalStringN(text, v->chooseCount, STR_CONV_MODE_LEFT_ALIGN, 2);
        StringAppend(text, Ascii("/30"));
        TextIn(text, 166, oy + 15, 96, 14, &sSmall, 'c', STYLE_WHITE, 2);
        BoxTriangle(155, 99, -1);
        BoxTriangle(267, 99, 1);
        AddHit(150, 80, 16, 62, BOXHIT_PREV);
        AddHit(262, 80, 16, 62, BOXHIT_NEXT);
        AddHit(166, 90, 96, 30, BOXHIT_PICK);
    }
    if (v->message[0] != EOS)
    {
        TextIn(v->message, BOX_GRID_X, 219, BOX_GRID_W, 17, &sNormal, 'c', STYLE_INK, 4);
        if (!v->menuCount)
            AddHit(BOX_GRID_X, 219, BOX_GRID_W, 17, BOXHIT_ACK);
    }
    else
    {
        BoxKey(118, 222, 'A');
        TextIn(Ascii(CTR_TEXT("CHOOSE", "ELEGIR", "CHOISIR", "SCEGLI", "ESCOLHER", "WÄHLEN", "えらぶ")),
               132, 219, 48, 17, &sSmall, 'l', STYLE_INK, 0);
        BoxKey(184, 222, 'B');
        TextIn(Ascii(CTR_TEXT("BACK", "ATRÁS", "RETOUR", "INDIETRO", "VOLTAR", "ZURÜCK", "もどる")),
               198, 219, 52, 17, &sSmall, 'l', STYLE_INK, 0);
        if (gSaveBlock2Ptr->optionsButtonMode == OPTIONS_BUTTON_MODE_LR)
        {
            BoxKey(256, 222, 'L');
            BoxKey(270, 222, 'R');
            TextIn(Ascii("BOX"), 286, 219, 26, 17, &sSmall, 'l', STYLE_INK, 0);
        }
    }
    if (v->menuCount)
        DrawBoxMenu(s);
}

/* A tap on the game's own picture, at (x, y) of its 240x160. */
static void BoxGameTap(int x, int y)
{
    CtrStorage_Tap(x, y);
}

static void StorageTap(const ViewState *s, u8 id)
{
    const struct CtrStorageView *v = &s->box;

    /* A menu or a message up: only they answer. */
    if (v->menuCount)
    {
        if (id >= BOXHIT_MENU && id < BOXHIT_MENU + v->menuCount)
        {
            int target = id - BOXHIT_MENU;

            /* The cursor's own entry is chosen; another is walked to. */
            if (target == v->menuCursor)
                PressOnce(A_BUTTON);
            else
                PressOnce(target < v->menuCursor ? DPAD_UP : DPAD_DOWN);
        }
        return;
    }
    if (v->choosing)
    {
        if (id == BOXHIT_PREV)
            PressOnce(DPAD_LEFT);
        else if (id == BOXHIT_NEXT)
            PressOnce(DPAD_RIGHT);
        else if (id == BOXHIT_PICK)
            PressOnce(A_BUTTON);
        return;
    }
    if (v->message[0] != EOS)
    {
        PressOnce(A_BUTTON);
        return;
    }
    if (id >= BOXHIT_SLOT && id < BOXHIT_SLOT + 30)
        BoxGameTap(88 + 24 * ((id - BOXHIT_SLOT) % 6) + 12, 40 + 24 * ((id - BOXHIT_SLOT) / 6) + 8);
    else if (id == BOXHIT_PARTY)
        BoxGameTap(108, 64);
    else if (id > BOXHIT_PARTY && id < BOXHIT_PARTY + PARTY_SIZE)
        BoxGameTap(152, 16 + 24 * (id - BOXHIT_PARTY - 1));
    else if (id == BOXHIT_PARTY + PARTY_SIZE)
        BoxGameTap(152, 140);
    else if (id == BOXHIT_TOPARTY)
        BoxGameTap(116, 8);
    else if (id == BOXHIT_CLOSE)
        BoxGameTap(200, 8);
    else if (id == BOXHIT_LEFT)
        BoxGameTap(90, 28);
    else if (id == BOXHIT_RIGHT)
        BoxGameTap(230, 28);
    else if (id == BOXHIT_TITLE)
        BoxGameTap(150, 28);
}
