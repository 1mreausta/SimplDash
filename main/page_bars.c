/* TULBAD: kuus näidikukaarti püsttulbaga – ühe pilguga näeb väärtust, varu hoiatuse piirini ja sõidu tippe.
 *   Tulp: skaala vasakul, täide nullpunktist (ülerõhk 0-st, AFR stöhhiomeetrilisest) väärtuseni, valge joon = väärtus.
 *   Punane ala = hoiatuse piir (SEADED; õlirõhul liigub pööretega). Nooled paremal = sõidu min (hall) ja max (valge).
 *   Üleval pöörete riba alade ja skaalaga, selle all pöörded, käik, kiirus ja neli kõrvalnäitu; all olekulipud. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "alarms.h"
#include "dash_common.h"

#define N_COL  6
#define N_MINI 4

/* pöörete riba (objekti sees: raam 0..RPM_H, all kriipsud ja numbrid) */
#define RPM_X   16
#define RPM_Y   12
#define RPM_W   (W - 2 * RPM_X)
#define RPM_H   40
#define RPM_PAD 4
#define RPM_IN  (RPM_W - 2 * RPM_PAD)
/* kaardid */
#define CARD_Y  176
#define CARD_W  157
#define CARD_H  376
#define CARD_DX 167
/* tulp (kaardi sees oleva objekti koordinaatides) */
#define G_Y     104      /* objekti ülaserv kaardil */
#define G_H     214
#define G_PAD   12       /* ruum äärmistele skaala numbritele */
#define BAR_X   62
#define BAR_W   50
#define BAR_H   (G_H - 2 * G_PAD)
#define MARK_X  (BAR_X + BAR_W + 5)

#define PEAK_DELAY_US 5000000   /* käivitamise hetke (õlirõhk veel 0) tippudesse ei loeta */

#define C_FRAME  lv_color_hex(0x2A313B)
#define C_MINOR  lv_color_hex(0x56616E)
#define C_WELL   lv_color_hex(0x15191F)
#define C_ZONE_R lv_color_hex(0x4A0E0E)
#define C_ZONE_Y lv_color_hex(0x3A3108)

typedef struct {
    dash_tile_t cfg;
    lv_obj_t   *card, *lbl, *unit, *val, *gauge, *lo, *hi;
    char        t_val[16], t_lo[16], t_hi[16];
    int8_t      state;                /* 0 korras, 1 külm (vesi), 2 hoiatus, 3 andmed puuduvad */
    lv_color_t  col;
    float       step;
    int         minor, dec;
    int         y0, y, y_min, y_max;  /* nullpunkt, väärtus, tipud (pikslid; -1 = pole) */
    int         z_lo, z_hi;           /* punase ala piirid: alla z_lo ja üles z_hi (-1 = pole) */
} col_t;

static struct {
    lv_obj_t    *rpm_bar, *rpm, *gear, *gear_box, *speed, *mval[N_MINI], *mlbl[N_MINI], *odo;
    uint32_t     rev;      /* näitude valik (tiles_rev) */
    col_t        c[N_COL];
    dash_tile_t  mini[N_MINI];
    dash_flags_t flags;
    dash_lamps_t lamps;
    int8_t       rpm_col, mhot[N_MINI];
    int          rpm_px, start_px, limit_px;
    char         t_rpm[8], t_gear[4], t_speed[8], t_mini[N_MINI][16], t_odo[20];
} p;

/* sõidu tipud (SI ühikutes), loetakse ka siis, kui vaade pole avatud */
static struct { float lo, hi; bool have; } s_peak[N_COL];
static int64_t s_run_us;

void bars_reset_peaks(void)
{
    for (int i = 0; i < N_COL; i++) s_peak[i].have = false;
}

float dash_nice_step(float range, int max_steps, int *minor)
{
    static const float LEAD[] = { 1, 2, 2.5f, 5 };
    static const int8_t MINOR[] = { 5, 4, 5, 5 };
    float dec = powf(10, floorf(log10f(range / max_steps)));
    for (;; dec *= 10)
        for (int i = 0; i < 4; i++)
            if (range / (dec * LEAD[i]) <= max_steps + 1e-3f) { *minor = MINOR[i]; return dec * LEAD[i]; }
}

