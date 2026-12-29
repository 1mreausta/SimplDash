#include "dash_common.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "stats.h"

/* Font (Barlow Condensed Bold, OFL) manustatud püsivarasse */
#ifdef DASH_FONT_C_ARRAY
/* veebisimulaator: font on C-massiivina (tools/web/build.sh genereerib) */
extern const uint8_t dash_font_ttf[];
extern const unsigned int dash_font_ttf_len;
#define font_ttf_start dash_font_ttf
#define font_ttf_end   (dash_font_ttf + dash_font_ttf_len)
#else
extern const uint8_t font_ttf_start[] asm("_binary_BarlowCondensed_Bold_ttf_start");
extern const uint8_t font_ttf_end[]   asm("_binary_BarlowCondensed_Bold_ttf_end");
#endif

static struct { int px; lv_font_t *f; } s_fonts[32];

lv_font_t *dash_font(int px)
{
    size_t i;
    for (i = 0; i < sizeof(s_fonts) / sizeof(s_fonts[0]) && s_fonts[i].f; i++) {
        if (s_fonts[i].px == px) return s_fonts[i].f;
    }
    if (i == sizeof(s_fonts) / sizeof(s_fonts[0])) {
        LV_LOG_WARN("liiga palju fondisuurusi (%d)", px);
        return s_fonts[0].f;
    }
    s_fonts[i].px = px;
    s_fonts[i].f = lv_tiny_ttf_create_data(font_ttf_start, font_ttf_end - font_ttf_start, px);
    return s_fonts[i].f;
}

lv_obj_t *dash_box(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t bg, int radius)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, bg, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_scrollable(o, false);
    lv_obj_set_clickable(o, false);
    return o;
}

lv_obj_t *dash_label(lv_obj_t *parent, int px, lv_color_t color, const char *txt)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, dash_font(px), 0);
    lv_obj_set_style_text_color(l, color, 0);
    lv_label_set_text(l, txt);
    lv_obj_set_clickable(l, false);
    return l;
}

/* Tekst on uus, kui see erineb vahemälus olevast. Mahub vahemällu → hoitakse teksti ennast.
 * Liiga pikk tekst → hoitakse selle räsi (märk 0x1F + 8 hex-numbrit), et iga muutus, ka lõpus,
 * jõuaks ekraanile, aga muutumatut teksti ei joonistataks igas kaadris uuesti. */
void dash_set_text_if(lv_obj_t *l, char *cache, size_t cap, const char *txt)
{
    size_t len = strlen(txt);
    if (len < cap) {
        if (strcmp(cache, txt) != 0) {
            memcpy(cache, txt, len + 1);
            lv_label_set_text(l, txt);
        }
        return;
    }
    /* shortcut: 32-bitine räsi – kokkulangemisel (~1 : 4 miljardit) jääb vana tekst; piisav siltide jaoks */
    uint32_t h = 2166136261u;                        /* FNV-1a */
    for (const unsigned char *c = (const unsigned char *)txt; *c; c++) h = (h ^ *c) * 16777619u;
    char tag[12];
    snprintf(tag, sizeof(tag), "\x1F%08X", (unsigned)h);
    if (cap < sizeof(tag) || strncmp(cache, tag, cap) != 0) {
        snprintf(cache, cap, "%s", tag);
        lv_label_set_text(l, txt);
    }
}

lv_obj_t *dash_value_with_unit(lv_obj_t *parent, int px, lv_color_t color, const char *unit,
                               int y_ofs, int unit_drop)
{
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(row, 6, 0);
    lv_obj_set_scrollable(row, false);
    lv_obj_set_clickable(row, false);
    lv_obj_align(row, LV_ALIGN_BOTTOM_MID, 0, y_ofs);
    lv_obj_t *val = dash_label(row, px, color, "0");
    lv_obj_t *u = dash_label(row, 17, C_DIM, unit);
    lv_obj_set_style_pad_bottom(u, unit_drop, 0);
    return val;
}

