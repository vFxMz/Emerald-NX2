/*
 * SW2 OPTIMIZED (BATTLE MENU 2): the action and move menus as coloured buttons in
 * the wide box, in the style of the lower screen's panel menu. The game's
 * classic menu runs underneath; only the picture is ours. The
 * labels are the game's own glyphs, lifted from the windows it prints in BG0
 * (rows 35..38 the action menu, 55..58 the moves), so every language follows.
 * The picture is made at one texel a game pixel, over the panel's inside
 * (38 lines from the fifth of its art).
 */
int CtrSettings_BattleMenu(void);
int CtrBattleMenu_Cursor(int kind);
int CtrBattleMenu_MoveType(int slot);

#define SW2_H 38
#define SW2_BTN_H 17
#define SW2_RGB(r, g, b) (0xFF000000u | (uint32_t)(b) << 16 | (uint32_t)(g) << 8 | (uint32_t)(r))
#define SW2_DARK SW2_RGB(32, 36, 48)

static uint32_t sSw2Pixels[TOP_W_MAX * SW2_H];
static GLuint sSw2Tex;

static void Sw2Dot(int x, int y, uint32_t c)
{
    if (x >= 0 && x < TOP_W && y >= 0 && y < SW2_H)
        sSw2Pixels[y * TOP_W + x] = c;
}

/* A box with its corners cut by `cut`. */
static void Sw2Cut(int x, int y, int w, int h, int cut, uint32_t c)
{
    for (int j = 0; j < h; ++j)
    {
        int edge = j < h - 1 - j ? j : h - 1 - j;
        int in = edge < cut ? cut - edge : 0;

        for (int i = in; i < w - in; ++i)
            Sw2Dot(x + i, y + j, c);
    }
}

static uint32_t Sw2Shade(uint32_t c, int percent)
{
    unsigned r = (c & 255) * percent / 100, g = ((c >> 8) & 255) * percent / 100, b = ((c >> 16) & 255) * percent / 100;

    return SW2_RGB(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b);
}

/* The palette index of BG0's pixel (x, y), in its 256x512 picture. */
static unsigned Sw2Index(unsigned map, unsigned size, unsigned chars, int x, int y, unsigned *bank)
{
    unsigned entry = MapEntry(map, size, x / 8, y / 8);
    unsigned address = chars + (entry & 1023) * 32;
    unsigned px = x & 7, py = y & 7;

    if (entry & 1024) px = 7 - px;
    if (entry & 2048) py = 7 - py;
    if (address + 32 > 0x10000) address = 0;
    *bank = entry >> 12;
    return (sMem.vram[address + py * 4 + px / 2] >> ((px & 1) * 4)) & 15;
}

/* The window's text from (sx, sy), w x h, at (dx, dy): its dark pixels in
 * white with a shadow (on a button), or all but the fill as they are. */
static void Sw2Text(unsigned map, unsigned size, unsigned chars, int sx, int sy, int w, int h, int dx, int dy, bool white)
{
    unsigned bank, fill = Sw2Index(map, size, chars, sx, sy, &bank);

    for (int pass = 0; pass < (white ? 2 : 1); ++pass)
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i)
            {
                unsigned index = Sw2Index(map, size, chars, sx + i, sy + j, &bank);
                uint32_t c;

                if (!index || index == fill)
                    continue;
                c = ToRGBA(Pal(bank * 16 + index));
                if (!white)
                    Sw2Dot(dx + i, dy + j, c | 0xFF000000u);
                else if ((c & 255) + ((c >> 8) & 255) + ((c >> 16) & 255) < 330)
                {
                    if (pass)
                        Sw2Dot(dx + i, dy + j, SW2_RGB(255, 255, 255));
                    else
                    {
                        Sw2Dot(dx + i + 1, dy + j, SW2_DARK);
                        Sw2Dot(dx + i, dy + j + 1, SW2_DARK);
                        Sw2Dot(dx + i + 1, dy + j + 1, SW2_DARK);
                        Sw2Dot(dx + i - 1, dy + j, SW2_DARK);
                        Sw2Dot(dx + i, dy + j - 1, SW2_DARK);
                    }
                }
            }
}