/* väärtus -> y objekti sees */
static int y_of(const col_t *c, float v)
{
    float f = (v - c->cfg.bar_min) / (c->cfg.bar_max - c->cfg.bar_min);
    f = f < 0 ? 0 : f > 1 ? 1 : f;
    return G_PAD + (int)lroundf((1 - f) * (BAR_H - 1));
}

static void rect(lv_layer_t *layer, int x1, int y1, int x2, int y2, lv_color_t col)
{
    if (x2 < x1 || y2 < y1) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = col;
    lv_area_t a = { x1, y1, x2, y2 };
    lv_draw_rect(layer, &d, &a);
}

static void grad(lv_layer_t *layer, int x1, int y1, int x2, int y2, lv_color_t c1, lv_color_t c2, lv_grad_dir_t dir)
{
    if (x2 < x1 || y2 < y1) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = c1;
    d.bg_grad.dir = dir;
    d.bg_grad.stops_count = 2;
    d.bg_grad.stops[0] = (lv_grad_stop_t){ .color = c1, .opa = LV_OPA_COVER, .frac = 0 };
    d.bg_grad.stops[1] = (lv_grad_stop_t){ .color = c2, .opa = LV_OPA_COVER, .frac = 255 };
    lv_area_t a = { x1, y1, x2, y2 };
    lv_draw_rect(layer, &d, &a);
}

static void frame(lv_layer_t *layer, int x1, int y1, int x2, int y2)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = C_BG;
    d.border_color = C_FRAME;
    d.border_width = 1;
    d.radius = 5;
    lv_area_t a = { x1, y1, x2, y2 };
    lv_draw_rect(layer, &d, &a);
}

/* täite värv kaugusel d nullpunktist (span = pikim võimalik täide) – sõltub asukohast, mitte väärtusest */
static lv_color_t shade(lv_color_t col, int d, int span)
{
    return lv_color_mix(col, C_BG, (uint8_t)(120 + 135 * LV_MIN(d, span) / LV_MAX(span, 1)));
}

static void marker(lv_layer_t *layer, int x, int y, lv_color_t col)
{
    lv_draw_triangle_dsc_t t;
    lv_draw_triangle_dsc_init(&t);
    t.color = col;
    t.p[0] = (lv_point_precise_t){ x, y };
    t.p[1] = (lv_point_precise_t){ x + 11, y - 7 };
    t.p[2] = (lv_point_precise_t){ x + 11, y + 7 };
    lv_draw_triangle(layer, &t);
}

