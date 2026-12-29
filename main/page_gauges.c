/*
 * Vaade TÄNAV: kaks ümarat kella (vasakul pöörded + käik, paremal kiirus + ülerõhk),
 * nende vahel põhinäidud ja kaks vertikaalset riba, all 4 näidikut.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "dash_common.h"

#define R      216          /* kella raadius */
#define EDGE   7            /* vahe kella ja ekraani serva ning kella ja keskmise tulba riba vahel (võrdne) */
#define BAR_W  10           /* keskmise tulba äärte ribad */
#define BAR_X  (2 * (R + EDGE))
#define CY     290
#define CX_L   (R + EDGE)
#define CX_R   (W - CX_L)
#define SCALE_R  (R - 43)   /* kriipsude välisserv */
#define TICK_LEN 16         /* numbriga kriips */
#define SWEEP  270          /* kella kaare ulatus kraadides */

#define N_CENTER 5
#define N_BOTTOM 4

typedef struct {
    lv_obj_t *arc, *scale, *band;
    lv_scale_section_t *red;
    int       max;
    int32_t   last;
    int8_t    col;
} gauge_t;

typedef struct {
    dash_tile_t cfg;
    lv_obj_t   *val, *lbl, *unit;
    char        last[16];
    int8_t      alarm;
} row_t;

typedef struct {
    dash_tile_t cfg;
    lv_obj_t   *bar, *val, *cap;
    char        last[16];
    int8_t      alarm;
} vbar_t;

static struct {
    gauge_t tach, spd;
    int     rev_limit;
    lv_obj_t *gear, *rpm, *speed, *boost, *boost_l;
    uint32_t rev;            /* näitude valik (tiles_rev) */
    char    gear_txt[4], rpm_txt[8], speed_txt[8], boost_txt[12];
    int8_t  gear_blue;
    row_t   rows[N_CENTER];
    vbar_t  bl, br;
    dash_tile_obj_t bottom[N_BOTTOM];
    dash_flags_t flags;
    dash_tile_t boost_cfg;   /* väike näit kiiruse all */
    dash_lamps_t lamps;      /* tänavarežiim: suunatuled, kaugtuled */
    lv_obj_t *odo;           /* tänavarežiim: läbisõit keskmise tulba all */
    char      odo_txt[20];
} p;

static lv_style_t st_red_ind, st_red_items;

static const char *TACH_TXT[] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", NULL };


