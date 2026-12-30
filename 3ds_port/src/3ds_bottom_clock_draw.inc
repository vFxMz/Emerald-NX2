/*
 * The five looks of the field's clock, drawn into an RGBA picture of the top
 * right corner of a 1920x1080 screen (R in the low byte). Nothing of the game
 * here: the text comes in as a mask of its glyphs.
 */
#define CLK_W CTR_SCREEN_CLOCK_W
#define CLK_H CTR_SCREEN_CLOCK_H
#define CLK_LEFT (1920 - CLK_W)

enum { CLK_DAY, CLK_NIGHT, CLK_DAWN, CLK_DUSK };

/* 1 a glyph's ink, 2 its shadow; `top` is the row of the digits' first ink. */
typedef struct
{
    uint8_t px[16][48];
    int width, top;
} ClockText;

static const char *const sClockIcons[4][13] = {
  {
    "......#......",
    "......#......",
    "..#.......#..",
    ".....###.....",
    "....#ooo#....",
    "...#ooooo#...",
    "##.#ooooo#.##",
    "...#ooooo#...",
    "....#ooo#....",
    ".....###.....",
    "..#.......#..",
    "......#......",
    "......#......"
  },
  {
    ".............",
    "....#........",
    "...#.........",
    "..#o.........",
    ".#oo.........",
    ".#oo.........",
    ".#oo.........",
    ".#ooo........",
    ".#oooo.......",
    "..#oooo......",
    "...#ooooo#...",
    "....#####....",
    "............."
  },
  {
    "......#......",
    ".....###.....",
    "....#.#.#....",
    "......#......",
    ".............",
    ".....###.....",
    "...##ooo##...",
    "..#ooooooo#..",
    ".#ooooooooo#.",
    ".............",
    "#############",
    ".............",
    "..###...###.."
  },
  {
    "......#......",
    "....#.#.#....",
    ".....###.....",
    "......#......",
    ".............",
    ".....###.....",
    "...##ooo##...",
    "..#ooooooo#..",
    ".#ooooooooo#.",
    ".............",
    "#############",
    ".............",
    "..###...###.."
  }
};

#define CLK_RGBA(r, g, b, a) ((uint32_t)(r) | (uint32_t)(g) << 8 | (uint32_t)(b) << 16 | (uint32_t)(a) << 24)

/* x, y on the 1920x1080 screen. */
static void ClockSet(uint32_t *out, int x, int y, uint32_t c)
{
    x -= CLK_LEFT;
    if (x >= 0 && x < CLK_W && y >= 0 && y < CLK_H)
        out[y * CLK_W + x] = c;
}

static void ClockOver(uint32_t *out, int x, int y, uint32_t c)
{
    uint32_t under, sa, da, a, r = 0;

    x -= CLK_LEFT;
    if (x < 0 || x >= CLK_W || y < 0 || y >= CLK_H)
        return;
    under = out[y * CLK_W + x];
    sa = c >> 24;
    da = (under >> 24) * (255 - sa) / 255;
    a = sa + da;
    if (!a)
        return;
    for (int i = 0; i < 24; i += 8)
        r |= ((((c >> i) & 255) * sa + ((under >> i) & 255) * da) / a) << i;
    out[y * CLK_W + x] = r | a << 24;
}

/* A box with round corners, its edges included. */
static void ClockBox(uint32_t *out, int x0, int y0, int x1, int y1, int radius, uint32_t c)
{
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
        {
            const int dx = x < x0 + radius ? x0 + radius - x : x > x1 - radius ? x - (x1 - radius) : 0;
            const int dy = y < y0 + radius ? y0 + radius - y : y > y1 - radius ? y - (y1 - radius) : 0;

            if (dx * dx + dy * dy <= radius * radius + radius)
                ClockSet(out, x, y, c);
        }
}

/* A band between y0 and y1 whose left end slants from xTop to xBottom. */
static void ClockSlant(uint32_t *out, int xTop, int xBottom, int y0, int y1, uint32_t c)
{
    for (int y = y0; y <= y1; ++y)
        for (int x = xTop - ((xTop - xBottom) * (y - y0) + (y1 - y0) / 2) / (y1 - y0); x < 1920; ++x)
            ClockSet(out, x, y, c);
}

static void ClockIcon(uint32_t *out, int part, int x, int y, int k, uint32_t line, uint32_t fill)
{
    if (part == CLK_DUSK && line != fill)
    {
        line = CLK_RGBA(184, 64, 40, 255);
        fill = CLK_RGBA(255, 144, 56, 255);
    }
    for (int row = 0; row < 13; ++row)
        for (int col = 0; col < 13; ++col)
        {
            const char p = sClockIcons[part][row][col];

            if (p == '.')
                continue;
            for (int j = 0; j < k; ++j)
                for (int i = 0; i < k; ++i)
                    ClockOver(out, x + col * k + i, y + row * k + j, p == '#' ? line : fill);
        }
}