lv_obj_t *dash_bar(lv_obj_t *parent, int w, int h, bool vertical)
{
    lv_obj_t *b = lv_bar_create(parent);
    lv_obj_set_size(b, w, h);
    lv_bar_set_range(b, 0, 1000);
    lv_obj_set_style_bg_color(b, C_TRACK, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(b, C_ACCENT, LV_PART_INDICATOR);
    int r = (vertical ? w : h) / 2;
    lv_obj_set_style_radius(b, r, 0);
    lv_obj_set_style_radius(b, r, LV_PART_INDICATOR);
    lv_obj_set_style_anim_duration(b, 0, 0);
    lv_obj_set_clickable(b, false);
    return b;
}

void dash_bar_set(lv_obj_t *bar, float v, float lo, float hi)
{
    float p = (v - lo) / (hi - lo);
    p = p < 0 ? 0 : p > 1 ? 1 : p;
    int32_t pv = (int32_t)(p * 1000);
    if (lv_bar_get_value(bar) != pv) lv_bar_set_value(bar, pv, LV_ANIM_OFF);
}

int dash_delta_px(float delta, float range, int half)
{
    if (!(range > 0) || isnan(delta)) return 0;
    float f = delta / range;
    f = f < -1 ? -1 : f > 1 ? 1 : f;
    return (int)lroundf(f * half);
}

void dash_delta_bar_create(dash_delta_bar_t *b, lv_obj_t *parent, int x, int y, int w, int h)
{
    b->half = w / 2;
    b->cx = x + b->half;
    b->px = 0;
    b->shown = 0;
    b->bg = dash_box(parent, x, y, w, h, C_TRACK, h / 2);
    b->fill = dash_box(parent, x + b->half, y, 0, h, C_GREEN, 0);
    b->mid = dash_box(parent, x + b->half - 2, y - 4, 4, h + 8, C_TEXT, 1);   /* nullkriips */
    lv_obj_set_hidden(b->bg, true);
    lv_obj_set_hidden(b->fill, true);
    lv_obj_set_hidden(b->mid, true);
}

void dash_delta_bar_set(dash_delta_bar_t *b, bool ok, float delta)
{
    if (ok != b->shown) {
        lv_obj_set_hidden(b->bg, !ok);
        lv_obj_set_hidden(b->mid, !ok);
        b->shown = ok;
    }
    int px = ok ? dash_delta_px(delta, DASH_DELTA_RANGE, b->half) : 0;
    if (px == b->px) return;
    lv_obj_set_hidden(b->fill, px == 0);
    if (px != 0) {
        lv_obj_set_x(b->fill, px < 0 ? b->cx + px : b->cx);
        lv_obj_set_width(b->fill, px < 0 ? -px : px);
        lv_obj_set_style_bg_color(b->fill, px < 0 ? C_GREEN : C_RED, 0);
    }
    b->px = px;
}

void dash_gear_text(const dash_state_t *s, char *buf, size_t cap)
{
    if (!s->d.valid[SIG_GEAR]) { snprintf(buf, cap, "-"); return; }
    int g = (int)s->d.v[SIG_GEAR];
    if (g == 0) snprintf(buf, cap, "N");
    else if (g < 0) snprintf(buf, cap, "R");
    else snprintf(buf, cap, "%d", g);
}

static const dash_warning_t WARN[] = DASH_WARNINGS;

bool dash_sig_alarm(const dash_state_t *s, sig_id_t sig)
{
    for (size_t i = 0; i < sizeof(WARN) / sizeof(WARN[0]) && i < SET_MAX_WARN; i++) {
        if (WARN[i].sig == sig && s->warn[i]) return true;
    }
    return false;
}

dash_tile_t dash_units(dash_tile_t c)
{
    if (g_set.unit_temp_f && c.unit && !strcmp(c.unit, "°C")) {
        c.unit = "°F";
        const float add = c.sig == SIG_EGT_DIFF ? 0 : 32;   /* temperatuuride vahe: ainult kordaja */
        c.scale *= 1.8f;
        c.offset = c.offset * 1.8f + add;
        c.bar_min = c.bar_min * 1.8f + add;
        c.bar_max = c.bar_max * 1.8f + add;
    } else if (g_set.unit_press_psi && c.unit && !strcmp(c.unit, "bar")) {
        const float k = 14.50377f;
        c.unit = "psi";
        c.scale *= k;
        c.offset *= k;
        c.bar_min *= k;
        c.bar_max *= k;
        c.decimals = c.decimals > 1 ? 1 : 0;
    }
    return c;
}

int dash_text_w(const char *t, int px)
{
    lv_point_t sz;
    lv_text_get_size(&sz, t, dash_font(px), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return sz.x;
}

int dash_fit_px(const dash_tile_t *cfg, int px, int w)
{
    static const uint8_t SMALLER[] = { 40, 34, 30, 24, 20 };
    for (size_t k = 0;; k++) {
        int need = 0;
        for (int e = 0; e < 2; e++) {
            char t[16];
            snprintf(t, sizeof(t), "%.*f", cfg->decimals, (double)(e ? cfg->bar_max : cfg->bar_min));
            const int tw = dash_text_w(t, px);
            need = LV_MAX(need, tw);
        }
        if (need <= w || k == sizeof(SMALLER)) return px;
        px = LV_MIN(px, SMALLER[k]);
    }
}

float dash_tile_value(const dash_state_t *s, const dash_tile_t *cfg)
{
    return s->d.v[cfg->sig] * cfg->scale + cfg->offset;
}

void dash_fmt(const dash_state_t *s, const dash_tile_t *cfg, char *buf, size_t cap)
{
    if (s->d.valid[cfg->sig]) snprintf(buf, cap, "%.*f", cfg->decimals, dash_tile_value(s, cfg));
    else snprintf(buf, cap, "--");
}

/* ---------------------------------------------------------------------- */
static void tile_apply(dash_tile_obj_t *t)
{
    t->rev = tiles_rev();
    t->cfg = tiles_get(t->group, t->idx);
    lv_label_set_text(t->lbl, t->cfg.label);
    lv_label_set_text(t->unit, t->cfg.unit);
    t->alarm = -1;
    t->cold = -1;
}

void dash_tile_create(dash_tile_obj_t *t, int group, int idx, lv_obj_t *parent,
                      int x, int y, int w, int h, int val_px)
{
    memset(t, 0, sizeof(*t));
    t->group = (uint8_t)group;
    t->idx = (uint8_t)idx;
    t->panel = dash_box(parent, x, y, w, h, C_PANEL, 8);
    lv_obj_set_style_border_color(t->panel, C_LINE, 0);
    lv_obj_set_style_border_width(t->panel, 1, 0);

    t->lbl = dash_label(t->panel, 17, C_DIM, "");
    lv_obj_align(t->lbl, LV_ALIGN_TOP_LEFT, 10, 5);
    t->unit = dash_label(t->panel, 17, C_DIM, "");
    lv_obj_align(t->unit, LV_ALIGN_TOP_RIGHT, -10, 5);
    tile_apply(t);

    bool has_bar = t->cfg.bar_max > t->cfg.bar_min;
    t->val = dash_label(t->panel, val_px, C_TEXT, "--");
    lv_obj_align(t->val, LV_ALIGN_RIGHT_MID, -10, has_bar ? 2 : 10);

    if (has_bar) {
        t->bar = dash_bar(t->panel, w - 20, 5, false);
        lv_obj_align(t->bar, LV_ALIGN_BOTTOM_MID, 0, -7);
    }
}

void dash_tile_update(dash_tile_obj_t *t, const dash_state_t *s)
{
    char buf[16];
    if (t->rev != tiles_rev()) tile_apply(t);
    bool valid = s->d.valid[t->cfg.sig];
    float v = dash_tile_value(s, &t->cfg);
    dash_fmt(s, &t->cfg, buf, sizeof(buf));
    dash_set_text_if(t->val, t->last, sizeof(t->last), buf);
    if (t->bar) dash_bar_set(t->bar, valid ? v : t->cfg.bar_min, t->cfg.bar_min, t->cfg.bar_max);

    int8_t al = dash_sig_alarm(s, t->cfg.sig) && s->blink;
    if (al != t->alarm) {
        lv_obj_set_style_bg_color(t->panel, al ? C_RED : C_PANEL, 0);
        lv_obj_set_style_border_color(t->panel, al ? C_RED : C_LINE, 0);
        lv_obj_set_style_text_color(t->lbl, al ? C_TEXT : C_DIM, 0);
        lv_obj_set_style_text_color(t->unit, al ? C_TEXT : C_DIM, 0);
        t->alarm = al;
        t->cold = -1; /* värvi uuesti */
    }
    int8_t cold = t->cfg.sig == SIG_CLT && valid && s->d.v[SIG_CLT] < 60 && !al;
    if (cold != t->cold) {
        lv_obj_set_style_text_color(t->val, cold ? C_ACCENT : C_TEXT, 0);
        t->cold = cold;
    }
}

/* ---------------------------------------------------------------------- */
static const uint16_t FLAG_BITS[DASH_N_FLAGS] = { FLAG_LAUNCH, FLAG_ANTILAG, FLAG_REVLIMIT,
                                                  FLAG_KNOCK, FLAG_LOGGING };
static const char *FLAG_TXT[DASH_N_FLAGS] = { "LAUNCH", "ALS", "LIMIT", "KNOCK", "LOG" };
static const uint32_t FLAG_COL[DASH_N_FLAGS] = { 0xFFD21F, 0xFFD21F, 0xFF2D2D, 0xFF2D2D, 0x22E06B };
static const int FLAG_W[DASH_N_FLAGS] = { 64, 44, 54, 62, 44 };

void dash_flags_create(dash_flags_t *f, lv_obj_t *parent, int cx, int y)
{
    int total = 0;
    for (int i = 0; i < DASH_N_FLAGS; i++) total += FLAG_W[i] + (i ? 6 : 0);
    int x = cx - total / 2;
    for (int i = 0; i < DASH_N_FLAGS; i++) {
        lv_obj_t *b = dash_box(parent, x, y, FLAG_W[i], 26, lv_color_hex(0x11151A), 5);
        lv_obj_t *t = dash_label(b, 16, lv_color_hex(0x2B3139), FLAG_TXT[i]);
        lv_obj_center(t);
        f->box[i] = b;
        f->on[i] = 0;
        x += FLAG_W[i] + 6;
    }
}

void dash_flags_update(dash_flags_t *f, const dash_state_t *s)
{
    for (int i = 0; i < DASH_N_FLAGS; i++) {
        int8_t on = (s->d.flags & FLAG_BITS[i]) != 0 && !s->stale;
        if (on != f->on[i]) {
            lv_obj_set_style_bg_color(f->box[i], on ? lv_color_hex(FLAG_COL[i]) : lv_color_hex(0x11151A), 0);
            lv_obj_set_style_text_color(lv_obj_get_child(f->box[i], 0),
                                        on ? (FLAG_COL[i] == 0xFF2D2D ? C_TEXT : C_BG)
                                           : lv_color_hex(0x2B3139), 0);
            f->on[i] = on;
        }
    }
}

/* ---------------------------------------------------------------------- */
bool dash_need_gps(const dash_state_t *s)
{
    return s->gps_ok;
}

void dash_fmt_time(float sec, bool minutes, char *buf, size_t cap)
{
    if (sec < 0) sec = 0;
    int cs = (int)(sec * 100 + 0.5f);
    if (minutes) snprintf(buf, cap, "%d:%02d.%02d", cs / 6000, (cs / 100) % 60, cs % 100);
    else snprintf(buf, cap, "%d.%02d", cs / 100, cs % 100);
}

lv_obj_t *dash_button(lv_obj_t *parent, const char *txt, int x, int y, int w, int h, lv_event_cb_t cb, void *ud)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_remove_style_all(btn);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_bg_color(btn, C_PANEL, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(btn, C_ACCENT, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(btn, C_LINE, 0);
    lv_obj_set_style_border_width(btn, 2, 0);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_t *l = dash_label(btn, 22, C_TEXT, txt);
    lv_obj_center(l);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, ud);
    lv_obj_set_event_bubble(btn, true);   /* libistamine nupult vahetab vaadet */
    return btn;
}

lv_obj_t *dash_arc(lv_obj_t *parent, int cx, int cy, int r, int width, int rot, int sweep, lv_color_t bg, lv_color_t ind)
{
    lv_obj_t *a = lv_arc_create(parent);
    lv_obj_remove_style_all(a);
    lv_obj_set_size(a, 2 * r, 2 * r);
    lv_obj_set_pos(a, cx - r, cy - r);
    lv_arc_set_rotation(a, rot);
    lv_arc_set_bg_angles(a, 0, sweep);
    lv_arc_set_range(a, 0, 1000);
    lv_arc_set_value(a, 0);
    lv_obj_set_style_arc_width(a, width, LV_PART_MAIN);
    lv_obj_set_style_arc_color(a, bg, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(a, false, LV_PART_MAIN);
    lv_obj_set_style_arc_width(a, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(a, ind, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(a, false, LV_PART_INDICATOR);
    lv_obj_set_clickable(a, false);
    lv_obj_set_scrollable(a, false);
    return a;
}

lv_obj_t *dash_panel(lv_obj_t *parent, int x, int w, const char *title)
{
    lv_obj_t *b = dash_box(parent, x, 430, w, 156, C_PANEL, 10);
    lv_obj_set_style_border_color(b, C_LINE, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_t *t = dash_label(b, 17, C_DIM, title);
    lv_obj_set_pos(t, 14, 8);
    return b;
}

/* --- tänavarežiimi märgutuled ------------------------------------------- */
#define C_LAMP_OFF lv_color_hex(0x1A1E24)

static void lamp_draw(lv_event_t *e)
{
    lv_obj_t *o = lv_event_get_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    const int x = a.x1, y = a.y1, w = lv_area_get_width(&a), h = lv_area_get_height(&a);
    const int kind = (int)(intptr_t)lv_obj_get_user_data(o);
    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    r.bg_color = lv_obj_get_style_text_color(o, 0);
    if (kind < 2) {   /* nool: kolmnurk + vars; 0 = vasakule, 1 = paremale */
        lv_draw_triangle_dsc_t t;
        lv_draw_triangle_dsc_init(&t);
        t.color = r.bg_color;
        const int hw = h * 6 / 10, sh = h * 42 / 100;
        const int tip = kind == 0 ? x : x + w - 1, base = kind == 0 ? x + hw : x + w - 1 - hw;
        t.p[0].x = tip;  t.p[0].y = y + h / 2;
        t.p[1].x = base; t.p[1].y = y;
        t.p[2].x = base; t.p[2].y = y + h - 1;
        lv_draw_triangle(layer, &t);
        lv_area_t s = { kind == 0 ? base : x, y + (h - sh) / 2, kind == 0 ? x + w - 1 : base, y + (h - sh) / 2 + sh - 1 };
        lv_draw_rect(layer, &r, &s);
    } else {          /* kaugtuled: lamp (ümar vasakul, sirge paremal) + 4 kiirt paremale */
        const int dw = h * 8 / 10;
        lv_area_t d = { x, y, x + dw - 1, y + h - 1 };
        r.radius = LV_RADIUS_CIRCLE;
        lv_draw_rect(layer, &r, &d);
        r.radius = 0;
        d.x1 = x + dw / 2;
        lv_draw_rect(layer, &r, &d);
        const int th = h / 8 > 2 ? h / 8 : 2;
        for (int i = 0; i < 4; i++) {
            const int ry = y + h * (2 * i + 1) / 8 - th / 2;
            lv_area_t k = { x + dw + h / 8, ry, x + w - 1, ry + th - 1 };
            lv_draw_rect(layer, &r, &k);
        }
    }
}

void dash_lamps_create(dash_lamps_t *l, lv_obj_t *parent, int left_x, int right_x, int high_x, int y, int h)
{
    const int xs[3] = { left_x, right_x, high_x };
    for (int i = 0; i < 3; i++) {
        lv_obj_t *o = lv_obj_create(parent);
        lv_obj_remove_style_all(o);
        lv_obj_set_pos(o, xs[i], y);
        lv_obj_set_size(o, h * 13 / 10, h);
        lv_obj_set_user_data(o, (void *)(intptr_t)i);
        lv_obj_set_style_text_color(o, C_LAMP_OFF, 0);
        lv_obj_set_clickable(o, false);
        lv_obj_add_event_cb(o, lamp_draw, LV_EVENT_DRAW_MAIN, NULL);
        lv_obj_set_hidden(o, true);
        l->o[i] = o;
        l->on[i] = 0;
        l->col_on[i] = lv_color_hex(i == 2 ? 0x2F7BFF : 0x22E06B);
    }
    l->col_off = C_LAMP_OFF;
    l->shown = 0;
}

void dash_lamps_tint(dash_lamps_t *l, lv_color_t on, lv_color_t off)
{
    for (int i = 0; i < 3; i++) {
        l->col_on[i] = on;
        lv_obj_set_style_text_color(l->o[i], l->on[i] ? on : off, 0);
    }
    l->col_off = off;
}

void dash_lamps_update(dash_lamps_t *l, const dash_state_t *s)
{
    const int8_t show = g_set.road_mode != 0;
    if (show != l->shown) {
        for (int i = 0; i < 3; i++) lv_obj_set_hidden(l->o[i], !show);
        l->shown = show;
    }
    if (!show) return;
    for (int i = 0; i < 3; i++) {
        const int8_t on = (s->lamps >> i) & 1;
        if (on == l->on[i]) continue;
        lv_obj_set_style_text_color(l->o[i], on ? l->col_on[i] : l->col_off, 0);
        l->on[i] = on;
    }
}

void dash_fmt_odo(char *buf, size_t cap)
{
    const long km = (long)(stats_get()->odo_m / 1000);
    if (km >= 1000) snprintf(buf, cap, "%ld %03ld km", km / 1000, km % 1000);
    else snprintf(buf, cap, "%ld km", km);
}

void dash_odo_update(lv_obj_t *l, char *last, size_t cap)
{
    const bool road = g_set.road_mode != 0;
    if (lv_obj_is_hidden(l) == road) lv_obj_set_hidden(l, !road);
    if (!road) return;
    char buf[20];
    dash_fmt_odo(buf, sizeof(buf));
    dash_set_text_if(l, last, cap, buf);
}
