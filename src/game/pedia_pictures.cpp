/*
 * (port) Large pictures in the Civilopedia (docs/EXTRAS.md), as scenario
 * authors make them for the game: a folder Pictures in the scenario's folder
 * or in the game's, with GIFs named by the entry's line in RULES.TXT:
 * 00tech.gif, 01build.gif, 39wonder.gif, 00unit.gif.  One is shown at the
 * page's top right, the page's text beside and below it.  Without a picture
 * the page is the original's.
 */
#include "game.h"
#include "../platform/hd.h"

enum { MOST_W = 250, MOST_H = 205, MOST_FILE = 4 << 20, MOST_SIDE = 2048, GAP = 8 };

static RECT shown;              /* the page's picture; empty: none */

static unsigned char *read_picture(const char *dir, const char *name, int *w, int *h)
{
    unsigned char *data, *rgba = NULL;
    size_t n = 0;
    FILE *f;
    if (!*dir || __chdir((char *)dir) != 0)
        return NULL;
    f = _fopen((char *)name, (char *)"rb");
    __chdir((i8 *)&game_dirs.home);
    if (!f)
        return NULL;
    data = (unsigned char *)malloc(MOST_FILE);
    if (data)
        n = _fread(data, 1, MOST_FILE, f);
    _fclose(f);
    /* a GIF, its size looked at before it is decoded */
    if (n > 13 && n < MOST_FILE && !memcmp(data, "GIF8", 4) && (data[6] | data[7] << 8) <= MOST_SIDE &&
        (data[8] | data[9] << 8) <= MOST_SIDE)
        rgba = hd_decode_image(data, n, w, h);
    free(data);
    return rgba;
}

/* The game's colour nearest to r, g, b, of those its pictures share. */
static int nearest(const unsigned char pal[256][3], int r, int g, int b)
{
    int i, best = 10, least = 1 << 30;
    for (i = 10; i < 202; i++) {
        int dr = pal[i][0] - r, dg = pal[i][1] - g, db = pal[i][2] - b, d = 3 * dr * dr + 6 * dg * dg + db * db;
        if (d < least) {
            least = d;
            best = i;
        }
    }
    return best;
}

/* The picture of entry ID (kind: "tech", "build", "wonder", "unit"), or NULL. */
static unsigned char *load_picture(const char *kind, int id, int *w, int *h)
{
    char name[40];
    unsigned char *px;
    snprintf(name, sizeof name, "Pictures\\%02d%s.gif", id, kind);
    px = read_picture((i8 *)&net_map_lock_slots_block.scenario_dir_path, name, w, h);
    return px ? px : read_picture((i8 *)&game_dirs.home, name, w, h);
}

/* w x h made to fit most_w x most_h, never larger. */
static void fit(int w, int h, int most_w, int most_h, int *dw, int *dh)
{
    *dw = w;
    *dh = h;
    if (*dw > most_w) {
        *dh = *dh * most_w / *dw;
        *dw = most_w;
    }
    if (*dh > most_h) {
        *dw = *dw * most_h / *dh;
        *dh = most_h;
    }
}

/* PX (w x h, taken) drawn in shown. */
static void paint(PediaWindow *page, unsigned char *px, int w, int h)
{
    unsigned char pal[256][3], known[4096];
    short cache[4096];
    DibSurface *s = page;
    int dw = shown.right - shown.left, dh = shown.bottom - shown.top, x, y, i;
    for (i = 0; i < 256; i++)
        ((GamePalette *)&game_palette_block.game_palette)->get_entry(i, (i8 *)&pal[i][0], (i8 *)&pal[i][1], (i8 *)&pal[i][2]);
    memset(known, 0, sizeof known);
    for (y = 0; y < dh; y++)
        for (x = 0; x < dw; x++) {
            const unsigned char *p = px + ((size_t)(y * h / dh) * w + x * w / dw) * 4;
            int k = p[0] >> 4 << 8 | p[1] >> 4 << 4 | p[2] >> 4;
            if (p[3] < 128 || !s->in_clip(shown.left + x, shown.top + y))
                continue;
            if (!known[k]) {
                known[k] = 1;
                cache[k] = (short)nearest(pal, p[0], p[1], p[2]);
            }
            s->set_pixel(shown.left + x, shown.top + y, cache[k]);
        }
    /* HD graphics: its own colours */
    if (hd_art && hd_own_picture("pedia", px, w, h)) {
        if (hd_picture((void *)s->bits, "pedia", shown.left, shown.top, dw, dh, 0))
            hd_bits_shown((void *)s->bits, shown.left, shown.top, dw, dh);
        return;
    }
    free(px);
}

/* The picture at the top right of the page, whose area is content; the
   page's text is then written beside it.  0: there is none. */
