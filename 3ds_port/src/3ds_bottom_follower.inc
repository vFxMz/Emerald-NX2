/*
 * FOLLOWER CARD (the Switch): the Pokemon walking behind the player, on a dark
 * pill at the bottom right of the field - name, gender, level and HP - laid
 * over the picture by the compositor (CtrVideo_SetFollowerCard). Drawn in the
 * clock's way (3ds_bottom_clock_draw.inc), only while the follower is out and
 * the field is free.
 */
#ifdef PLATFORM_SWITCH

bool8 FollowerMon_IsFollower(const struct ObjectEvent *objectEvent);

#define CARD_W CTR_FOLLOWER_CARD_W
#define CARD_H CTR_FOLLOWER_CARD_H
#define CARD_X1 1896 /* the card's right and bottom edges on a 1920x1080 screen */
#define CARD_Y1 1056
#define CARD_TEXT_W 96

/* 1 a glyph's ink. */
typedef struct
{
    u8 px[16][CARD_TEXT_W];
    int width;
} CardText;

/* The menu's font writes on a scratch canvas, read back as a mask. */
static void CardMask(const u8 *str, CardText *t)
{
    static u16 canvas[W * H] __attribute__((aligned(32)));
    u16 *const dst = sDst;
    const int ox = sOX, oy = sOY, cx0 = sClipX0, cy0 = sClipY0, cx1 = sClipX1, cy1 = sClipY1;
    const u16 key = PackRgb(255, 0, 255);

    sDst = canvas;
    sOX = sOY = 0;
    sClipX0 = sClipY0 = 0;
    sClipX1 = W;
    sClipY1 = H;
    FillRect(0, 0, CARD_TEXT_W + 2, 20, key);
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
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < CARD_TEXT_W; ++x)
        {
            const u16 c = canvas[(x + 1) * H + (H - 1 - (y + 1))];

            t->px[y][x] = c != key && ((c >> 5) & 63u) < 32u;
        }
}

/* x, y on the 1920x1080 screen, over what is there. */
static void CardPut(u32 *out, int x, int y, u32 c)
{
    u32 under, sa, da, a, r = 0;

    x -= 1920 - CARD_W;
    y -= 1080 - CARD_H;
    if (x < 0 || x >= CARD_W || y < 0 || y >= CARD_H)
        return;
    under = out[y * CARD_W + x];
    sa = c >> 24;
    da = (under >> 24) * (255 - sa) / 255;
    a = sa + da;
    if (!a)
        return;
    for (int i = 0; i < 24; i += 8)
        r |= ((((c >> i) & 255) * sa + ((under >> i) & 255) * da) / a) << i;
    out[y * CARD_W + x] = r | a << 24;
}

static void CardBlock(u32 *out, int x, int y, int k, u32 c)
{
    for (int j = 0; j < k; ++j)
        for (int i = 0; i < k; ++i)
            CardPut(out, x + i, y + j, c);
}

/* A box with round corners, x1 and y1 outside it. */
static void CardBox(u32 *out, int x0, int y0, int x1, int y1, int radius, u32 c)
{
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
        {
            const int dx = x < x0 + radius ? x0 + radius - x : x >= x1 - radius ? x - (x1 - 1 - radius) : 0;
            const int dy = y < y0 + radius ? y0 + radius - y : y >= y1 - radius ? y - (y1 - 1 - radius) : 0;

            if (dx * dx + dy * dy <= radius * radius + radius)
                CardPut(out, x, y, c);
        }
}

/* White with a dark outline, one glyph pixel round; an ink of its own past `from`. */
static void CardWrite(u32 *out, const CardText *t, int x, int y, int k, int from, u32 other)
{
    const u32 dark = CLK_RGBA(24, 32, 40, 255), white = CLK_RGBA(255, 255, 255, 255);

    for (int pass = 0; pass < 2; ++pass)
        for (int row = 0; row < 16; ++row)
            for (int col = 0; col < CARD_TEXT_W; ++col)
            {
                const int px = x + (col + 1) * k, py = y + (row + 1) * k;

                if (!t->px[row][col])
                    continue;
                if (pass)
                    CardBlock(out, px, py, k, col >= from ? other : white);
                else
                    CardBlock(out, px - k, py - k, 3 * k, dark);
            }
}