static void gauge_draw(lv_event_t *e)
{
    const col_t *c = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t o;
    lv_obj_get_coords(lv_event_get_target_obj(e), &o);
    const int ox = o.x1, oy = o.y1, x1 = ox + BAR_X, x2 = x1 + BAR_W - 1;
    const int top = oy + G_PAD, bot = top + BAR_H - 1;

    frame(layer, x1 - 4, top - 4, x2 + 4, bot + 4);
    rect(layer, x1, top, x2, bot, C_WELL);
    if (c->z_hi >= 0) rect(layer, x1, top, x2, oy + c->z_hi, C_ZONE_R);
    if (c->z_lo >= 0) rect(layer, x1, oy + c->z_lo, x2, bot, C_ZONE_R);

    /* skaala: suured jaotused numbriga, väikesed vahel; tulba sees õrnad jooned */
    lv_draw_label_dsc_t t;
    lv_draw_label_dsc_init(&t);
    t.font = dash_font(20);
    t.align = LV_TEXT_ALIGN_RIGHT;
    t.text_local = 1;
    const float sub = c->step / c->minor;
    const int k0 = (int)ceilf(c->cfg.bar_min / sub - 1e-3f), k1 = (int)floorf(c->cfg.bar_max / sub + 1e-3f);
    for (int k = k0; k <= k1; k++) {
        const bool maj = k % c->minor == 0;
        const int y = y_of(c, k * sub);
        const bool red = (c->z_hi >= 0 && y <= c->z_hi) || (c->z_lo >= 0 && y >= c->z_lo);
        rect(layer, x1 - (maj ? 16 : 11), oy + y - (maj ? 1 : 0), x1 - 7, oy + y, red ? C_RED : maj ? C_TEXT : C_MINOR);
        if (!maj) continue;
        rect(layer, x1, oy + y, x2, oy + y, C_FRAME);
        char buf[12];
        snprintf(buf, sizeof(buf), "%.*f", c->dec, (double)(k * sub) + 0.0);
        t.text = buf;
        t.color = red ? C_RED : C_DIM;
        lv_area_t a = { ox, oy + y - 12, x1 - 21, oy + y + 12 };
        lv_draw_label(layer, &t, &a);
    }

    /* täide nullpunktist väärtuseni */
    if (c->y >= 0) {
        const int span = LV_MAX(c->y0 - G_PAD, G_PAD + BAR_H - 1 - c->y0), len = LV_ABS(c->y - c->y0);
        const lv_color_t near = shade(c->col, 0, span), far = shade(c->col, len, span);
        if (c->y <= c->y0) grad(layer, x1, oy + c->y, x2, oy + c->y0, far, near, LV_GRAD_DIR_VER);
        else grad(layer, x1, oy + c->y0, x2, oy + c->y, near, far, LV_GRAD_DIR_VER);
    }
    if (c->y0 > G_PAD && c->y0 < G_PAD + BAR_H - 1) rect(layer, x1, oy + c->y0, x2, oy + c->y0 + 1, C_DIM);
    /* hoiatuse piir: punane joon üle raami */
    if (c->z_hi >= 0) rect(layer, x1 - 4, oy + c->z_hi, x2 + 4, oy + c->z_hi + 1, C_RED);
    if (c->z_lo >= 0) rect(layer, x1 - 4, oy + c->z_lo - 1, x2 + 4, oy + c->z_lo, C_RED);
    if (c->y >= 0) rect(layer, x1 - 2, oy + LV_MAX(c->y - 1, G_PAD), x2 + 2, oy + LV_MIN(c->y + 1, G_PAD + BAR_H - 1), C_TEXT);
    if (c->y_min >= 0) marker(layer, ox + MARK_X, oy + c->y_min, C_DIM);
    if (c->y_max >= 0) marker(layer, ox + MARK_X, oy + c->y_max, C_TEXT);
}

/* joonista uuesti ainult muutunud vahemik (from/to: y või -1) */
static void set_y(col_t *c, int *field, int to)
{
    const int from = *field;
    if (from == to) return;
    *field = to;
    lv_area_t o;
    lv_obj_get_coords(c->gauge, &o);
    lv_area_t a = o;
    if (from >= 0 && to >= 0) {
        a.y1 = o.y1 + LV_MIN(from, to) - 14;
        a.y2 = o.y1 + LV_MAX(from, to) + 14;
    }
    lv_obj_invalidate_area(c->gauge, &a);
}

static int rpm_px(float rpm)
{
    float f = rpm / DASH_RPM_MAX;
    return (int)lroundf((f < 0 ? 0 : f > 1 ? 1 : f) * RPM_IN);
}