int pedia_picture_draw(PediaWindow *page, const RECT *content, const char *kind, int id)
{
    unsigned char *px;
    int w, h, dw, dh;
    SetRect(&shown, 0, 0, 0, 0);
    if (!(px = load_picture(kind, id, &w, &h)))
        return 0;
    fit(w, h, MOST_W, MOST_H, &dw, &dh);
    if (dw < 1 || dh < 1) {
        free(px);
        return 0;
    }
    SetRect(&shown, content->right - GAP - dw, content->top + GAP, content->right - GAP, content->top + GAP + dh);
    paint(page, px, w, h);
    return 1;
}

/* An advance's page: lines of any length, so its picture is drawn after them
   (pedia_picture_place), where they leave the most room.  Until then shown
   is where it would be with no text, and pending the page's empty area. */
static struct {
    unsigned char *px, *empty;
    int w, h;
    RECT content;
} pending;

int pedia_picture_reserve(PediaWindow *page, const RECT *content, const char *kind, int id)
{
    int x, y, dw, dh, cw = content->right - content->left, ch = content->bottom - content->top;
    SetRect(&shown, 0, 0, 0, 0);
    free(pending.px);
    free(pending.empty);
    memset(&pending, 0, sizeof pending);
    if (cw < 1 || ch < 1 || !(pending.px = load_picture(kind, id, &pending.w, &pending.h)))
        return 0;
    if (!(pending.empty = (unsigned char *)malloc((size_t)cw * ch))) {
        free(pending.px);
        pending.px = NULL;
        return 0;
    }
    pending.content = *content;
    for (y = 0; y < ch; y++)
        for (x = 0; x < cw; x++)
            pending.empty[y * cw + x] = (unsigned char)page->get_pixel(content->left + x, content->top + y);
    fit(pending.w, pending.h, MOST_W, MOST_H, &dw, &dh);
    SetRect(&shown, content->right - GAP - dw, content->top + GAP, content->right - GAP, content->top + GAP + dh);
    return 1;
}

/* The largest it can be, down to a third, at the right edge clear of the
   text, as high up as that allows; none if there is no room. */
void pedia_picture_place(PediaWindow *page)
{
    const RECT *c = &pending.content;
    int cw = c->right - c->left, ch = c->bottom - c->top, x, y, k, dw, dh, *end;
    unsigned char *px = pending.px;
    if (!px)
        return;
    pending.px = NULL;
    SetRect(&shown, 0, 0, 0, 0);
    end = (int *)calloc(ch, sizeof *end);           /* where each row's text ends */
    for (y = 0; end && y < ch; y++)
        for (x = cw; x > 0 && !end[y]; x--)
            if (pending.empty[y * cw + x - 1] != (unsigned char)page->get_pixel(c->left + x - 1, c->top + y))
                end[y] = x;
    for (k = 20; end && k >= 7 && shown.right == 0; k--) {
        fit(pending.w, pending.h, MOST_W * k / 20, MOST_H * k / 20, &dw, &dh);
        if (dw < 1 || dh < 1)
            break;
        for (y = GAP; y + dh + GAP <= ch && shown.right == 0; y++) {
            int free_rows = 0;
            while (free_rows < dh && end[y + free_rows] <= cw - 2 * GAP - dw)
                free_rows++;
            if (free_rows == dh)
                SetRect(&shown, c->right - GAP - dw, c->top + y, c->right - GAP, c->top + y + dh);
            else
                y += free_rows;
        }
    }
    free(end);
    free(pending.empty);
    pending.empty = NULL;
    if (shown.right)
        paint(page, px, pending.w, pending.h);
    else
        free(px);
}

/* Where a line at y must end: at the picture beside it, or at right. */
int pedia_picture_right(int y, int right)
{
    return shown.right > shown.left && y < shown.bottom + 2 && right > shown.left - GAP ? shown.left - GAP : right;
}

/* The y below the picture. */
int pedia_picture_bottom(void)
{
    return shown.bottom + 4;
}

/* TEXT in lines from x, y, beside the picture and below it to right. */
void pedia_picture_text(PediaWindow *page, GameFont *font, const char *text, int x, int y, int right, int bottom)
{
    char line[512];
    int n = 0, fit, row = font->font_cached_height();
    while (*text && y + row <= bottom) {
        int most = pedia_picture_right(y, right) - x;
        while (*text == ' ')
            text++;
        for (n = fit = 0; n < (int)sizeof line - 1; n++) {
            line[n] = text[n];
            line[n + 1] = 0;
            if (text[n] && text[n] != ' ')
                continue;
            line[n] = 0;
            if (fit && font->text_width(line) > most)
                break;
            fit = n;
            if (!text[n])
                break;
            line[n] = ' ';
        }
        if (!fit)               /* a word longer than a line, or the end */
            fit = n;
        if (!fit)
            break;
        memcpy(line, text, fit);
        line[fit] = 0;
        page->draw_text(font, line, x, y, 5);
        text += fit;
        y += row;
    }
}