static void Sw2Button(int x, int y, int w, uint32_t colour, bool selected)
{
    const uint32_t white = SW2_RGB(238, 240, 244);

    if (selected)
    {
        Sw2Cut(x - 2, y - 1, w + 4, SW2_BTN_H + 2, 5, SW2_RGB(255, 150, 20));
        Sw2Cut(x - 1, y - 1, w + 2, SW2_BTN_H + 2, 4, SW2_RGB(255, 236, 130));
    }
    Sw2Cut(x, y, w, SW2_BTN_H, 4, SW2_DARK);
    Sw2Cut(x + 1, y + 1, w - 2, SW2_BTN_H - 2, 3, colour);
    Sw2Cut(x + 4, y + 2, w - 8, 3, 0, Sw2Shade(colour, 122));
    Sw2Cut(x + 3, y + SW2_BTN_H - 4, w - 6, 2, 0, Sw2Shade(colour, 75));
    /* The white end, slanted, with its ring. */
    for (int j = 1; j < SW2_BTN_H - 1; ++j)
    {
        int edge = j - 1 < SW2_BTN_H - 2 - j ? j - 1 : SW2_BTN_H - 2 - j;
        int from = edge < 3 ? 4 - edge : 1, to = 19 - j / 2;

        for (int i = from; i < to; ++i)
            Sw2Dot(x + i, y + j, white);
        Sw2Dot(x + to + 1, y + j, SW2_RGB(255, 255, 255));
    }
    for (int j = -4; j <= 4; ++j)
        for (int i = -4; i <= 4; ++i)
        {
            int d = i * i + j * j;

            if ((d <= 20 && d >= 11) || (j == 0 && d <= 16 && d >= 4))
                Sw2Dot(x + 8 + i, y + SW2_BTN_H / 2 + j, Sw2Shade(colour, 90));
        }
}

static void Sw2Line(int x0, int y0, int x1, int y1, int thick, uint32_t c)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int steps = dx > dy ? dx : dy;

    for (int i = 0; i <= steps; ++i)
    {
        int x = x0 + (steps ? ((x1 - x0) * i * 2 + (x1 > x0 ? steps : -steps)) / (2 * steps) : 0);
        int y = y0 + (steps ? ((y1 - y0) * i * 2 + (y1 > y0 ? steps : -steps)) / (2 * steps) : 0);

        Sw2Dot(x, y, c);
        if (thick)
            Sw2Dot(x + 1, y, c);
    }
}

/* The mark at a button's right end: 0 the slashes of LOTTA, 1 the bag, 3 the
 * runner of FUGA (2, POKéMON, has none: its name fills the button). */
static void Sw2Icon(int which, int x, int y, uint32_t colour)
{
    const uint32_t c = Sw2Shade(colour, 150) | (which == 3 ? 0x00404000u : 0);
    const int cy = y + SW2_BTN_H / 2;

    if (which == 0)
        for (int k = 0; k <= 8; k += 4)
            Sw2Line(x + k, cy + 5, x + k + 4, cy - 5, 1, c);
    else if (which == 1)
    {
        /* The lower screen's bag: handle, flap with its button, strap. */
        static const char *const bag[15] = {
            "....#####....",
            "...#ooooo#...",
            "...#o###o#...",
            ".###o#o#o###.",
            "#+++#ooo#+++#",
            "#++++###++++#",
            "#+++++++++++#",
            "##+++###+++##",
            "#+##+#o#+##+#",
            "#++##ooo##++#",
            "#++++###++++#",
            "#+++++#+++++#",
            "#+++++#+++++#",
            ".#++++#++++#.",
            "..#########..",
        };

        for (int j = 0; j < 15; ++j)
            for (int k = 0; k < 13; ++k)
                if (bag[j][k] != '.')
                    Sw2Dot(x + k, y + 1 + j,
                           Sw2Shade(colour, bag[j][k] == '#' ? 45 : bag[j][k] == 'o' ? 135 : 112));
    }
    else if (which == 3)
    {
        Sw2Cut(x + 6, cy - 6, 4, 4, 1, c);
        Sw2Line(x + 6, cy - 2, x + 4, cy + 2, 1, c);
        Sw2Line(x + 4, cy + 2, x + 8, cy + 3, 1, c);
        Sw2Line(x + 8, cy + 3, x + 7, cy + 6, 1, c);
        Sw2Line(x + 4, cy + 2, x, cy + 6, 1, c);
        Sw2Line(x + 7, cy - 2, x + 11, cy, 0, c);
        Sw2Line(x + 6, cy - 2, x + 2, cy - 1, 0, c);
        for (int k = -3; k <= 3; k += 3)
            Sw2Line(x - 6, cy + k, x - 3, cy + k, 0, c);
    }
}