/* The life bar, w pixels across: green, yellow below half, red below a fifth. */
static void CardBar(u32 *out, int x, int y, int w, int hp, int maxHp)
{
    const int fill = maxHp ? (hp * (w - 6) + maxHp - 1) / maxHp : 0;

    CardBox(out, x, y, x + w, y + 15, 7, CLK_RGBA(24, 32, 40, 255));
    if (fill > 0)
        CardBox(out, x + 3, y + 3, x + 3 + (fill < 9 ? 9 : fill), y + 12, 4,
                hp * 2 > maxHp ? CLK_RGBA(88, 216, 112, 255)
                : hp * 5 > maxHp ? CLK_RGBA(248, 200, 48, 255) : CLK_RGBA(240, 88, 64, 255));
}

/* The pill, the Pokemon's front picture standing out of its right end. */
static void CardPill(u32 *out, const u8 *tiles, const u16 *pal, const u8 *name, int marked, u32 mark,
                     const u8 *level, int hp, int maxHp)
{
    static CardText text;
    const int x = CARD_X1 - 442, y = CARD_Y1 - 96;
    int k, x0 = 64, y0 = 64, x1 = 0, y1 = 0;

    memset(out, 0, CARD_W * CARD_H * sizeof(*out));
    CardBox(out, x, y + 6, CARD_X1, CARD_Y1, 45, CLK_RGBA(20, 24, 30, 170));
    CardMask(name, &text);
    k = text.width * 3 <= 240 ? 3 : 2;
    CardWrite(out, &text, x + 26, y + 13 + (3 - k) * 8, k, marked, mark);
    CardMask(level, &text);
    CardWrite(out, &text, x + 29, y + 57, 2, CARD_TEXT_W, 0);
    CardBar(out, x + 130, y + 68, 112, hp, maxHp);

    /* The picture without its empty rows and columns. */
    for (int j = 0; j < 64; ++j)
        for (int i = 0; i < 64; ++i)
            if ((tiles[((j / 8) * 8 + i / 8) * 32 + (j % 8) * 4 + (i % 8) / 2] >> (i & 1 ? 4 : 0)) & 15)
            {
                x0 = i < x0 ? i : x0;
                y0 = j < y0 ? j : y0;
                x1 = i >= x1 ? i + 1 : x1;
                y1 = j >= y1 ? j + 1 : y1;
            }
    if (x1 <= x0)
        return;
    /* The big ones a size down. */
    k = x1 - x0 > 50 || y1 - y0 > 50 ? 2 : 3;
    for (int j = y0; j < y1; ++j)
        for (int i = x0; i < x1; ++i)
        {
            const u8 b = tiles[((j / 8) * 8 + i / 8) * 32 + (j % 8) * 4 + (i % 8) / 2];
            const u8 v = i & 1 ? b >> 4 : b & 15;
            u16 c;

            if (!v)
                continue;
            c = pal[v];
            CardBlock(out, CARD_X1 - 99 - (x1 - x0) * k / 2 + (i - x0) * k, CARD_Y1 - 10 - (y1 - j) * k, k,
                      CLK_RGBA(((c >> 11) & 31) * 255 / 31, ((c >> 5) & 63) * 255 / 63, (c & 31) * 255 / 31, 255));
        }
}

/* The follower out of its Ball and in sight. */
static bool8 CardFollowerOut(void)
{
    for (int i = 0; i < OBJECT_EVENTS_COUNT; ++i)
        if (FollowerMon_IsFollower(&gObjectEvents[i]))
            return !gObjectEvents[i].invisible;
    return FALSE;
}

