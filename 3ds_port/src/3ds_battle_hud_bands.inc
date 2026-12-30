/* ------------------------------------------------------------------------ */
/* STILE RIQUADRI other than CLASSIC, pixel for pixel as the mockups: drawn  */
/* on a grid of 480 pixels to the screen's width (the box's `scale`), with   */
/* the box's top at row HUD_PAD of the picture, against its side of the      */
/* screen (3ds_game_full.c HealthboxesToSides).                              */
/* ------------------------------------------------------------------------ */

#include "3ds_battle_hud_font.inc"

/* STILE RIQUADRI's other values: CLASSIC HD; CLASSIC HD PLUS, the same with
 * EXP and HP numbers on a doubles player's box too; and the GBA's own box,
 * which the menu does not offer. */
#define HUD_CLASSIC_PLUS 0
#define HUD_CLASSIC_HD 3
#define HUD_CLASSIC 4

#define HUD_GRID 480
/* The picture's column at the screen's right edge, for the player's boxes. */
#define HUD_EDGE 150
#define HUD_PAD 4
#define HUD_DARK 0x20242CFFu

/*
 * A line at (x, y), or only measured (pic NULL): the columns it takes. Every
 * letter gets MINIMAL_ADVANCE, and one more where its ink would touch the
 * letter before (the N and U of MINUN).
 */
static int Text(uint32_t *pic, const uint8_t *str, int x, int y, uint32_t fg)
{
    int pen = x, inkEnd = x - 2; /* the last inked column */

    for (int g; (g = NextGlyph(&str)) >= 0; pen += MINIMAL_ADVANCE)
        for (unsigned i = 0; i < sizeof(sMinimalFont) / sizeof(sMinimalFont[0]); ++i)
            if (sMinimalFont[i].code == g)
            {
                unsigned ink = 0;
                int left = 0, right = 7;

                for (int row = 0; row < 16; ++row)
                    ink |= sMinimalFont[i].rows[row];
                if (ink)
                {
                    while (!(ink & (0x80 >> left)))
                        ++left;
                    while (!(ink & (0x80 >> right)))
                        --right;
                    if (pen + left < inkEnd + 2)
                        pen = inkEnd + 2 - left;
                    inkEnd = pen + right;
                }
                for (int row = 0; pic && row < 16; ++row)
                    for (int col = 0; col < 8; ++col)
                        if (sMinimalFont[i].rows[row] & (0x80 >> col))
                            Fill(pic, pen + col, y + row, 1, 1, fg);
                break;
            }
    return pen - x;
}

/* MINIMAL's lines have a dark edge: right, below, both, left and above. */
static int EdgedText(uint32_t *pic, const uint8_t *str, int x, int y, uint32_t fg)
{
    Text(pic, str, x + 1, y, HUD_DARK);
    Text(pic, str, x, y + 1, HUD_DARK);
    Text(pic, str, x + 1, y + 1, HUD_DARK);
    Text(pic, str, x - 1, y, HUD_DARK);
    Text(pic, str, x, y - 1, HUD_DARK);
    return Text(pic, str, x, y, fg);
}

static int TextPixels(const uint8_t *str)
{
    return Text(NULL, str, 0, 0, 0);
}

/* "PS", "ESP": the small letters. */
static void SmallText(uint32_t *pic, const char *label, int x, int y, uint32_t fg)
{
    for (; *label; ++label, x += SMALL_ADVANCE)
        for (unsigned i = 0; i < sizeof(sSmallFont) / sizeof(sSmallFont[0]); ++i)
            if (sSmallFont[i].c == *label)
                for (int row = 0; row < 16; ++row)
                    for (int col = 0; col < 8; ++col)
                        if (sSmallFont[i].rows[row] & (0x80 >> col))
                            Fill(pic, x + col, y + row, 1, 1, fg);
}

