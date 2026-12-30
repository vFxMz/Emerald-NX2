/* ------------------------------------------------------------------------ */
/* CLASSIC HD: the game's own box, its "HP" badge, HP bar and "EXP" bar      */
/* drawn again over the picture as rectangles, the same shapes and colours   */
/* with sharp edges. Measures are the approved mockup's, in screen pixels of */
/* a 1920 wide picture, against the art they cover.                          */
/* ------------------------------------------------------------------------ */

typedef struct { float x0, y0, x1, y1; } Area;

/* The opaque part of a piece of art placed at (x, y) of the picture. */
static bool ArtArea(const Art *art, int x, int y, Area *area)
{
    int left = art->w, right = -1, top = art->h, bottom = -1;

    if (!art->pixels)
        return false;
    for (int j = 0; j < art->h; ++j)
        for (int i = 0; i < art->w; ++i)
            if ((art->pixels[j * art->w + i] & 255) > 127)
            {
                left = i < left ? i : left;
                right = i > right ? i : right;
                top = j < top ? j : top;
                bottom = j > bottom ? j : bottom;
            }
    if (right < 0)
        return false;
    area->x0 = x + art->x + left;
    area->y0 = y + art->y + top;
    area->x1 = x + art->x + right + 1;
    area->y1 = y + art->y + bottom + 1;
    return true;
}

static void Add(CtrHudBox *box, float x0, float y0, float x1, float y1, uint32_t colour)
{
    if (box->rectCount < CTR_HUD_RECTS && x1 > x0 && y1 > y0)
    {
        struct CtrHudRect *r = &box->rects[box->rectCount++];

        r->x0 = x0;
        r->y0 = y0;
        r->x1 = x1;
        r->y1 = y1;
        r->colour = colour;
    }
}

/* The game's chunky letters, 5 x 5, a row a byte, the left cell the high bit. */
static void Letters(CtrHudBox *box, const char *text, float x, float y, float cw, float ch, float advance,
                    uint32_t top, uint32_t bottom)
{
    static const struct { char c; uint8_t rows[5]; } letters[] = {
        {'E', {0x1F, 0x10, 0x1E, 0x10, 0x1F}}, {'H', {0x1B, 0x1B, 0x1F, 0x1B, 0x1B}},
        {'K', {0x1B, 0x1E, 0x1C, 0x1E, 0x1B}}, {'P', {0x1E, 0x1B, 0x1F, 0x18, 0x18}},
        {'S', {0x1F, 0x18, 0x1F, 0x03, 0x1F}}, {'V', {0x1B, 0x1B, 0x1B, 0x0E, 0x04}},
        {'X', {0x1B, 0x0E, 0x04, 0x0E, 0x1B}},
    };

    for (; *text; ++text, x += advance)
        for (unsigned i = 0; i < sizeof(letters) / sizeof(letters[0]); ++i)
            if (letters[i].c == *text)
                for (int row = 0; row < 5; ++row)
                    for (int col = 0, from = -1; col <= 5; ++col)
                    {
                        const bool on = col < 5 && (letters[i].rows[row] & (0x10 >> col));

                        if (on && from < 0)
                            from = col;
                        else if (!on && from >= 0)
                        {
                            Add(box, x + from * cw, y + row * ch, x + col * cw, y + (row + 1) * ch,
                                row < 3 ? top : bottom);
                            from = -1;
                        }
                    }
}