/* The text's picture begins at x, y; a shadow of 0 is none. */
static void ClockWrite(uint32_t *out, const ClockText *t, int x, int y, int k, uint32_t ink, uint32_t shadow)
{
    for (int row = 0; row < 16; ++row)
        for (int col = 0; col < 48; ++col)
        {
            const uint32_t c = t->px[row][col] == 1 ? ink : t->px[row][col] == 2 ? shadow : 0;

            if (!c)
                continue;
            for (int j = 0; j < k; ++j)
                for (int i = 0; i < k; ++i)
                    ClockOver(out, x + col * k + i, y + (row - t->top + 2) * k + j, c);
        }
}

/* Draws `style` (1 to 5); returns how opaque the whole is to be shown. */
static float ClockPaint(uint32_t *out, int style, int part, const ClockText *t)
{
    const uint32_t line = CLK_RGBA(208, 120, 32, 255), fill = CLK_RGBA(255, 216, 88, 255);
    const uint32_t white = CLK_RGBA(255, 255, 255, 255);
    const int W1 = 1920;

    memset(out, 0, CLK_W * CLK_H * sizeof(*out));
    switch (style)
    {
    case 1: /* a dark pill */
        ClockBox(out, W1 - 236, 24, W1 - 24, 96, 36, CLK_RGBA(16, 24, 32, 150));
        ClockIcon(out, part, W1 - 220, 34, 4, line, fill);
        ClockWrite(out, t, W1 - 44 - t->width * 4, 34, 4, white, CLK_RGBA(0, 0, 0, 140));
        return 1.0f;
    case 2: /* the text alone, outlined */
    {
        const uint32_t dark = CLK_RGBA(24, 32, 40, 255);
        const int px = W1 - 28 - t->width * 5;

        for (int dx = -4; dx <= 4; dx += 4)
            for (int dy = -4; dy <= 4; dy += 4)
                ClockWrite(out, t, px + dx, 28 + dy, 5, dark, 0);
        ClockIcon(out, part, px - 84 - 4, 28, 5, dark, dark);
        ClockIcon(out, part, px - 84 + 4, 28, 5, dark, dark);
        ClockIcon(out, part, px - 84, 28 - 4, 5, dark, dark);
        ClockIcon(out, part, px - 84, 28 + 4, 5, dark, dark);
        ClockIcon(out, part, px - 84, 28, 5, line, fill);
        ClockWrite(out, t, px, 28, 5, white, 0);
        return 0.92f;
    }
    case 3: /* the game's window */
    {
        const int x0 = W1 - 244, y0 = 24, x1 = W1 - 24, y1 = 108;

        ClockBox(out, x0, y0, x1, y1, 16, CLK_RGBA(64, 104, 120, 255));
        ClockBox(out, x0 + 6, y0 + 6, x1 - 6, y1 - 6, 11, CLK_RGBA(120, 184, 200, 255));
        ClockBox(out, x0 + 12, y0 + 12, x1 - 12, y1 - 12, 7, CLK_RGBA(248, 248, 248, 255));
        ClockIcon(out, part, x0 + 24, y0 + 16, 4, line, fill);
        ClockWrite(out, t, x1 - 26 - t->width * 4, y0 + 16, 4, CLK_RGBA(56, 56, 64, 255),
                   CLK_RGBA(208, 208, 200, 255));
        return 0.85f;
    }
    case 4: /* an emerald tab out of the edge */
    {
        const int x0 = W1 - 250;

        ClockSlant(out, x0 + 36, x0, 28, 104, CLK_RGBA(24, 120, 88, 215));
        ClockSlant(out, x0 + 36, x0 + 32, 28, 36, CLK_RGBA(120, 224, 168, 235));
        ClockIcon(out, part, x0 + 50, 44, 4, CLK_RGBA(232, 152, 40, 255), CLK_RGBA(255, 232, 120, 255));
        ClockWrite(out, t, W1 - 24 - t->width * 4, 44, 4, white, CLK_RGBA(8, 72, 56, 255));
        return 1.0f;
    }
    default: /* a medallion of the sky, the hour under it */
    {
        const int cx = W1 - 108;
        const uint32_t sky = part == CLK_DAY ? CLK_RGBA(96, 176, 232, 230) : part == CLK_DAWN ? CLK_RGBA(232, 160, 184, 235)
                           : part == CLK_DUSK ? CLK_RGBA(120, 72, 136, 235) : CLK_RGBA(40, 48, 104, 235);

        ClockBox(out, cx - 76, 88, cx + 76, 148, 14, CLK_RGBA(16, 24, 32, 165));
        for (int y = 16; y <= 120; ++y)
            for (int x = cx - 52; x <= cx + 52; ++x)
            {
                const int d = (x - cx) * (x - cx) + (y - 68) * (y - 68);

                if (d <= 52 * 52 + 52)
                    ClockSet(out, x, y, d > 45 * 45 + 45 ? CLK_RGBA(248, 248, 240, 255) : sky);
            }
        ClockIcon(out, part, cx - 32, 36, 5, line, fill);
        ClockWrite(out, t, cx - t->width * 4 / 2, 94, 4, white, CLK_RGBA(0, 0, 0, 150));
        return 0.93f;
    }
    }
}