/* A bar with its dark rim and a light top row, `pixels` of `steps` full. */
static void Gauge(uint32_t *pic, int x, int y, int w, int h, int pixels, int steps, uint32_t c, uint32_t light,
                  uint32_t back)
{
    int full = w * pixels / steps;

    if (!full && pixels)
        full = 1;
    if (full > w)
        full = w;
    Fill(pic, x - 1, y - 1, w + 2, h + 2, HUD_DARK);
    Fill(pic, x, y, w, h, back);
    Fill(pic, x, y, full, h, c);
    Fill(pic, x, y, full, 1, light);
}

static void Ground(uint32_t *pic, const uint8_t *runs, unsigned size)
{
    static const uint32_t palette[4] = {0, 0x243428FFu, 0xFCFADCFFu, 0x486040FFu};
    int at = 0;

    for (unsigned i = 0; i + 1 < size; i += 2)
        for (int n = 0; n < runs[i]; ++n, ++at)
            if (runs[i + 1])
                Fill(pic, at % CTR_HUD_W, at / CTR_HUD_W, 1, 1, palette[runs[i + 1]]);
}

static void Pill(uint32_t *pic, int status, int px, int py)
{
    Blit(pic, &sArt[ART_PILL + status - 1], px, py);
    BlitLabelCentred(pic, &sPills[status - 1], px + 10 * ZOOM, py + 4 * ZOOM, 0xFFFFF6FF, 0xF0ECD6FF);
}

