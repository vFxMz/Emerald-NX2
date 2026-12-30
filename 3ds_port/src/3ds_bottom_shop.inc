/* The mart's BUY screen, drawn here from shop.c's view (CtrShop_GetView): the
 * whole screen, on orange, no header buttons and no dock. The game keeps the
 * buttons; a tap presses them. */

#define SHOP_LIST_X 112
#define SHOP_LIST_Y 40
#define SHOP_LIST_W 192
#define SHOP_ROW_H 14
#define SHOP_FOOT_Y 190
#define SHOP_FOOT_H 46

static const Rgb sShopOrange = {216, 112, 40};

static void ShopBackdrop(void)
{
    for (int y = sOY ? -sOY : 0; y < H - sOY; ++y)
    {
        int t = y < 0 ? 0 : y, k = (y & 3) < 2 ? 4 : 0;
        Rgb c = {240 - t / 10 - k, 188 - t / 6 - k, 148 - t / 6 - k};
        FillRgb(0, y, W, 1, c);
    }
}

/* A disc, for the chosen item's circle. */
static void ShopDisc(int cx, int cy, int r, Rgb c)
{
    for (int dy = -r; dy <= r; ++dy)
    {
        int dx = r;

        while (dx * dx + dy * dy > r * r)
            --dx;
        FillRgb(cx - dx, cy + dy, 2 * dx + 1, 1, c);
    }
}

/* One pixel (a palette index, 0 clear) of an item's 24x24 icon; clear past its edge. */
static u8 ShopIconPx(int slot, int x, int y)
{
    int tile;
    u8 b;

    if (x < 0 || y < 0 || x >= 24 || y >= 24)
        return 0;
    tile = (y / 8) * 3 + x / 8;
    b = sItemIcons[slot].tiles[tile * 32 + (y % 8) * 4 + (x % 8) / 2];
    return x & 1 ? b >> 4 : b & 15;
}

/* The market's awning: red and cream stripes, a scalloped hem. */
static void ShopAwning(void)
{
    static const Rgb red = {200, 52, 40}, cream = {252, 242, 228};
    const int top = sOY ? -sOY : 0;

    for (int i = 0; i * 20 < W; ++i)
    {
        Rgb c = i & 1 ? cream : red;

        FillRgb(i * 20, top, 20, 18 - top, c);
        ShopDisc(i * 20 + 10, 18, 10, c);
    }
}

/* A pill, 11 high, for a price or the money. */
static void ShopPill(int x, int y, int w, Rgb c)
{
    ShopDisc(x + 5, y + 5, 5, c);
    ShopDisc(x + w - 6, y + 5, 5, c);
    FillRgb(x + 5, y, w - 10, 11, c);
}

/* A small white triangle pointing right, the chosen row's mark. */
static void ShopMark(int x, int y)
{
    static const Rgb white = {255, 255, 255};

    for (int i = 0; i < 5; ++i)
        FillRgb(x + i, y + i, 1, 9 - 2 * i, white);
}

/* An item's 24x24 icon at twice its size, the game's own pixels. */
static void ShopIcon2x(u16 item, int x, int y)
{
    int slot = ItemIcon(item);

    if (slot < 0)
        return;
    for (int py = 0; py < 24; ++py)
        for (int px = 0; px < 24; ++px)
        {
            u8 v = ShopIconPx(slot, px, py);

            if (v)
                FillRect(x + 2 * px, y + 2 * py, 2, 2, sItemIcons[slot].pal.c[v]);
        }
}

/* The currency sign and a number. */
static const u8 *ShopMoney(u32 value)
{
    static u8 text[12];

    text[0] = CHAR_CURRENCY;
    ConvertIntToDecimalStringN(text + 1, value, STR_CONV_MODE_LEFT_ALIGN, 6);
    return text;
}

/* "x" and a number, at least `digits` long. */
static const u8 *ShopTimes(u16 value, int digits)
{
    static u8 text[8];

    text[0] = CHAR_MULT_SIGN;
    ConvertIntToDecimalStringN(text + 1, value, digits ? STR_CONV_MODE_LEADING_ZEROS : STR_CONV_MODE_LEFT_ALIGN,
                               digits ? digits : 3);
    return text;
}

/* "AFTER" and the money left once the purchase is paid. */
static const u8 *ShopAfter(u32 value)
{
    static u8 text[28];

    StringCopy(text, Ascii(CTR_TEXT("AFTER ", "QUEDA ", "RESTE ", "DOPO ", "SOBRA ", "DANACH ", "のこり ")));
    StringAppend(text, ShopMoney(value));
    return text;
}