static void rpm_draw(lv_event_t *e)
{
    static const uint32_t C[] = { 0x00D4FF, 0xFFD21F, 0xFF2D2D, 0x1A1E24 };
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t o;
    lv_obj_get_coords(lv_event_get_target_obj(e), &o);
    const int x0 = o.x1 + RPM_PAD, y1 = o.y1 + RPM_PAD, y2 = o.y1 + RPM_H - 1 - RPM_PAD;
    frame(layer, o.x1, o.y1, o.x2, o.y1 + RPM_H - 1);
    rect(layer, x0, y1, x0 + RPM_IN - 1, y2, C_WELL);
    rect(layer, x0 + p.start_px, y1, x0 + p.limit_px - 1, y2, C_ZONE_Y);
    rect(layer, x0 + p.limit_px, y1, x0 + RPM_IN - 1, y2, C_ZONE_R);
    if (p.rpm_px > 0) {
        const lv_color_t col = lv_color_hex(C[p.rpm_col < 0 ? 0 : p.rpm_col]);
        grad(layer, x0, y1, x0 + p.rpm_px - 1, y2, shade(col, 0, RPM_IN), shade(col, p.rpm_px, RPM_IN), LV_GRAD_DIR_HOR);
        rect(layer, LV_MAX(x0 + p.rpm_px - 3, x0), y1 - 2, x0 + p.rpm_px - 1, y2 + 2, C_TEXT);
    }
    lv_draw_label_dsc_t t;
    lv_draw_label_dsc_init(&t);
    t.font = dash_font(20);
    t.align = LV_TEXT_ALIGN_CENTER;
    t.text_local = 1;
    for (int r = 0; r <= DASH_RPM_MAX; r += 250) {
        const bool maj = r % 1000 == 0;
        const int px = rpm_px(r), x = LV_MIN(x0 + px, x0 + RPM_IN - 2);
        const lv_color_t col = px >= p.limit_px ? C_RED : px >= p.start_px ? C_YELLOW : maj ? C_TEXT : C_DIM;
        /* tähtsad jaotused jooksevad õrnalt läbi tühja riba */
        if (maj && px > p.rpm_px && r < DASH_RPM_MAX) rect(layer, x, y1, x, y2, C_FRAME);
        rect(layer, x, o.y1 + RPM_H + 3, x + (maj ? 1 : 0), o.y1 + RPM_H + (maj ? 10 : r % 500 ? 6 : 8), col);
        if (!maj) continue;
        char buf[8];
        snprintf(buf, sizeof(buf), "%d", r / 1000);
        t.text = buf;
        t.color = col;
        /* äärmised numbrid riba servade sisse */
        const int cx = r == 0 ? x + 5 : r == DASH_RPM_MAX ? x - 4 : x;
        lv_area_t a = { cx - 20, o.y1 + RPM_H + 10, cx + 20, o.y1 + RPM_H + 34 };
        lv_draw_label(layer, &t, &a);
    }
}

static lv_obj_t *text(lv_obj_t *par, int font, lv_color_t c, int x, int y, int w, lv_text_align_t al, const char *txt)
{
    lv_obj_t *l = dash_label(par, font, c, txt);
    lv_obj_set_width(l, w);
    lv_obj_set_style_text_align(l, al, 0);
    lv_obj_set_pos(l, x, y);
    return l;
}

static lv_obj_t *canvas(lv_obj_t *par, int x, int y, int w, int h, lv_event_cb_t draw, void *ud)
{
    lv_obj_t *o = lv_obj_create(par);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_clickable(o, false);
    lv_obj_add_event_cb(o, draw, LV_EVENT_DRAW_MAIN, ud);
    return o;
}

static void card_create(lv_obj_t *scr, int i)
{
    col_t *c = &p.c[i];
    c->card = dash_box(scr, RPM_X + i * CARD_DX, CARD_Y, CARD_W, CARD_H, C_PANEL, 10);   /* ühtlane: tume üleminek teeb 16-bitises värvis triibud */
    lv_obj_set_style_border_color(c->card, C_LINE, 0);
    lv_obj_set_style_border_width(c->card, 2, 0);
    /* lapsed paigutatakse raami siseserva suhtes (2 px) */
    c->lbl = text(c->card, 20, C_DIM, 10, 6, CARD_W - 24, LV_TEXT_ALIGN_LEFT, "");
    c->unit = text(c->card, 20, C_DIM, CARD_W - 64, 6, 50, LV_TEXT_ALIGN_RIGHT, "");
    c->val = text(c->card, 64, C_TEXT, 0, 26, CARD_W - 4, LV_TEXT_ALIGN_CENTER, "");
    c->gauge = canvas(c->card, 0, G_Y, CARD_W - 4, G_H, gauge_draw, c);
    const int half = (CARD_W - 4) / 2;
    dash_box(c->card, 10, 321, CARD_W - 24, 1, C_LINE, 0);
    dash_box(c->card, half, 329, 1, 34, C_LINE, 0);
    text(c->card, 16, C_DIM, 0, 325, half, LV_TEXT_ALIGN_CENTER, "MIN");
    text(c->card, 16, C_DIM, half, 325, half, LV_TEXT_ALIGN_CENTER, "MAX");
    c->lo = text(c->card, 24, C_DIM, 0, 341, half, LV_TEXT_ALIGN_CENTER, "");
    c->hi = text(c->card, 24, C_TEXT, half, 341, half, LV_TEXT_ALIGN_CENTER, "");
}