static void ComposeBand(int index, uint32_t *pic, bool numbers, int style)
{
    static const uint32_t hpFill[3] = {0x40D070FFu, 0xF8C030FFu, 0xF04848FFu};
    static const uint32_t hpLight[3] = {0x7CFFACFFu, 0xFFFC6CFFu, 0xFF8484FFu};
    const Slot *slot = &sSlots[index];
    const bool player = slot->kind == CTR_HUD_SINGLE_PLAYER || slot->kind == CTR_HUD_DOUBLE_PLAYER
                     || slot->kind == CTR_HUD_SAFARI;
    const bool tall = slot->kind == CTR_HUD_SINGLE_PLAYER, minimal = style == HUD_MINIMAL;
    /* A player's box in a double battle: the singles one's contents, closer
     * together, as there are two of them one above the other. */
    const bool pair = slot->kind == CTR_HUD_DOUBLE_PLAYER;
    const bool status = slot->status != CTR_HUD_STATUS_NONE && slot->status <= CTR_HUD_STATUS_BRN;
    const int colour = slot->hpColour > 2 ? 0 : slot->hpColour;
    /* The box's height, its left column in the picture, the line of its name
     * and the column its right-hand texts end on. */
    const int h = tall ? (minimal ? 44 : 46) : pair ? (minimal ? 36 : 37) : (minimal ? 30 : 32), y = HUD_PAD;
    const int x = minimal ? (player ? 15 : 5) : 5;
    const int tx = minimal ? x + 4 : player ? x + 18 : 8;
    const int right = minimal ? x + 128 : player ? 143 : 138;
    const int line = minimal ? y : pair ? y + 2 : y + 3;
    const uint32_t ink = minimal ? 0xFFFFFFFFu : 0x424242FFu;
    int (*const write)(uint32_t *, const uint8_t *, int, int, uint32_t) = minimal ? EdgedText : Text;
    uint8_t text[24], *p;

    if (minimal)
        for (int i = 0; i < HUD_EDGE; ++i)
            Fill(pic, player ? HUD_EDGE - 1 - i : i, y - 2, 1, h + 3,
                 (uint32_t)(150 * (HUD_EDGE - i) / HUD_EDGE));
    else if (tall)
        Ground(pic, sGroundPlayerTall, sizeof(sGroundPlayerTall));
    else if (!player)
        Ground(pic, sGroundOpponent, sizeof(sGroundOpponent));
    else if (pair)
        Ground(pic, sGroundPlayerDouble, sizeof(sGroundPlayerDouble));
    else
        Ground(pic, sGroundPlayerNumbers, sizeof(sGroundPlayerNumbers));

    if (slot->kind == CTR_HUD_SAFARI)
    {
        write(pic, gText_SafariBalls, tx, line, ink);
        p = (uint8_t *)StringCopy(text, gText_SafariBallLeft);
        Digits(p, slot->safariBalls);
        write(pic, text, right - TextPixels(text), line + 15, ink);
        return;
    }

    write(pic, slot->name, tx, line, ink);
    {
        const int after = tx + 2 + TextPixels(slot->name);

        text[0] = slot->gender == 0 ? CHAR_MALE : CHAR_FEMALE;
        text[1] = EOS;
        if (slot->gender < 2)
            write(pic, text, after, line, slot->gender == 0 ? 0x2896E6FFu : 0xEC5A82FFu);
        if (slot->ball && !status)
            Blit(pic, &sArt[ART_BALL], after + 9, line + 2);
    }
    /* "L." and the level (CHAR_L, CHAR_PERIOD). */
    text[0] = 0xC6;
    text[1] = 0xAD;
    Digits(text + 2, slot->level);
    write(pic, text, right - TextPixels(text), line, minimal ? 0xFFE060FFu : ink);

    if (numbers && !pair)
    {
        /* The doubles' HP numbers, in place of the bar. */
        p = Digits(text, slot->hp);
        *p++ = CHAR_SLASH;
        Digits(p, slot->maxHp);
        write(pic, text, right - TextPixels(text), y + (minimal ? 13 : 16), ink);
    }
    else if (minimal)
        Gauge(pic, x + 5, y + 17, 122, 4, slot->hpPixels, 48, hpFill[colour], hpLight[colour], 0x3E4650FFu);
    else
    {
        const int bar = pair ? y + 17 : y + 20;

        SmallText(pic, CTR_TEXT("HP", "PS", "PV", "PS", "PS", "KP", "HP"), tx + 9, bar + 2 - SMALL_MIDDLE, 0xFFA860FFu);
        Gauge(pic, tx + 25, bar, right - tx - 27, 4, slot->hpPixels, 48, hpFill[colour], hpLight[colour],
              0xE6E8DCFFu);
    }
    /* Not in the mockups: a status pill, over the "PS" badge's place (MINIMAL:
     * under the bar, at its left end). */
    if (status)
    {
        if (minimal)
            Pill(pic, slot->status, x + 4, y + (tall ? 30 : 22));
        else
            Pill(pic, slot->status, tx - 6, y + (pair ? 14 : 17));
    }
    if (pair)
    {
        /* One line: the EXP bar, the HP numbers. */
        p = Digits(text, slot->hp);
        *p++ = CHAR_SLASH;
        Digits(p, slot->maxHp);
        write(pic, text, right - TextPixels(text), y + (minimal ? 22 : 23), ink);
        if (minimal)
        {
            const int from = status ? x + 38 : x + 5;

            Gauge(pic, from, y + 28, x + 68 - from, 2, slot->expPixels, 64, 0x48ACF8FFu, 0x84E8FFFFu, 0x3E4650FFu);
        }
        else
        {
            SmallText(pic, CTR_TEXT("EXP", "EXP", "EXP", "ESP", "EXP", "EP", "EXP"), tx, y + 24, 0xC89600FFu);
            Gauge(pic, tx + 22, y + 28, 42, 3, slot->expPixels, 64, 0x40C8F8FFu, 0x7CFFFFFFu, 0x3E4650FFu);
        }
    }
    if (tall)
    {
        p = Digits(text, slot->hp);
        *p++ = CHAR_SLASH;
        Digits(p, slot->maxHp);
        write(pic, text, right - TextPixels(text), y + (minimal ? 30 : 29), ink);
        if (minimal)
            Gauge(pic, x + 45, y + 25, 82, 2, slot->expPixels, 64, 0x48ACF8FFu, 0x84E8FFFFu, 0x3E4650FFu);
        else
        {
            SmallText(pic, CTR_TEXT("EXP", "EXP", "EXP", "ESP", "EXP", "EP", "EXP"), tx, y + 31, 0xC89600FFu);
            Gauge(pic, tx + 22, y + 35, 46, 3, slot->expPixels, 64, 0x40C8F8FFu, 0x7CFFFFFFu, 0x3E4650FFu);
        }
    }
}