static void ShopButton(const ViewState *s, int x, int w, int y, int h, const u8 *label, Rgb colour, bool8 ringed, u8 id)
{
    bool8 pressed = s->pressed == id;
    int oy = Plate(x, y, w, h, colour,
                   pressed ? PLATE_STATE_PRESSED : ringed ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);

    TextIn(label, x, oy, w, h, &sNormal, 'c', STYLE_WHITE, 3);
    AddHit(x, y, w, h, id);
}

#ifdef PLATFORM_SWITCH
/* The A and B badges of the quantity's two buttons, in the style of the
 * Pokedex's SEARCH badge (sMinusPal). */
static const u8 sArtBadgeA[128] = {
    0x00, 0xBB, 0xBB, 0xBB, 0xB0, 0xCB, 0xCC, 0xCC, 0xBB, 0xCC, 0xDC, 0xDD, 0xCB, 0xCC, 0xCD, 0xCC,
    0xCB, 0xCC, 0xCD, 0xCC, 0xCB, 0xCC, 0xDD, 0xDD, 0xCB, 0xCC, 0xCD, 0xCC, 0xCB, 0xCC, 0xCD, 0xCC,
    0xBB, 0x0B, 0x00, 0x00, 0xCC, 0xBB, 0x00, 0x00, 0xCC, 0xBC, 0x0B, 0x00, 0xCD, 0xCC, 0x0B, 0x00,
    0xCD, 0xCC, 0x0B, 0x00, 0xCD, 0xCC, 0x0B, 0x00, 0xCD, 0xCC, 0x0B, 0x00, 0xCD, 0xCC, 0x0B, 0x00,
    0xBB, 0xCC, 0xCD, 0xCC, 0xB0, 0xCB, 0xCC, 0xCC, 0x00, 0xBB, 0xBB, 0xBB, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xCD, 0xBC, 0x0B, 0x00, 0xCC, 0xBB, 0x00, 0x00, 0xBB, 0x0B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const u8 sArtBadgeB[128] = {
    0x00, 0xBB, 0xBB, 0xBB, 0xB0, 0xCB, 0xCC, 0xCC, 0xBB, 0xCC, 0xDD, 0xDD, 0xCB, 0xCC, 0xCD, 0xCC,
    0xCB, 0xCC, 0xCD, 0xCC, 0xCB, 0xCC, 0xDD, 0xDD, 0xCB, 0xCC, 0xCD, 0xCC, 0xCB, 0xCC, 0xCD, 0xCC,
    0xBB, 0x0B, 0x00, 0x00, 0xCC, 0xBB, 0x00, 0x00, 0xCC, 0xBC, 0x0B, 0x00, 0xCD, 0xCC, 0x0B, 0x00,
    0xCD, 0xCC, 0x0B, 0x00, 0xCC, 0xCC, 0x0B, 0x00, 0xCD, 0xCC, 0x0B, 0x00, 0xCD, 0xCC, 0x0B, 0x00,
    0xBB, 0xCC, 0xDD, 0xDD, 0xB0, 0xCB, 0xCC, 0xCC, 0x00, 0xBB, 0xBB, 0xBB, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xCC, 0xBC, 0x0B, 0x00, 0xCC, 0xBB, 0x00, 0x00, 0xBB, 0x0B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
#endif

/* A triangle pointing left (dir -1) or right. */
static void ShopArrow(int x, int y, int dir)
{
    for (int i = 0; i < 6; ++i)
        FillRgb(dir < 0 ? x + i : x + 5 - i, y + 5 - i, 1, 2 * i + 1, sShopOrange);
}

static void DrawShopList(const ViewState *s)
{
    const struct CtrShopView *v = &s->sh;
    const int x = SHOP_LIST_X, w = SHOP_LIST_W, h = CTR_SHOP_ROWS * SHOP_ROW_H + 6;

    FlatPlate(x, SHOP_LIST_Y, w, h);
    for (int i = 0; i < v->numRows; ++i)
    {
        int ry = SHOP_LIST_Y + 3 + i * SHOP_ROW_H, oy = ry;
        bool8 chosen = i == v->cursor;
        u8 style = chosen ? STYLE_WHITE : STYLE_INK;

        if (chosen)
            oy = PlateEx(x + 4, ry, w - 8, SHOP_ROW_H, sShopOrange, PLATE_STATE_NORMAL, 0, 30, 3, 0);
        else if (i & 1)
            FillRect(x + 4, ry, w - 8, SHOP_ROW_H, PackRgb(sOddRow.r, sOddRow.g, sOddRow.b));
        oy -= 2;
        if (chosen)
            ShopMark(x + 9, ry + 3);
        TextIn(v->names[i], x + (chosen ? 18 : 4), oy, w - 60 - (chosen ? 14 : 0), SHOP_ROW_H, &sSmall, 'l', style, 6);
        if (v->items[i] != ITEM_NONE)
        {
            static const Rgb pillLight = {246, 208, 160}, pillDark = {150, 64, 14};

            ShopPill(x + w - 56, ry + 2, 50, chosen ? pillDark : pillLight);
            TextIn(ShopMoney(v->prices[i]), x + w - 56, oy, 50, SHOP_ROW_H, &sSmall, 'r', style, 4);
        }
        if (v->state == CTR_SHOP_VIEW_LIST)
            AddHit(x + 4, ry, w - 8, SHOP_ROW_H, HIT_ROW + i);
    }
    Plate(x + w + 2, SHOP_LIST_Y, 10, h, sGroupOff, PLATE_STATE_NORMAL);
    if (v->total > v->numRows)
    {
        int th = h * v->numRows / v->total, room;

        if (th < 18)
            th = 18;
        room = h - th;
        Plate(x + w + 2, SHOP_LIST_Y + room * v->scroll / (v->total - v->numRows), 10, th, sShopOrange,
              PLATE_STATE_NORMAL);
    }
}

static void DrawShopFoot(const ViewState *s)
{
    const struct CtrShopView *v = &s->sh;
    int oy = PlateEx(AREA_X, SHOP_FOOT_Y, AREA_W, SHOP_FOOT_H, sCreamPlate, PLATE_STATE_NORMAL, 0, 25, 4, 0);
    int by = SHOP_FOOT_Y + 20;

    if (v->state == CTR_SHOP_VIEW_QUANTITY)
    {
        /* The item's row is the cursor's. */
        TextIn(v->names[v->cursor], AREA_X + 6, oy + 3, 112, 16, &sNormal, 'l', STYLE_INK, 4);
        TextIn(ShopAfter(v->money > v->cost ? v->money - v->cost : 0), AREA_X + 120, oy + 3, 190, 16, &sSmall, 'r',
               STYLE_GRAY, 4);
        ShopArrow(AREA_X + 16, oy + 25, -1);
        TextIn(ShopTimes(v->count, 2), AREA_X + 26, oy + 23, 36, 16, &sNormal, 'c', STYLE_INK, 2);
        ShopArrow(AREA_X + 68, oy + 25, 1);
        TextIn(ShopMoney(v->cost), AREA_X + 90, oy + 23, 60, 16, &sNormal, 'r', STYLE_INK, 2);
        AddHit(AREA_X + 6, oy + 20, 26, 22, HIT_ACTION);
        AddHit(AREA_X + 60, oy + 20, 26, 22, HIT_ACTION + 1);
        ShopButton(s, AREA_X + 170, 62, by + 2, 20,
                   Ascii(CTR_TEXT("BUY", "COMPRAR", "ACHETER", "COMPRA", "COMPRAR", "KAUFEN", "かう")), sShopOrange,
                   TRUE, HIT_ACTION + 2);
        ShopButton(s, AREA_X + 242, 62, by + 2, 20,
                   Ascii(CTR_TEXT("CANCEL", "CANCELAR", "ANNULER", "ANNULLA", "CANCELAR", "ZURÜCK", "やめる")),
                   sCancelGrey, FALSE, HIT_ACTION + 3);
#ifdef PLATFORM_SWITCH
        /* The quantity's arrows take the d-pad: A buys, B cancels. */
        DrawSprite(sArtBadgeA, 2, 2, AREA_X + 164, by - 1, sMinusPal.c);
        DrawSprite(sArtBadgeB, 2, 2, AREA_X + 236, by - 1, sMinusPal.c);
#endif
    }
    else if (v->state == CTR_SHOP_VIEW_YESNO)
    {
        TextLines(v->msg, AREA_X + 6, oy + 3, 210, 13, 3, &sSmall, STYLE_INK, TRUE);
        ShopButton(s, AREA_X + 222, 40, SHOP_FOOT_Y + (SHOP_FOOT_H - 20) / 2, 20, gText_Yes, sShopOrange, !s->yesNoPos, HIT_ACTION + 4);
        ShopButton(s, AREA_X + 266, 40, SHOP_FOOT_Y + (SHOP_FOOT_H - 20) / 2, 20, gText_No, sCancelGrey, s->yesNoPos, HIT_ACTION + 5);
    }
    else if (v->state == CTR_SHOP_VIEW_MESSAGE)
    {
        TextLines(v->msg, AREA_X + 8, oy + 3, AREA_W - 16, 13, 3, &sNormal, STYLE_INK, TRUE);
        AddHit(AREA_X, SHOP_FOOT_Y, AREA_W, SHOP_FOOT_H, HIT_ACTION + 2);
    }
    else
    {
        u16 item = v->item != ITEM_NONE ? v->item : ITEM_LIST_END;

        static const Rgb iconBox = {255, 226, 196};

        Plate(AREA_X + 8, oy + 7, 32, 32, iconBox, PLATE_STATE_NORMAL);
        DrawItemIcon(item, AREA_X + 12, oy + 11);
        TextLines(v->desc, AREA_X + 46, oy + 3, AREA_W - 54, 13, 3, &sNormal, STYLE_INK, TRUE);
    }
}

static void DrawShop(const ViewState *s)
{
    static const Rgb brown = {70, 36, 14}, gold = {244, 196, 60}, goldEdge = {170, 120, 20}, glass = {255, 252, 244};
    const struct CtrShopView *v = &s->sh;
    int oy;

    ShopBackdrop();
    ShopAwning();
    /* The sign, and the money in a pill with its coin. */
    oy = Plate(8, 3, 84, 17, sLight, PLATE_STATE_NORMAL);
    TextIn(Ascii("MARKET"), 8, oy, 84, 17, &sNormal, 'c', STYLE_INK, 3);
    oy = Plate(206, 3, 108, 17, brown, PLATE_STATE_NORMAL);
    ShopDisc(216, 11, 5, goldEdge);
    ShopDisc(216, 11, 4, gold);
    TextIn(ShopMoney(v->money), 224, oy, 86, 17, &sNormal, 'r', STYLE_WHITE, 5);

    /* The chosen item in a showcase, its name and how many the bag has. */
    FlatPlate(6, 40, 100, 146);
    FillRgb(12, 46, 88, 76, glass);
    ShopIcon2x(v->item != ITEM_NONE ? v->item : ITEM_LIST_END, 56 - 24, 46 + (76 - 48) / 2);
    oy = Plate(12, 128, 88, 52, sShopOrange, PLATE_STATE_NORMAL);
    if (v->item != ITEM_NONE)
    {
        TextIn(v->names[v->cursor], 12, oy + 4, 88, 18, &sSmall, 'c', STYLE_WHITE, 3);
        TextIn(Ascii(CTR_TEXT("IN BAG", "EN MOCHILA", "DANS SAC", "NELLO ZAINO", "NA MOCHILA", "IM BEUTEL",
                              "もっている")), 16, oy + 28, 60, 14, &sSmall, 'l', STYLE_WHITE, 3);
        TextIn(ShopTimes(v->owned, 0), 64, oy + 28, 32, 14, &sSmall, 'r', STYLE_WHITE, 3);
    }
    DrawShopList(s);
    DrawShopFoot(s);
}

static int sShopDragged; /* rows this touch has scrolled */

/* A finger dragged from the list scrolls it, a row for each row's height. */
static void ShopDrag(const ViewState *s, int startX, int startY, int y)
{
    int top = SHOP_LIST_Y + CTR_BOTTOM_EXTRA / 2, total;

    if (s->sh.state != CTR_SHOP_VIEW_LIST || startX < SHOP_LIST_X || startX >= SHOP_LIST_X + SHOP_LIST_W + 12
     || startY < top || startY >= top + CTR_SHOP_ROWS * SHOP_ROW_H + 6)
        return;
    total = (startY - y) / SHOP_ROW_H;
    if (total != sShopDragged)
    {
        CtrShop_ScrollRows(total - sShopDragged);
        sShopDragged = total;
    }
}

/* A tap: the button the game's own screen takes. */
static void ShopTap(const ViewState *s, u8 id)
{
    if (id >= HIT_ROW && id < HIT_ROW + CTR_SHOP_ROWS)
        CtrShop_SelectRow(s->sh.scroll + id - HIT_ROW);
    else if (id == HIT_ACTION)
        PressOnce(DPAD_DOWN);
    else if (id == HIT_ACTION + 1)
        PressOnce(DPAD_UP);
    else if (id == HIT_ACTION + 2)
        PressOnce(A_BUTTON);
    else if (id == HIT_ACTION + 3 || id == HIT_ACTION + 5)
        PressOnce(B_BUTTON);
    else if (id == HIT_ACTION + 4)
        PressOnce(s->yesNoPos ? DPAD_UP : A_BUTTON);
}