/* näidud (telefonist valitud või vaikimisi) kaartidele ja kõrvalnäitudele */
static void apply_tiles(void)
{
    for (int i = 0; i < N_COL; i++) {
        col_t *c = &p.c[i];
        const sig_id_t old = c->cfg.sig;
        c->cfg = tiles_get(TG_BARS, i);
        if (p.rev && c->cfg.sig != old) s_peak[i].have = false;   /* teise näidu tipud ei kehti */
        c->state = -1;
        c->col = C_ACCENT;
        c->step = dash_nice_step(c->cfg.bar_max - c->cfg.bar_min, 6, &c->minor);
        c->dec = c->step == roundf(c->step) ? 0 : fabsf(c->step * 10 - roundf(c->step * 10)) < 1e-3f ? 1 : 2;
        c->y = c->y_min = c->y_max = c->z_lo = c->z_hi = -1;
        const float zero = c->cfg.sig == SIG_AFR ? DASH_AFR_STOICH
                         : c->cfg.sig == SIG_LAMBDA || c->cfg.sig == SIG_LAMBDA_A || c->cfg.sig == SIG_LAMBDA_B ? 1 : 0;
        c->y0 = y_of(c, fmaxf(c->cfg.bar_min, zero));
        lv_label_set_text(c->lbl, c->cfg.label);
        lv_label_set_text(c->unit, c->cfg.unit);
        lv_obj_invalidate(c->gauge);
    }
    for (int i = 0; i < N_MINI; i++) {
        p.mini[i] = tiles_get(TG_BARS_MINI, i);
        lv_label_set_text_fmt(p.mlbl[i], p.mini[i].unit[0] ? "%s · %s" : "%s", p.mini[i].label, p.mini[i].unit);
        p.mhot[i] = -1;
    }
    p.rev = tiles_rev();
}

static void create(lv_obj_t *scr)
{
    p.rpm_col = -1;
    p.start_px = rpm_px(g_set.shift_start);
    p.limit_px = rpm_px(DASH_REV_LIMIT);
    p.rpm_bar = canvas(scr, RPM_X, RPM_Y, RPM_W, RPM_H + 36, rpm_draw, NULL);

    p.rpm = text(scr, 64, C_TEXT, RPM_X - 14, 88, 130, LV_TEXT_ALIGN_RIGHT, "");
    lv_obj_set_pos(dash_label(scr, 20, C_DIM, "r/min"), RPM_X + 124, 132);
    p.speed = text(scr, 64, C_TEXT, W - RPM_X - 48 - 130, 88, 130, LV_TEXT_ALIGN_RIGHT, "");
    lv_obj_set_pos(dash_label(scr, 20, C_DIM, "km/h"), W - RPM_X - 40, 132);
    p.gear_box = dash_box(scr, W / 2 - 38, 90, 76, 76, C_PANEL, 12);
    lv_obj_set_style_border_color(p.gear_box, C_FRAME, 0);
    lv_obj_set_style_border_width(p.gear_box, 2, 0);
    p.gear = dash_label(p.gear_box, 64, C_TEXT, "");
    lv_obj_center(p.gear);

    static const int16_t MX[N_MINI] = { 226, 318, 624, 716 };
    for (int i = 0; i < N_MINI; i++) {
        p.mlbl[i] = text(scr, 16, C_DIM, MX[i] - 4, 98, 92, LV_TEXT_ALIGN_CENTER, "");
        p.mval[i] = text(scr, 34, C_TEXT, MX[i], 118, 84, LV_TEXT_ALIGN_CENTER, "");
    }
    dash_box(scr, 313, 104, 1, 48, C_LINE, 0);
    dash_box(scr, 711, 104, 1, 48, C_LINE, 0);

    for (int i = 0; i < N_COL; i++) card_create(scr, i);

    /* alumine rida: olekulipud; tänavarežiimis läbisõit, kaugtuli ja käigu kõrval suunatuled */
    dash_flags_create(&p.flags, scr, W / 2, 565);
    p.odo = text(scr, 22, C_DIM, 130, 564, 200, LV_TEXT_ALIGN_CENTER, "");
    dash_lamps_create(&p.lamps, scr, W / 2 - 38 - 56, W / 2 + 38 + 9, 676, 110, 36);
    lv_obj_set_pos(p.lamps.o[2], 676, 564);
    lv_obj_set_size(p.lamps.o[2], 36, 28);
}