static uint32_t Sw2TypeColour(int type)
{
    static const uint8_t colours[18][3] = {
        {146, 146, 124}, {184, 56, 46}, {168, 144, 240}, {148, 64, 150}, {196, 164, 78}, {168, 144, 56},
        {146, 164, 30}, {104, 84, 146}, {140, 140, 168}, {90, 140, 130}, {232, 112, 40}, {70, 126, 232},
        {96, 180, 70}, {226, 180, 24}, {232, 80, 128}, {90, 178, 186}, {104, 56, 236}, {100, 80, 66}};

    if (type < 0 || type >= 18)
        return SW2_RGB(120, 126, 130);
    return SW2_RGB(colours[type][0], colours[type][1], colours[type][2]);
}

/* The colour `quarters` of the way to white. */
static uint32_t Sw2Mix(uint32_t c, int quarters)
{
    unsigned r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255;

    return SW2_RGB(r + (255 - r) * quarters / 4, g + (255 - g) * quarters / 4, b + (255 - b) * quarters / 4);
}

/* The move's type, drawn at the button's right end: '#' outline, '+' body,
 * 'o' highlight, in shades of the button. */
static void Sw2TypeIcon(int type, int x, int y)
{
    static const char *const icon[18][13] = {
        /* Normale */
        {"......#......",
         ".....#+#.....",
         ".....#+#.....",
         "....#+++#....",
         ".####+o+####.",
         "#+++++o+++++#",
         ".#+++ooo+++#.",
         "..#+++o+++#..",
         "...#+++++#...",
         "..#+++#+++#..",
         "..#++#.#++#..",
         ".#++#...#++#.",
         "..##.....##.."},
        /* Lotta */
        {".............",
         "...##.##.##..",
         "..#++#++#++#.",
         "..#++#++#++#.",
         ".##++#++#++#.",
         "#++#++#++#++#",
         "#++#########.",
         "#+++++++++++#",
         ".#+++#####++#",
         ".#++++++++++#",
         "..#++++++++#.",
         "..#++++++++#.",
         "...########.."},
        /* Volante */
        {".............",
         "........####.",
         ".....###++++#",
         "...##+++++o+#",
         "..#+++ooooo+#",
         ".#++oo+++++#.",
         "#++o++ooooo#.",
         "#++++oo++++#.",
         ".#+++++ooo#..",
         "..#++++++#...",
         ".#++#++##....",
         "#++#.##......",
         ".##.........."},
        /* Veleno */
        {".....###.....",
         "...##+++##...",
         "..#+++++++#..",
         ".#+++++++++#.",
         ".#++##+##++#.",
         ".#++##+##++#.",
         ".#++++#++++#.",
         "..#+++++++#..",
         "...#+#+#+#...",
         "...#+++++#...",
         "....#####....",
         ".............",
         "............."},
        /* Terra */
        {".............",
         ".............",
         "......#......",
         ".....#+#.....",
         "....#+o+#....",
         "...#+ooo+#...",
         "..#+++++++#..",
         "..#++++++++#.",
         ".#+++++++#++#",
         "#++++#++##++#",
         "#+++##++++++#",
         "#+++++++++++#",
         ".###########."},
        /* Roccia */
        {".............",
         ".....####....",
         "...##++++#...",
         "..#++ooo++#..",
         ".#++oo++++##.",
         ".#+o++++++#+#",
         "#++++++++#++#",
         "#+++#+++#+++#",
         "#++++#++++++#",
         ".#++++#++++#.",
         "..#+++++++#..",
         "...#######...",
         "............."},
        /* Coleottero */
        {"...#.....#...",
         "..#+#...#+#..",
         "...#+###+#...",
         "....#+++#....",
         "..##++#++##..",
         ".#+++++++++#.",
         "#+#++o#++#++#",
         ".##+oo#+++##.",
         "#++++o#+++++#",
         ".##+++#+++##.",
         ".#++++#++++#.",
         "#+###+++###+#",
         ".#...###...#."},
        /* Spettro */
        {".....###.....",
         "...##+++##...",
         "..#+++++++#..",
         ".#+++++++++#.",
         ".#++##+##++#.",
         "#+++##+##+++#",
         "#+++++++++++#",
         "#+++++++++++#",
         "#+++++++++++#",
         "#+++++++++++#",
         "#++#+++#++++#",
         "#+#.#+#.#++#.",
         ".#...#...##.."},
        /* Acciaio */
        {".....###.....",
         "...##+++##...",
         "..#+#+o+#+#..",
         "..#+++o+++#..",
         ".###++o++###.",
         "#++++###++++#",
         "#+oo+###++++#",
         "#++++###++++#",
         ".###+++++###.",
         "..#+++++++#..",
         "..#+#+++#+#..",
         "...##+++##...",
         ".....###....."},
        /* ??? */
        {"....#####....",
         "...#+++++#...",
         "..#++###++#..",
         "..#++#.#++#..",
         "...##..#++#..",
         "......#++#...",
         ".....#++#....",
         ".....#++#....",
         ".....#++#....",
         "......##.....",
         ".....#++#....",
         ".....#++#....",
         "......##....."},
        /* Fuoco */
        {"......#......",
         ".....#+#.....",
         ".....#++#.#..",
         "...##+++##+#.",
         "..#+#++++#+#.",
         "..#++++++++#.",
         ".#++++o++++#.",
         ".#+++ooo+++#.",
         ".#++oooo+++#.",
         ".#++ooooo++#.",
         "..#++ooo++#..",
         "...#+++++#...",
         "....#####...."},
        /* Acqua */
        {"......#......",
         ".....#+#.....",
         ".....#+#.....",
         "....#+++#....",
         "....#+++#....",
         "...#+++++#...",
         "..#+++++++#..",
         "..#+o++++++#.",
         ".#++o+++++++#",
         ".#++oo++++++#",
         "..#++o+++++#.",
         "...#+++++##..",
         "....#####...."},
        /* Erba */
        {"........####.",
         ".....###++++#",
         "...##+++++++#",
         "..#+++++++#+#",
         ".#++++++#++#.",
         ".#++++#++++#.",
         "#+++#+++++#..",
         "#++#++++++#..",
         "#++#+++++#...",
         ".##+++++#....",
         "..######.....",
         ".#...........",
         "............."},
        /* Elettro */
        {"......#####..",
         ".....#+++++#.",
         "....#++o++#..",
         "...#++o++#...",
         "..#++o++###..",
         ".#+++++++++#.",
         ".#++++ooo++#.",
         "..####++++#..",
         "....#+++##...",
         "...#++##.....",
         "..#++#.......",
         "..#+#........",
         "...#........."},
        /* Psico */
        {".............",
         ".............",
         "....#####....",
         "...#+++++#...",
         "..#+++++++#..",
         ".#+++###+++#.",
         "#++++#o#++++#",
         ".#+++###+++#.",
         "..#+++++++#..",
         "...#+++++#...",
         "....#####....",
         ".............",
         "............."},
        /* Ghiaccio */
        {"......#......",
         "....##+##....",
         "..##+#+#+##..",
         ".#+##+++##+#.",
         ".#++##+##++#.",
         ".###+#+#+###.",
         "#++++++o++++#",
         ".###+#+#+###.",
         ".#++##+##++#.",
         ".#+##+++##+#.",
         "..##+#+#+##..",
         "....##+##....",
         "......#......"},
        /* Drago */
        {".#.........#.",
         "#+#.......#+#",
         "#++#.....#++#",
         ".#++#####++#.",
         "..#+++++++#..",
         ".#+++++++++#.",
         ".#++#+++#++#.",
         ".#++##+##++#.",
         "..#+++++++#..",
         "..#++#+#++#..",
         "...#+++++#...",
         "....#+++#....",
         ".....###....."},
        /* Buio */
        {".....####....",
         "...##++++#...",
         "..#++++##....",
         ".#++++#......",
         "#++++#.......",
         "#++++#.......",
         "#++++#....#..",
         "#++++#...#+#.",
         "#+++++###++#.",
         ".#+++++++++#.",
         "..#+++++++#..",
         "...##+++##...",
         ".....###....."},
    };
    uint32_t colour, body, light;

    if (type < 0 || type >= 18)
        return;
    colour = Sw2TypeColour(type);
    body = Sw2Mix(colour, 2);
    light = Sw2Mix(colour, 3);
    for (int j = 0; j < 13; ++j)
        for (int i = 0; i < 13; ++i)
            if (icon[type][j][i] != '.')
                Sw2Dot(x + i, y + 2 + j,
                       icon[type][j][i] == '#' ? Sw2Shade(colour, 40) : icon[type][j][i] == 'o' ? light : body);
}