static void gauge_create(gauge_t *g, lv_obj_t *parent, int cx, int max, int ticks, int major,
                         const char **txt, int label_px)
{
    g->max = max;
    g->last = -1;
    g->col = -1;

    lv_obj_t *disc = dash_box(parent, cx - R, CY - R, 2 * R, 2 * R, lv_color_hex(0x07090C), LV_RADIUS_CIRCLE);
    lv_obj_set_style_border_color(disc, lv_color_hex(0x232A33), 0);
    lv_obj_set_style_border_width(disc, 3, 0);

    /* punane tsoon (ainult tahhomeetril nähtav) välisservas */
    g->band = dash_arc(parent, cx, CY, R - 8, 6, 135, SWEEP, lv_color_hex(0x8A1414), C_BG);
    lv_obj_set_style_arc_opa(g->band, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_set_hidden(g->band, true);

    g->arc = dash_arc(parent, cx, CY, R - 17, 19, 135, SWEEP, C_TRACK, C_ACCENT);

    lv_obj_t *s = lv_scale_create(parent);
    const int sr = SCALE_R;
    lv_obj_set_size(s, 2 * sr, 2 * sr);
    lv_obj_set_pos(s, cx - sr, CY - sr);
    lv_scale_set_mode(s, LV_SCALE_MODE_ROUND_INNER);
    lv_scale_set_range(s, 0, max);
    lv_scale_set_total_tick_count(s, ticks);
    lv_scale_set_major_tick_every(s, major);
    lv_scale_set_label_show(s, true);
    if (txt) lv_scale_set_text_src(s, txt);
    lv_scale_set_angle_range(s, SWEEP);
    lv_scale_set_rotation(s, 135);
    lv_obj_set_style_bg_opa(s, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s, 0, 0);
    lv_obj_set_style_pad_all(s, 0, 0);
    lv_obj_set_style_arc_width(s, 0, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(s, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_length(s, TICK_LEN, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(s, 3, LV_PART_INDICATOR);
    lv_obj_set_style_line_color(s, C_TEXT, LV_PART_INDICATOR);
    lv_obj_set_style_text_color(s, C_TEXT, LV_PART_INDICATOR);
    lv_obj_set_style_text_font(s, dash_font(label_px), LV_PART_INDICATOR);
    lv_obj_set_style_pad_radial(s, txt ? 4 : 13, LV_PART_INDICATOR);   /* kolmekohalised numbrid kriipsudest eemale */
    lv_obj_set_style_length(s, 8, LV_PART_ITEMS);
    lv_obj_set_style_line_width(s, 2, LV_PART_ITEMS);
    lv_obj_set_style_line_color(s, C_DIM, LV_PART_ITEMS);
    lv_obj_set_clickable(s, false);
    lv_obj_set_scrollable(s, false);
    g->scale = s;
    g->red = NULL;
}

static void gauge_set(gauge_t *g, float v, lv_color_t col, int8_t col_id)
{
    int32_t pm = (int32_t)(v / g->max * 1000 + 0.5f);
    pm = pm < 0 ? 0 : pm > 1000 ? 1000 : pm;
    if (pm != g->last) {
        lv_arc_set_value(g->arc, pm);
        g->last = pm;
    }
    if (col_id != g->col) {
        lv_obj_set_style_arc_color(g->arc, col, LV_PART_INDICATOR);
        g->col = col_id;
    }
}

static void tach_set_limit(int limit)
{
    gauge_t *g = &p.tach;
    if (limit >= g->max) {
        lv_obj_set_hidden(g->band, true);
        return;
    }
    if (!g->red) {
        g->red = lv_scale_add_section(g->scale);
        lv_scale_set_section_style_indicator(g->scale, g->red, &st_red_ind);
        lv_scale_set_section_style_items(g->scale, g->red, &st_red_items);
    }
    lv_scale_set_section_range(g->scale, g->red, limit, g->max);
    lv_arc_set_bg_angles(g->band, (int32_t)((float)limit / g->max * SWEEP), SWEEP);
    lv_obj_set_hidden(g->band, false);
}

static lv_obj_t *centered_label(lv_obj_t *parent, int px, lv_color_t col, int x, int y, int w)
{
    lv_obj_t *l = dash_label(parent, px, col, "--");
    lv_obj_set_width(l, w);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    return l;
}

static void vbar_create(vbar_t *b, lv_obj_t *parent, int x)
{
    memset(b, 0, sizeof(*b));
    b->alarm = -1;
    b->cap = centered_label(parent, 15, C_DIM, x - 37, 80, 84);
    b->bar = dash_bar(parent, BAR_W, 360, true);
    lv_obj_set_pos(b->bar, x, 104);
    b->val = centered_label(parent, 20, C_TEXT, x - 37, 468, 84);
}

static void vbar_update(vbar_t *b, const dash_state_t *s)
{
    char buf[16];
    bool valid = s->d.valid[b->cfg.sig];
    float v = dash_tile_value(s, &b->cfg);
    if (valid) snprintf(buf, sizeof(buf), "%.*f%s", b->cfg.decimals, v, b->cfg.unit);
    else snprintf(buf, sizeof(buf), "--");
    dash_set_text_if(b->val, b->last, sizeof(b->last), buf);
    dash_bar_set(b->bar, valid ? v : b->cfg.bar_min, b->cfg.bar_min, b->cfg.bar_max);
    int8_t al = dash_sig_alarm(s, b->cfg.sig);
    if (al != b->alarm) {
        lv_obj_set_style_bg_color(b->bar, al ? C_RED : C_ACCENT, LV_PART_INDICATOR);
        lv_obj_set_style_text_color(b->val, al ? C_RED : C_TEXT, 0);
        b->alarm = al;
    }
}

static void create(lv_obj_t *scr)
{
    lv_style_init(&st_red_ind);
    lv_style_set_line_color(&st_red_ind, C_RED);
    lv_style_set_text_color(&st_red_ind, C_RED);
    lv_style_init(&st_red_items);
    lv_style_set_line_color(&st_red_items, C_RED);

    dash_flags_create(&p.flags, scr, W / 2, 10);

    /* Tahhomeeter: 200 rpm sammuga kriipsud, number iga 1000 järel */
    int tach_max = DASH_RPM_MAX;
    gauge_create(&p.tach, scr, CX_L, tach_max, tach_max / 200 + 1, 5, TACH_TXT, 30);
    lv_obj_t *tl = centered_label(scr, 17, C_DIM, CX_L - 60, CY + R - 48, 120);
    lv_label_set_text(tl, "x1000 rpm");

    /* Spidomeeter: 10 km/h kriipsud, number iga 20 järel */
    gauge_create(&p.spd, scr, CX_R, DASH_SPEED_MAX, DASH_SPEED_MAX / 10 + 1, 2, NULL, 24);
    /* 50 km/h (asula piirkiirus): punane kriips väikese kriipsu peal, sama pikk kui numbriga kriipsud
     * (lv_scale'i section ei muuda kriipsu pikkust) */
    static lv_point_precise_t pt[2];
    const float a50 = (135 + 50.0f / DASH_SPEED_MAX * SWEEP) * (float)M_PI / 180;
    for (int i = 0; i < 2; i++) {
        const int r = SCALE_R - i * TICK_LEN;
        pt[i].x = CX_R + (int)lroundf(r * cosf(a50));
        pt[i].y = CY + (int)lroundf(r * sinf(a50));
    }
    lv_obj_t *l50 = lv_line_create(scr);
    lv_line_set_points(l50, pt, 2);
    lv_obj_set_style_line_color(l50, C_RED, 0);
    lv_obj_set_style_line_width(l50, 4, 0);
    lv_obj_set_clickable(l50, false);
    lv_obj_t *sl = centered_label(scr, 17, C_DIM, CX_R - 60, CY + R - 48, 120);
    lv_label_set_text(sl, "km/h");

    p.gear = centered_label(scr, 170, C_TEXT, CX_L - 100, CY - 134, 200);
    p.rpm  = centered_label(scr, 44, C_TEXT, CX_L - 80, CY + 60, 160);
    lv_obj_t *rl = centered_label(scr, 17, C_DIM, CX_L - 40, CY + 110, 80);
    lv_label_set_text(rl, "RPM");

    p.speed = centered_label(scr, 130, C_TEXT, CX_R - 125, CY - 100, 250);
    p.boost_l = centered_label(scr, 17, C_DIM, CX_R - 70, CY + 58, 140);
    p.boost = centered_label(scr, 40, C_TEXT, CX_R - 80, CY + 76, 160);

    /* Keskmine tulp */
    const int col_x = BAR_X + BAR_W + 6, col_w = W - 2 * col_x, row_h = 66, top = 104;
    for (size_t i = 0; i < N_CENTER; i++) {
        row_t *r = &p.rows[i];
        r->alarm = -1;
        int y = top + i * (row_h + 6);
        r->lbl = dash_label(scr, 17, C_DIM, "");
        lv_obj_set_pos(r->lbl, col_x, y + 4);
        r->unit = dash_label(scr, 15, C_DIM, "");
        lv_obj_set_pos(r->unit, col_x, y + 26);
        r->val = dash_label(scr, 46, C_TEXT, "--");
        lv_obj_set_width(r->val, 90);
        lv_obj_set_style_text_align(r->val, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_pos(r->val, col_x + col_w - 90, y + 2);
        if (i + 1 < N_CENTER) dash_box(scr, col_x, y + row_h + 2, col_w, 1, C_LINE, 0);
    }
    vbar_create(&p.bl, scr, BAR_X);
    vbar_create(&p.br, scr, W - BAR_X - BAR_W);

    /* Alumine rida */
    const int bw = 236, gap = 12;
    int bx = (W - (int)N_BOTTOM * bw - ((int)N_BOTTOM - 1) * gap) / 2;
    for (size_t i = 0; i < N_BOTTOM; i++) {
        dash_tile_create(&p.bottom[i], TG_STREET_B, i, scr, bx + i * (bw + gap), 524, bw, 66, 36);
    }

    p.rev_limit = DASH_RPM_MAX - 500;
    tach_set_limit(p.rev_limit);

    /* tänavarežiim: nooled ülanurkades (kella ja GPS-i all), kaugtuled vasaku noole kõrval */
    dash_lamps_create(&p.lamps, scr, 20, W - 20 - 52, 84, 42, 40);
    p.odo = centered_label(scr, 20, C_DIM, W / 2 - 70, 494, 140);
    lv_obj_set_hidden(p.odo, true);
}

/* näidud (telefonist valitud või vaikimisi) siltidele */
static void apply_tiles(void)
{
    p.rev = tiles_rev();
    for (int i = 0; i < N_CENTER; i++) {
        row_t *r = &p.rows[i];
        r->cfg = tiles_get(TG_STREET_CENTER, i);
        lv_label_set_text(r->lbl, r->cfg.label);
        lv_label_set_text(r->unit, r->cfg.unit);
        const int lw = LV_MAX(dash_text_w(r->cfg.label, 17), dash_text_w(r->cfg.unit, 15));   /* tulp on 100 px lai */
        const int px = tiles_custom(TG_STREET_CENTER, i) ? dash_fit_px(&r->cfg, 46, 100 - 4 - lw) : 46;
        lv_obj_set_style_text_font(r->val, dash_font(px), 0);
        lv_obj_set_style_pad_top(r->val, (46 - px) / 2, 0);   /* väiksem number samale keskjoonele */
        r->alarm = -1;
    }
    p.bl.cfg = tiles_get(TG_STREET_BAR, 0);
    p.br.cfg = tiles_get(TG_STREET_BAR, 1);
    lv_label_set_text(p.bl.cap, p.bl.cfg.label);
    lv_label_set_text(p.br.cap, p.br.cfg.label);
    p.bl.alarm = p.br.alarm = -1;
    p.boost_cfg = tiles_get(TG_STREET_DIAL, 0);
    lv_label_set_text_fmt(p.boost_l, "%s %s", p.boost_cfg.label, p.boost_cfg.unit);
}

static void update(const dash_state_t *s)
{
    char buf[16];
    if (p.rev != tiles_rev()) apply_tiles();
    if (s->rev_limit != p.rev_limit) {
        p.rev_limit = s->rev_limit;
        tach_set_limit(p.rev_limit);
    }

    /* tahhomeetri värv: sinine → kollane (shift_start) → punane (pöördepiir) → vilkuv sinine (vaheta käiku) */
    float rpm = s->rpm;
    /* pöördepiiril püsivalt punane (ka siis, kui "vaheta käiku" on madalam ja vilgub) */
    int8_t cid = rpm >= s->rev_limit ? 2 : s->flashing ? (s->blink_fast ? 3 : 2) : rpm >= g_set.shift_start ? 1 : 0;
    static const uint32_t TCOL[] = { 0x00D4FF, 0xFFD21F, 0xFF2D2D, 0x2F7BFF };
    gauge_set(&p.tach, rpm, lv_color_hex(TCOL[cid]), cid);

    float spd = s->d.valid[SIG_SPEED] ? s->d.v[SIG_SPEED] : 0;
    gauge_set(&p.spd, spd, C_ACCENT, 0);

    dash_gear_text(s, buf, sizeof(buf));
    dash_set_text_if(p.gear, p.gear_txt, sizeof(p.gear_txt), buf);
    if (s->flashing != p.gear_blue) {
        lv_obj_set_style_text_color(p.gear, s->flashing ? C_BLUE : C_TEXT, 0);
        p.gear_blue = s->flashing;
    }
    snprintf(buf, sizeof(buf), "%d", (int)rpm);
    dash_set_text_if(p.rpm, p.rpm_txt, sizeof(p.rpm_txt), buf);
    snprintf(buf, sizeof(buf), "%d", (int)(spd + 0.5f));
    dash_set_text_if(p.speed, p.speed_txt, sizeof(p.speed_txt), buf);
    dash_fmt(s, &p.boost_cfg, buf, sizeof(buf));
    dash_set_text_if(p.boost, p.boost_txt, sizeof(p.boost_txt), buf);

    for (size_t i = 0; i < N_CENTER; i++) {
        row_t *r = &p.rows[i];
        dash_fmt(s, &r->cfg, buf, sizeof(buf));
        dash_set_text_if(r->val, r->last, sizeof(r->last), buf);
        int8_t al = dash_sig_alarm(s, r->cfg.sig) && s->blink;
        if (al != r->alarm) {
            lv_obj_set_style_text_color(r->val, al ? C_RED : C_TEXT, 0);
            lv_obj_set_style_text_color(r->lbl, al ? C_RED : C_DIM, 0);
            r->alarm = al;
        }
    }
    vbar_update(&p.bl, s);
    vbar_update(&p.br, s);
    for (size_t i = 0; i < N_BOTTOM; i++) dash_tile_update(&p.bottom[i], s);
    dash_flags_update(&p.flags, s);
    dash_lamps_update(&p.lamps, s);
    dash_odo_update(p.odo, p.odo_txt, sizeof(p.odo_txt));
}

const dash_page_t page_gauges = { "TÄNAV", 40, create, update, NULL, NULL, 938, 4, 16, 4, 856, 4 };