static void col_update(const dash_state_t *s, int i)
{
    col_t *c = &p.c[i];
    char buf[16];
    const sig_id_t sig = c->cfg.sig;
    const bool ok = s->d.valid[sig];
    dash_fmt(s, &c->cfg, buf, sizeof(buf));
    dash_set_text_if(c->val, c->t_val, sizeof(c->t_val), buf);
    set_y(c, &c->y, ok ? y_of(c, dash_tile_value(s, &c->cfg)) : -1);

    /* hoiatuse piirid (väljaspool skaalat = ei näidata) */
    float lo, hi;
    alarms_sig_limits(s, sig, &lo, &hi);
    lo = lo * c->cfg.scale + c->cfg.offset;   /* NAN jääb NAN-iks */
    hi = hi * c->cfg.scale + c->cfg.offset;
    set_y(c, &c->z_lo, lo > c->cfg.bar_min ? y_of(c, lo) : -1);
    set_y(c, &c->z_hi, hi < c->cfg.bar_max ? y_of(c, hi) : -1);

    /* sõidu tipud */
    const bool have = s_peak[i].have;
    const float pk[2] = { s_peak[i].lo * c->cfg.scale + c->cfg.offset, s_peak[i].hi * c->cfg.scale + c->cfg.offset };
    set_y(c, &c->y_min, have ? y_of(c, pk[0]) : -1);
    set_y(c, &c->y_max, have ? y_of(c, pk[1]) : -1);
    snprintf(buf, sizeof(buf), have ? "%.*f" : "--", c->cfg.decimals, (double)pk[0]);
    dash_set_text_if(c->lo, c->t_lo, sizeof(c->t_lo), buf);
    snprintf(buf, sizeof(buf), have ? "%.*f" : "--", c->cfg.decimals, (double)pk[1]);
    dash_set_text_if(c->hi, c->t_hi, sizeof(c->t_hi), buf);

    const int8_t st = dash_sig_alarm(s, sig) ? 2 : !ok ? 3 : sig == SIG_CLT && s->d.v[sig] < 60 ? 1 : 0;
    if (st != c->state) {
        c->state = st;
        c->col = st == 2 ? C_RED : st == 1 ? C_BLUE : C_ACCENT;
        lv_obj_set_style_text_color(c->val, st == 2 ? C_RED : st == 1 ? C_ACCENT : st == 3 ? C_DIM : C_TEXT, 0);
        lv_obj_set_style_text_color(c->lbl, st == 2 ? C_TEXT : C_DIM, 0);
        lv_obj_set_style_border_color(c->card, st == 2 ? C_RED : C_LINE, 0);
        lv_obj_set_style_bg_color(c->card, st == 2 ? lv_color_hex(0x240808) : C_PANEL, 0);
        lv_obj_invalidate(c->gauge);
    }
}