static void FollowerCardTick(void)
{
    static u32 picture[CARD_W * CARD_H];
    static u8 tiles[64 * 64 / 2];
    static Pal pal;
    static u32 shownSpecies, drawn;
    static bool8 shownShiny, valid;
    struct Pokemon *mon = &gPlayerParty[0];
    u8 name[POKEMON_NAME_LENGTH + 4], level[12], *end;
    u32 species, state = 2166136261u;
    int hp, maxHp, lvl, gender, marked = CARD_TEXT_W;
    u32 mark;
    bool8 shiny;

    /* The field alone, free: nothing over a battle, a menu, a script or a fade. */
    if (!sInGame || gMain.inBattle || gMain.callback2 != CB2_Overworld || gPaletteFade.active
     || !CtrVideo_SingleScreen() || !CtrExtras_Get("follower_card") || !CtrExtras_Get("follower")
     || ArePlayerFieldControlsLocked() || ScriptContext_IsEnabled() || !CardFollowerOut()
     || CtrBottom_PanelShown())
    {
        CtrVideo_SetFollowerCard(NULL);
        drawn = 0;
        return;
    }
    species = GetMonData(mon, MON_DATA_SPECIES);
    if (species == SPECIES_NONE || species >= NUM_SPECIES || GetMonData(mon, MON_DATA_IS_EGG))
    {
        CtrVideo_SetFollowerCard(NULL);
        drawn = 0;
        return;
    }
    shiny = IsMonShiny(mon);
    if (species != shownSpecies || shiny != shownShiny)
    {
        u32 size = 0;
        u8 *art = Unlz(gMonFrontPicTable[species].data, &size);
        u16 *colors = Unlz((shiny ? gMonShinyPaletteTable : gMonPaletteTable)[species].data, NULL);

        valid = art && colors && size >= sizeof(tiles);
        if (valid)
        {
            memcpy(tiles, art, sizeof(tiles));
            ToPals(&pal, colors, 1);
        }
        free(art);
        free(colors);
        shownSpecies = species;
        shownShiny = shiny;
        drawn = 0;
    }
    if (!valid)
    {
        CtrVideo_SetFollowerCard(NULL);
        drawn = 0;
        return;
    }
    GetMonData(mon, MON_DATA_NICKNAME, name);
    name[POKEMON_NAME_LENGTH] = EOS;
    lvl = GetMonData(mon, MON_DATA_LEVEL);
    hp = GetMonData(mon, MON_DATA_HP);
    maxHp = GetMonData(mon, MON_DATA_MAX_HP);
    for (int i = 0; i < POKEMON_NAME_LENGTH && name[i] != EOS; ++i)
        state = (state ^ name[i]) * 16777619u;
    state = (state ^ (lvl | (u32)hp << 8 | (u32)maxHp << 20)) * 16777619u;
    state |= 1;
    if (state == drawn)
        return;
    drawn = state;
    /* The Nidoran not renamed have the mark in their name already. */
    gender = GetMonGender(mon);
    end = name + StringLength(name);
    if (gender != MON_GENDERLESS
     && !((species == SPECIES_NIDORAN_M || species == SPECIES_NIDORAN_F)
          && StringCompare(name, gSpeciesNames[species]) == 0))
    {
        *end++ = CHAR_SPACE;
        *end = EOS;
        marked = StrWidth(&sNormal, name);
        *end++ = gender == MON_FEMALE ? CHAR_FEMALE : CHAR_MALE;
        *end = EOS;
    }
    StringCopy(level, Ascii(CTR_TEXT("Lv.", "Nv.", "N.", "Lv.", "Nv.", "Lv.", "Lv.")));
    ConvertIntToDecimalStringN(level + StringLength(level), lvl, STR_CONV_MODE_LEFT_ALIGN, 3);
    mark = gender == MON_FEMALE ? CLK_RGBA(255, 128, 168, 255) : CLK_RGBA(96, 176, 255, 255);
    CardPill(picture, tiles, pal.c, name, marked, mark, level, hp, maxHp);
    CtrVideo_SetFollowerCard(picture);
}

#endif