/* The menu's picture for `kind`: 1 the action menu, 2 the moves, 3 YES/NO. */
static void Sw2Make(unsigned map, unsigned size, unsigned chars, int kind)
{
    const unsigned control = Reg(8);
    /* YES/NO has no menu of its own: the game's arrow (tile 1) at YES or not. */
    const int cursor = kind == 3 ? ((BgMapEntry(((control >> 8) & 31) * 0x800, control >> 14, 25, 9) & 1023) == 1 ? 0 : 1)
                                 : CtrBattleMenu_Cursor(kind);
    const int top = 1, bottom = 20, right = TOP_W - 18;

    memset(sSw2Pixels, 0, sizeof(sSw2Pixels));
    if (kind == 3)
    {
        const int w = 100;

        for (int i = 0; i < 2; ++i)
        {
            const uint32_t colour = i ? SW2_RGB(222, 52, 56) : SW2_RGB(58, 166, 86);
            const int y = i ? bottom : top;

            /* The box's two lines, in its window (26, 9). */
            Sw2Button(right - w, y, w, colour, i == cursor);
            Sw2Text(map, size, chars, 208, 72 + 16 * i, 24, 16, right - w + 27, y, true);
        }
    }
    else if (kind == 1)
    {
        const uint32_t colour[4] = {SW2_RGB(222, 52, 56), SW2_RGB(228, 176, 30), SW2_RGB(58, 166, 86), SW2_RGB(40, 112, 214)};
        const int w = 100, x0 = right - 2 * w - 4;

        for (int i = 0; i < 4; ++i)
        {
            int x = x0 + (i & 1) * (w + 4), y = i < 2 ? top : bottom;
            /* The window's columns: 17..22 and 24..28 (the GBA's arrow,
             * in the columns between, is left out). */
            int sx = (i & 1) ? 192 : 136, sw = (i & 1) ? 40 : 48;

            Sw2Button(x, y, w, colour[i], i == cursor);
            Sw2Icon(i, x + w - 18, y, colour[i]);
            Sw2Text(map, size, chars, sx, i < 2 ? 280 : 296, sw, 16, x + 27, y, true);
        }
    }
    else
    {
        const int boxW = 90, boxX = right - boxW, left = 18, w = (boxX - 4 - left - 4) / 2;
        uint32_t of = SW2_RGB(112, 104, 160);

        for (int i = 0; i < 4; ++i)
        {
            int x = left + (i & 1) * (w + 4), y = i < 2 ? top : bottom;
            int type = CtrBattleMenu_MoveType(i);

            Sw2Button(x, y, w, Sw2TypeColour(type), i == cursor);
            Sw2TypeIcon(type, x + w - 19, y);
            Sw2Text(map, size, chars, (i & 1) ? 88 : 16, i < 2 ? 440 : 456, 64, 16, x + 25, y, true);
        }
        if (CtrBattleMenu_MoveType(cursor) >= 0)
            of = Sw2TypeColour(CtrBattleMenu_MoveType(cursor));
        Sw2Cut(boxX, 0, boxW, SW2_H - 1, 4, of);
        Sw2Cut(boxX + 2, 2, boxW - 4, SW2_H - 5, 3, SW2_RGB(248, 248, 244));
        /* "PP" and what is left of it, then the type's line. */
        Sw2Text(map, size, chars, 168, 440, 24, 16, boxX + 8, 3, false);
        Sw2Text(map, size, chars, 200, 440, 32, 16, boxX + boxW - 40, 3, false);
        Sw2Text(map, size, chars, 168, 456, 64, 16, boxX + 8, 19, false);
    }
}

