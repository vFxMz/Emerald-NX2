/*
 * A choice asked while walking about (a script's yes/no or its list): only
 * its buttons, in a small box the video puts over the game at the right,
 * above the message box (CtrVideo_SetChoiceBox), so the character and the
 * question stay in sight. The box is the canvas's bottom right corner.
 */
#define CB_PAD 6
#define CB_GAP 4
#define CB_ROW 28
#define CB_ARROW 30

typedef struct
{
    int x, y, w, h;
    int cols, rows, bw, bh;
    bool8 cancel;
} ChoiceBox;

static ChoiceBox ChoiceLayout(const ViewState *s)
{
    ChoiceBox b = {0};
    bool8 list = s->fl.count != 0;
    int n = list ? s->fl.count : s->fm.count, text = 64;

    for (int i = 0; i < n; ++i)
    {
        int width = StrWidth(&sNormal, list ? s->fl.text[i] : s->fm.text[i]) + 24;

        if (width > text)
            text = width;
    }
    b.cancel = !list && !s->fm.yesNo && !s->fm.noCancel;
    b.cols = list ? 1 : s->fm.columns > 1 ? s->fm.columns : n <= 6 ? 1 : n <= 12 ? 2 : 3;
    b.rows = (n + b.cols - 1) / b.cols + (b.cancel ? 1 : 0);
    b.bw = min(text, (W - 2 * CB_PAD - (b.cols - 1) * CB_GAP - (list ? CB_ARROW + CB_GAP : 0)) / b.cols);
    b.bh = min(CB_ROW, (H - 2 * CB_PAD - (b.rows - 1) * CB_GAP) / b.rows);
    b.w = 2 * CB_PAD + b.cols * b.bw + (b.cols - 1) * CB_GAP + (list ? CB_ARROW + CB_GAP : 0);
    b.h = 2 * CB_PAD + b.rows * b.bh + (b.rows - 1) * CB_GAP;
    /* A list's column has its three buttons whatever the rows. */
    if (list && b.h < 2 * CB_PAD + 3 * CB_ROW + 2 * CB_GAP)
        b.h = 2 * CB_PAD + 3 * CB_ROW + 2 * CB_GAP;
    b.x = W - b.w;
    b.y = H - b.h;
    return b;
}

static void ChoiceButton(int x, int y, int w, int h, const u8 *label, Rgb colour, bool8 pressed, bool8 lit, u8 id)
{
    int oy = Plate(x, y, w, h, pressed ? sEmerald : colour,
                   pressed ? PLATE_STATE_PRESSED : lit ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);

    if (label)
        TextIn(label, x, oy, w, h, &sNormal, 'c', STYLE_WHITE, 4);
    if (id != HIT_NONE)
        AddHit(x, y, w, h, id);
}

static void DrawChoiceBox(const ViewState *s)
{
    const ChoiceBox b = ChoiceLayout(s);
    static const Rgb face = {230, 237, 245};
    const u8 *cancel = Ascii(CTR_TEXT("CANCEL", "CANCELAR", "ANNULER", "ANNULLA", "CANCELAR", "ABBRECHEN", "やめる"));
    int x = b.x + CB_PAD, y = b.y + CB_PAD;

    FillRgb(b.x, b.y, b.w, b.h, face);
    if (s->fl.count)
    {
        const struct CtrFieldListView *v = &s->fl;
        int colX = x + b.bw + CB_GAP;

        for (int i = 0; i < v->count; ++i)
        {
            int ry = y + i * (b.bh + CB_GAP);
            bool8 header = (v->header >> i) & 1;

            ChoiceButton(x, ry, b.bw, b.bh, v->text[i], header ? sGroupOff : sSlate, s->pressed == HIT_FL_ROW + i,
                         v->selected == i && !header, header ? HIT_NONE : HIT_FL_ROW + i);
        }
        for (int k = 0; k < 3; ++k)
        {
            int ry = y + k * (CB_ROW + CB_GAP);
            bool8 on = k == 2 || (k ? v->scroll + v->count < v->total : v->scroll > 0);
            u8 id = k == 2 ? HIT_FM_CANCEL : k ? HIT_FL_DOWN : HIT_FL_UP;

            ChoiceButton(colX, ry, CB_ARROW, CB_ROW, NULL, !on ? sOffGrey : k == 2 ? sCancelGrey : sSlate,
                         on && s->pressed == id, FALSE, on ? id : HIT_NONE);
            if (k == 2)
                FieldListCross(colX + CB_ARROW / 2, ry + CB_ROW / 2, PackRgb(255, 255, 255));
            else
                PadArrow(colX + CB_ARROW / 2, ry + CB_ROW / 2, k, PackRgb(255, 255, 255));
        }
    }
    else
    {
        const struct CtrFieldMenuView *v = &s->fm;
        bool8 locked = v->locked, onCancel = s->fmCancel && b.cancel && !locked;

        for (int i = 0; i < v->count; ++i)
        {
            int bx = x + (i % b.cols) * (b.bw + CB_GAP), by = y + (i / b.cols) * (b.bh + CB_GAP);
            bool8 lit = v->cursor == i && !onCancel;
            Rgb colour = locked && !lit ? sOffGrey : v->yesNo && i != 0 ? sCancelGrey : sSlate;

            ChoiceButton(bx, by, b.bw, b.bh, v->text[i], colour, !locked && s->pressed == HIT_FM_ENTRY + i, lit,
                         locked ? HIT_NONE : HIT_FM_ENTRY + i);
        }
        if (b.cancel)
            ChoiceButton(x, y + (b.rows - 1) * (b.bh + CB_GAP), b.w - 2 * CB_PAD, b.bh, cancel,
                         locked ? sOffGrey : sCancelGrey, !locked && s->pressed == HIT_FM_CANCEL, onCancel,
                         locked ? HIT_NONE : HIT_FM_CANCEL);
    }
}