static void update(const dash_state_t *s)
{
    char buf[20];
    /* pöörded; vahetamise hetkel vilgub sinisena nagu teistes vaadetes */
    const int rl = s->rev_limit > 0 ? s->rev_limit : DASH_RPM_MAX;
    const int lim = rpm_px(rl), start = LV_MIN(rpm_px(g_set.shift_start), lim), px = rpm_px(s->rpm);
    const int8_t col = s->flashing ? (s->blink_fast ? 0 : 3) : s->rpm >= rl ? 2 : s->rpm >= g_set.shift_start ? 1 : 0;
    if (col != p.rpm_col || lim != p.limit_px || start != p.start_px) {
        if (col != p.rpm_col) lv_obj_set_style_text_color(p.rpm, col == 1 ? C_YELLOW : col == 2 ? C_RED : C_TEXT, 0);
        p.rpm_col = col;
        p.limit_px = lim;
        p.start_px = start;
        p.rpm_px = px;
        lv_obj_invalidate(p.rpm_bar);
    } else if (px != p.rpm_px) {
        lv_area_t a;
        lv_obj_get_coords(p.rpm_bar, &a);
        const int x0 = a.x1 + RPM_PAD;
        a.x1 = x0 + LV_MIN(px, p.rpm_px) - 4;
        a.x2 = x0 + LV_MAX(px, p.rpm_px) + 1;
        a.y2 = a.y1 + RPM_H - 1;
        p.rpm_px = px;
        lv_obj_invalidate_area(p.rpm_bar, &a);
    }
    snprintf(buf, sizeof(buf), "%d", (int)s->rpm);
    dash_set_text_if(p.rpm, p.t_rpm, sizeof(p.t_rpm), buf);
    dash_gear_text(s, buf, sizeof(buf));
    dash_set_text_if(p.gear, p.t_gear, sizeof(p.t_gear), buf);
    snprintf(buf, sizeof(buf), "%d", s->d.valid[SIG_SPEED] ? (int)(s->d.v[SIG_SPEED] + 0.5f) : 0);
    dash_set_text_if(p.speed, p.t_speed, sizeof(p.t_speed), buf);
    for (int i = 0; i < N_MINI; i++) {
        dash_fmt(s, &p.mini[i], buf, sizeof(buf));
        dash_set_text_if(p.mval[i], p.t_mini[i], sizeof(p.t_mini[i]), buf);
        const int8_t hot = dash_sig_alarm(s, p.mini[i].sig);
        if (hot != p.mhot[i]) {
            lv_obj_set_style_text_color(p.mval[i], hot ? C_RED : C_TEXT, 0);
            p.mhot[i] = hot;
        }
    }

    for (int i = 0; i < N_COL; i++) col_update(s, i);

    dash_flags_update(&p.flags, s);
    dash_lamps_update(&p.lamps, s);
    if (g_set.road_mode) dash_fmt_odo(buf, sizeof(buf));
    else buf[0] = 0;
    dash_set_text_if(p.odo, p.t_odo, sizeof(p.t_odo), buf);
}

/* tipud: ainult töötava mootoriga, alates 5 s pärast käivitust */
static void background(const dash_state_t *s)
{
    if (p.rev != tiles_rev()) apply_tiles();
    if (s->stale || s->rpm < DASH_OIL_MIN_RPM) { s_run_us = 0; return; }
    if (!s_run_us) s_run_us = s->now_us;
    if (s->now_us - s_run_us < PEAK_DELAY_US) return;
    for (int i = 0; i < N_COL; i++) {
        if (!s->d.valid[p.c[i].cfg.sig]) continue;
        const float v = s->d.v[p.c[i].cfg.sig];
        if (!s_peak[i].have || v < s_peak[i].lo) s_peak[i].lo = v;
        if (!s_peak[i].have || v > s_peak[i].hi) s_peak[i].hi = v;
        s_peak[i].have = true;
    }
}

const dash_page_t page_bars = { "TULBAD", 542, create, update, background, NULL, W - 90, 565, 16, 562, 734, 565 };