/*
 * The bar's backdrop: the lower screen's battle panel (the great ball, the band
 * across, the dark strips) redrawn for the wide box's inside (its art's
 * columns 15 to TOP_W - 15, lines 5 to 43: gen_battle_hud.py, draw_text_box).
 * Made once; BoxDraw puts it over the box's art and under the message.
 */
#define SW2_BACK_X 15
#define SW2_BACK_Y 5
#define SW2_BACK_W (TOP_W - 2 * SW2_BACK_X)
#define SW2_BACK_H 38

static uint32_t sSw2Back[TOP_W_MAX * SW2_BACK_H];
static GLuint sSw2BackTex;

static uint32_t Sw2Blend(uint32_t a, uint32_t b, int t, int of)
{
    uint32_t out = 0xFF000000u;

    for (int s = 0; s < 24; s += 8)
    {
        int x = (a >> s) & 255, y = (b >> s) & 255;

        out |= (uint32_t)(x + (y - x) * t / of) << s;
    }
    return out;
}

static void Sw2BackRect(int x0, int y0, int x1, int y1, uint32_t c)
{
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < SW2_BACK_H; ++y)
        for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < SW2_BACK_W; ++x)
            sSw2Back[y * SW2_BACK_W + x] = c;
}

/* The ring of radii (from, to] about (cx, cy); from 0, the disc. */
static void Sw2BackRing(int cx, int cy, int from, int to, uint32_t c)
{
    for (int y = 0; y < SW2_BACK_H; ++y)
        for (int x = 0; x < SW2_BACK_W; ++x)
        {
            int d = (x - cx) * (x - cx) + (y - cy) * (y - cy);

            if (d <= to * to + to && (!from || d > from * from + from))
                sSw2Back[y * SW2_BACK_W + x] = c;
        }
}