static void Sharp(CtrHudBox *box, const Slot *slot, const Layout *layout, bool numbers, int barX, int barY, bool pair)
{
    static const uint32_t light[3] = {0xB8F8D0FFu, 0xFCF0B0FFu, 0xFCC0B8FFu};
    static const uint32_t mid[3] = {0x58D088FFu, 0xF0C838FFu, 0xF06858FFu};
    static const uint32_t dark[3] = {0x40B46EFFu, 0xC89820FFu, 0xC04848FFu};
    const bool status = slot->status != CTR_HUD_STATUS_NONE && slot->status <= CTR_HUD_STATUS_BRN;
    const bool pill = status && slot->kind != CTR_HUD_SINGLE_PLAYER;
    Area a;

    if (!layout->safari && !numbers && ArtArea(&sArt[ART_HP_TRACK], barX, barY, &a))
    {
        /* The badge measured 414 x 36 in the mockup. HD PLUS's pair has it
         * flatter, to leave a gap to the name above and the numbers below. */
        if (pair)
            a.y1 = a.y0 + 6.0f;
        const float u = (a.x1 - a.x0) / 414.0f, v = (a.y1 - a.y0) / 36.0f;
        const int colour = slot->hpColour > 2 ? 0 : slot->hpColour;
        const int pixels = slot->hpPixels > 48 ? 48 : slot->hpPixels;
#define HP(l, t, r, b, c) Add(box, a.x0 + (l)*u, a.y0 + (t)*v, a.x0 + (r)*u, a.y0 + (b)*v, c)
        /* A status pill takes the label's place. */
        if (!pill)
        {
            HP(4, 0, 100, 36, 0x506658FFu);
            HP(0, 4, 100, 32, 0x506658FFu);
            HP(8, 30, 100, 36, 0x607666FFu);
            Letters(box, CTR_TEXT("HP", "PS", "PV", "PS", "PS", "KP", "HP"), a.x0 + 14 * u, a.y0 + 5 * v, 6 * u,
                    5 * v, 37 * u, 0xF8A47CFFu, 0xEC8868FFu);
        }
        HP(94, 30, 414, 36, 0x607666FFu);
        HP(410, 4, 414, 32, 0x506658FFu);
        /* The white rim, its corners stepped, then the track and the fill. */
        HP(100, 4, 404, 32, 0xF8FCF8FFu);
        HP(94, 10, 410, 26, 0xF8FCF8FFu);
        HP(100, 26, 404, 32, 0xC8D4CEFFu);
        HP(102, 10, 402, 26, 0x484A54FFu);
        HP(102, 20, 402, 26, 0x5C6262FFu);
        if (pixels)
        {
            const float to = 102 + 300.0f * pixels / 48;

            HP(102, 10, to, 14, light[colour]);
            HP(102, 14, to, 20, mid[colour]);
            HP(102, 20, to, 26, dark[colour]);
        }
        HP(102, 10, 106, 14, 0xF8FCF8FFu);
        HP(102, 22, 106, 26, 0xF8FCF8FFu);
#undef HP
    }
    if (pair)
    {
        /* HD PLUS's doubles player: the EXP inside the box, on the HP
         * numbers' line, as there is no room under it. */
        const float px = CTR_GAME_WIDTH / 1920.0f;
        const float x0 = barX + 19.0f, x1 = x0 + 23.0f, cy = 29.0f;
        const int pixels = slot->expPixels > 64 ? 64 : slot->expPixels;
        const float to = x0 + (x1 - x0) * pixels / 64;

        Letters(box, CTR_TEXT("EXP", "EXP", "EXP", "ESP", "EXP", "EP", "EXP"), barX + 1.0f, cy - 12 * px, 4 * px,
                5 * px, 26 * px, 0xD89C00FFu, 0xB88000FFu);
        Add(box, x0 - 4 * px, cy - 10 * px, x1 + 4 * px, cy + 10 * px, 0x20242CFFu);
        Add(box, x0, cy - 6 * px, x1, cy + 6 * px, 0x3E4650FFu);
        Add(box, x0, cy - 6 * px, to, cy + 6 * px, 0x40C8F8FFu);
        Add(box, x0, cy - 6 * px, to, cy - 2 * px, 0x7CFFFFFFu);
    }
    if (layout->exp && ArtArea(&sArt[ART_EXP_FILL], 0, 0, &a))
    {
        /* One screen pixel of the 1920 wide picture, in texels. */
        const float u = 1920.0f / CTR_GAME_WIDTH, px = 1.0f / u;
        const float x0 = a.x0, x1 = a.x1, y0 = a.y0, y1 = a.y1;
        const float cy = (y0 + y1) * 0.5f;
        const int pixels = slot->expPixels > 64 ? 64 : slot->expPixels;
        const float to = x0 + (x1 - x0) * pixels / 64;

        Add(box, x0 - 102 * px, cy - 14 * px, x1 + 8 * px, cy + 14 * px, 0x486040FFu);
        Add(box, x0 - 98 * px, cy - 18 * px, x1 + 4 * px, cy + 18 * px, 0x486040FFu);
        Letters(box, CTR_TEXT("EXP", "EXP", "EXP", "ESP", "EXP", "EP", "EXP"), x0 - 86 * px, cy - 12 * px, 4 * px,
                5 * px, 26 * px, 0xFFD040FFu, 0xF0B820FFu);
        Add(box, x0 - 4 * px, cy - 10 * px, x1 + 4 * px, cy + 10 * px, 0x20242CFFu);
        Add(box, x0, cy - 6 * px, x1, cy + 6 * px, 0x3E4650FFu);
        Add(box, x0, cy - 6 * px, to, cy + 6 * px, 0x40C8F8FFu);
        Add(box, x0, cy - 6 * px, to, cy - 2 * px, 0x7CFFFFFFu);
    }
}