static void Sw2MakeBackdrop(void)
{
    const uint32_t top = SW2_RGB(54, 137, 121), low = SW2_RGB(44, 118, 105), band = SW2_RGB(69, 163, 139);
    const uint32_t strip = SW2_RGB(41, 76, 82), edge = SW2_RGB(150, 225, 205);
    const uint32_t ring = Sw2Blend(low, SW2_RGB(40, 117, 101), 55, 100);
    const int w = SW2_BACK_W, h = SW2_BACK_H, cx = w / 2, cy = h / 2;

    for (int y = 0; y < h; ++y)
        Sw2BackRect(0, y, w - 1, y, Sw2Blend(top, low, y, h - 1));
    /* The dotted sides. */
    for (int y = 6; y < h - 5; y += 3)
        for (int x = 2; x < w - 1; x += 3)
            if (x < 84 || x > w - 86)
                Sw2BackRect(x, y, x, y, Sw2Blend(top, strip, 30, 100));
    Sw2BackRing(cx, cy, 68, 73, ring);
    Sw2BackRing(cx, cy, 55, 56, ring);
    Sw2BackRect(0, cy - 4, w - 1, cy + 3, band);
    for (int x = 28; x < w - 20; x += 46)
    {
        Sw2BackRect(x, 6, x, cy - 5, band);
        Sw2BackRect(x, cy + 4, x, h - 7, band);
    }
    Sw2BackRing(cx, cy, 0, 16, band);
    Sw2BackRing(cx, cy, 0, 11, top);
    Sw2BackRing(cx, cy, 0, 8, band);
    Sw2BackRing(cx, cy, 0, 6, Sw2Blend(top, edge, 35, 100));
    Sw2BackRing(cx - 2, cy - 2, 0, 2, Sw2Blend(top, edge, 70, 100));
    /* The dark strips, five lines at the ends and two between the notches,
     * with their light edge. */
    for (int x = 0; x < w; ++x)
    {
        int in = x < w - 1 - x ? x : w - 1 - x;
        int deep = in <= 52 ? 5 : in >= 55 ? 2 : 5 - (in - 52);

        Sw2BackRect(x, 0, x, deep - 1, strip);
        Sw2BackRect(x, deep, x, deep, edge);
        Sw2BackRect(x, h - deep, x, h - 1, strip);
        Sw2BackRect(x, h - deep - 1, x, h - deep - 1, edge);
    }
    /* The panel's rounded corners: the art shows through. */
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i)
            if ((4 - i) * (4 - i) + (4 - j) * (4 - j) > 20)
            {
                sSw2Back[j * w + i] = sSw2Back[j * w + w - 1 - i] = 0;
                sSw2Back[(h - 1 - j) * w + i] = sSw2Back[(h - 1 - j) * w + w - 1 - i] = 0;
            }
}

/* Under the message and the buttons, `y0` the box's art's first line. */
static void Sw2Backdrop(float y0)
{
    const uint32_t c = ToRGBA(sPaletteFadeColor);
    const float y = y0 + SW2_BACK_Y;

    if (CtrSettings_BattleMenu() != 2)
        return;
    if (!sSw2BackTex)
    {
        Sw2MakeBackdrop();
        sSw2BackTex = Texture(SW2_BACK_W, SW2_BACK_H, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
        glBindTexture(GL_TEXTURE_2D, sSw2BackTex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, SW2_BACK_W, SW2_BACK_H, GL_RGBA, GL_UNSIGNED_BYTE, sSw2Back);
    }
    BlendOver();
    glUseProgram(sQuadProg);
    glUniform1f(sQMix, sPaletteFade);
    Quad(sSw2BackTex, false, QUAD_MIX, SW2_BACK_X, y, SW2_BACK_X + SW2_BACK_W, y + SW2_BACK_H, 0, 0, 1, 1,
         (c & 255) / 255.0f, ((c >> 8) & 255) / 255.0f, ((c >> 16) & 255) / 255.0f, 1, 1, 1);
}

/* Over the panel, `down` lines scrolled. */
static void Sw2Draw(int down)
{
    const float ty = sBoxArtY + 5 + down + BoxOffset();

    if (!sSw2Tex)
        sSw2Tex = Texture(TOP_W_MAX, SW2_H, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
    glBindTexture(GL_TEXTURE_2D, sSw2Tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, TOP_W, SW2_H, GL_RGBA, GL_UNSIGNED_BYTE, sSw2Pixels);
    BlendOver();
    /* The screen's fade as a tint, as the panel under it. */
    {
        const uint32_t c = ToRGBA(sPaletteFadeColor);

        glUseProgram(sQuadProg);
        glUniform1f(sQMix, sPaletteFade);
        Quad(sSw2Tex, false, QUAD_MIX, 0, ty, TOP_W, ty + SW2_H, 0, 0, (float)TOP_W / TOP_W_MAX, 1,
             (c & 255) / 255.0f, ((c >> 8) & 255) / 255.0f, ((c >> 16) & 255) / 255.0f, 1, 1, 1);
    }
}
