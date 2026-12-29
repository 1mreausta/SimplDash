/*
 * Vaade RACE 2: vasakult üles kaarduv astmeline tahhomeeter, kiirus paremal üleval,
 * suur käik sinises kumas, sinine joon "sälguga", all segmentribad ja 6 väärtust.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "dash_common.h"

#define N_SEG     84
#define SEG_W     6
#define SEG_H     64
#define SEG_H0    36       /* esimese segmendi kõrgus; kasvab tõusu lõpuks SEG_H-ni */
#define TACH_X0   30
#define TACH_X1   770
#define TACH_TOP  48       /* tasase osa ülaserv */
#define RAMP_SEGS (3000 * N_SEG / DASH_RPM_MAX)   /* kaarduv tõus kuni 3000 rpm */
#define RAMP_H    120

#define LINE_Y    336      /* sinine joon */
#define NOTCH_Y   374
#define STACK_N   10
#define SUN_Y     NOTCH_Y  /* kuma keskpunkt */
#define SUN_R     360      /* kuma raadius */

#define G_LINE    C_ACCENT                 /* sama sinine nagu teistes vaadetes */
#define G_DIM     lv_color_hex(0x0F4C5C)
#define C_SEG_OFF lv_color_hex(0x252A30)

#define N_GRID 6
#define ST_TOP 398       /* segmentribade ülaserv, segmendi kõrgus ja vahe */
#define ST_SH  13
#define ST_GAP 4
#define ST_LEN (STACK_N * (ST_SH + ST_GAP) - ST_GAP)

typedef struct {
    dash_tile_t cfg;
    lv_obj_t   *seg[STACK_N], *val, *cap, *tick[6];   /* tick: skaala numbrid (ainult paremal) */
    int8_t      lit, alarm;
    char        last[16];
} vstack_t;

typedef struct {
    dash_tile_t cfg;
    lv_obj_t   *val, *unit, *lbl;
    char        last[16];
    int8_t      alarm;
} cell_t;

static struct {
    lv_obj_t *segs[N_SEG];
    int8_t    seg_st[N_SEG];          /* 0 väljas, 1.. värv */
    lv_obj_t *scale_lbl[13];
    int       rev_limit;
    lv_obj_t *gear, *glow, *speed, *rpm;
    char      gear_txt[4], speed_txt[8], rpm_txt[8];
    int8_t    glow_st;
    uint32_t  rev;                    /* näitude valik (tiles_rev) */
    vstack_t   st[3];
    cell_t    cells[N_GRID];
    dash_flags_t flags;
    dash_lamps_t lamps;      /* tänavarežiim: suunatuled, kaugtuled, läbisõit */
    lv_obj_t *odo;
    char      odo_txt[20];
} p;

static lv_point_precise_t s_line_pts[6];

/* kuma: valmis joonistatud RGB565 pildid (sinine / punane / tugev sinine), sujuv kõver + dithering,
 * sest 16-bitine ekraan näitaks LVGL-i gradienti astmelisena */
#define GLOW_X0   (W / 2 - SUN_R)
#define GLOW_Y0   36
#define GLOW_W    (2 * SUN_R)
#define GLOW_H    (NOTCH_Y - GLOW_Y0)
static lv_image_dsc_t s_glow_img[3];

static void glow_render(lv_image_dsc_t *img, uint32_t rgb)
{
    static const uint8_t BAYER[8][8] = {
        { 0, 32, 8, 40, 2, 34, 10, 42 }, { 48, 16, 56, 24, 50, 18, 58, 26 }, { 12, 44, 4, 36, 14, 46, 6, 38 },
        { 60, 28, 52, 20, 62, 30, 54, 22 }, { 3, 35, 11, 43, 1, 33, 9, 41 }, { 51, 19, 59, 27, 49, 17, 57, 25 },
        { 15, 47, 7, 39, 13, 45, 5, 37 }, { 63, 31, 55, 23, 61, 29, 53, 21 },
    };
    uint16_t *px = lv_malloc(GLOW_W * GLOW_H * 2);
    LV_ASSERT_MALLOC(px);
    const float cr = (rgb >> 16) / 255.0f * 31, cg = ((rgb >> 8) & 0xFF) / 255.0f * 63, cb = (rgb & 0xFF) / 255.0f * 31;
    for (int y = 0; y < GLOW_H; y++) {
        int sy = GLOW_Y0 + y;
        /* sälgu kaldjoone sisemine serv (allpool LINE_Y on kuma ainult sälgu sees) */
        int edge = sy <= LINE_Y ? 0 : 300 + (sy - LINE_Y) * 50 / (NOTCH_Y - LINE_Y);
        for (int x = 0; x < GLOW_W; x++) {
            int sx = GLOW_X0 + x;
            float dx = sx - W / 2, dy = sy - SUN_Y;
            float r = sqrtf(dx * dx + dy * dy) / SUN_R;
            float f = 0;
            if (r < 1 && sx >= edge && sx < W - edge) {
                float u = 1 - r;
                f = u * sqrtf(u);   /* (1-r)^1.5: sujuv, servas nullkaldega */
            }
            float d = (BAYER[y & 7][x & 7] + 0.5f) / 64.0f;
            int R = (int)(cr * f + d), G = (int)(cg * f + d), B = (int)(cb * f + d);
            px[y * GLOW_W + x] = (uint16_t)((R > 31 ? 31 : R) << 11 | (G > 63 ? 63 : G) << 5 | (B > 31 ? 31 : B));
        }
    }
    img->header.magic = LV_IMAGE_HEADER_MAGIC;
    img->header.cf = LV_COLOR_FORMAT_RGB565;
    img->header.w = GLOW_W;
    img->header.h = GLOW_H;
    img->header.stride = GLOW_W * 2;
    img->data_size = GLOW_W * GLOW_H * 2;
    img->data = (const uint8_t *)px;
}

/* segmendi i ülaserva y – esimesed RAMP_SEGS kaarduvad alt üles */
static int seg_y(int i)
{
    if (i >= RAMP_SEGS) return TACH_TOP;
    float t = (float)i / RAMP_SEGS;
    return TACH_TOP + (int)(RAMP_H * (1.0f - sinf(t * 1.5707963f)));
}

static int seg_h(int i)
{
    /* sama kõver nagu seg_y-l, et ka alaserv tõuseks ühtlaselt ega läheks kunagi tasasest osast madalamale */
    if (i >= RAMP_SEGS) return SEG_H;
    float t = (float)i / RAMP_SEGS;
    return SEG_H - (int)((SEG_H - SEG_H0) * (1.0f - sinf(t * 1.5707963f)));
}

static int seg_x(int i)
{
    return TACH_X0 + i * (TACH_X1 - TACH_X0) / N_SEG;
}

static int seg_rpm(int i)
{
    return (i + 1) * DASH_RPM_MAX / N_SEG;
}

static void paint_off(void)
{
    for (int i = 0; i < N_SEG; i++) {
        lv_obj_set_style_bg_color(p.segs[i], seg_rpm(i) > p.rev_limit ? C_LIMIT : C_SEG_OFF, 0);
        p.seg_st[i] = 0;
    }
    for (int k = 0; k < 13; k++) {
        if (p.scale_lbl[k]) {
            lv_obj_set_style_text_color(p.scale_lbl[k], k * 1000 >= p.rev_limit ? C_RED : C_TEXT, 0);
        }
    }
}

static void stack_create(vstack_t *s, lv_obj_t *parent, int x, bool scale)
{
    memset(s, 0, sizeof(*s));
    s->lit = -1;
    s->alarm = -1;
    const int top = ST_TOP, sh = ST_SH, gap = ST_GAP, w = 52;
    for (int k = 0; k < STACK_N; k++) {
        /* k = 0 on alumine */
        s->seg[k] = dash_box(parent, x, top + (STACK_N - 1 - k) * (sh + gap), w, sh, C_SEG_OFF, 2);
    }
    if (scale) {
        for (int k = 0; k < 6; k++) {   /* skaala numbrid vasakule: tekst ja kõrgus apply_tiles-is */
            lv_obj_t *l = s->tick[k] = dash_label(parent, 22, C_TEXT, "");
            lv_obj_set_width(l, 48);
            lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
            lv_obj_set_x(l, x - 58);
        }
    }
    lv_obj_t *cap = s->cap = dash_label(parent, 15, C_DIM, "");
    lv_obj_set_width(cap, 90);
    lv_obj_set_style_text_align(cap, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(cap, x + w / 2 - 45, 568);
    s->val = dash_label(parent, 20, C_TEXT, "--");
    lv_obj_set_width(s->val, 90);
    lv_obj_set_style_text_align(s->val, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s->val, x + w / 2 - 45, 370);
}

static void stack_update(vstack_t *s, const dash_state_t *st)
{
    char buf[16];
    bool valid = st->d.valid[s->cfg.sig];
    float v = dash_tile_value(st, &s->cfg);
    if (valid) snprintf(buf, sizeof(buf), "%.*f%s", s->cfg.decimals, v, s->cfg.unit);
    else snprintf(buf, sizeof(buf), "--");
    dash_set_text_if(s->val, s->last, sizeof(s->last), buf);

    float f = valid ? (v - s->cfg.bar_min) / (s->cfg.bar_max - s->cfg.bar_min) : 0;
    int8_t lit = (int8_t)(f <= 0 ? 0 : f >= 1 ? STACK_N : ceilf(f * STACK_N));
    int8_t al = dash_sig_alarm(st, s->cfg.sig);
    if (lit != s->lit || al != s->alarm) {
        for (int k = 0; k < STACK_N; k++) {
            lv_color_t c = k >= lit ? C_SEG_OFF : al ? C_RED : k >= STACK_N - 2 ? C_YELLOW : G_LINE;
            lv_obj_set_style_bg_color(s->seg[k], c, 0);
        }
        lv_obj_set_style_text_color(s->val, al ? C_RED : C_TEXT, 0);
        s->lit = lit;
        s->alarm = al;
    }
}

static void create(lv_obj_t *scr)
{
    p.rev_limit = DASH_RPM_MAX - 500;
    dash_flags_create(&p.flags, scr, W / 2, 6);

    /* kuma: ümmargune "loojuv päike", keskpunkt sälgu põhjas (pildid tehakse üks kord) */
    static const uint32_t GC[3] = { 0x00A6D6, 0xA01C1C, 0x2F7BFF };
    if (!s_glow_img[0].data) for (int c = 0; c < 3; c++) glow_render(&s_glow_img[c], GC[c]);
    p.glow = lv_image_create(scr);
    lv_image_set_src(p.glow, &s_glow_img[0]);
    lv_obj_set_pos(p.glow, GLOW_X0, GLOW_Y0);
    p.glow_st = 0;

    const lv_point_precise_t pts[6] = {
        { 0, LINE_Y }, { 300, LINE_Y }, { 350, NOTCH_Y }, { W - 350, NOTCH_Y }, { W - 300, LINE_Y }, { W, LINE_Y },
    };
    memcpy(s_line_pts, pts, sizeof(pts));
    lv_obj_t *ln = lv_line_create(scr);
    lv_line_set_points(ln, s_line_pts, 6);
    lv_obj_set_style_line_width(ln, 4, 0);
    lv_obj_set_style_line_color(ln, G_LINE, 0);
    lv_obj_set_style_line_rounded(ln, true, 0);
    lv_obj_set_clickable(ln, false);

    /* tahhomeeter */
    for (int i = 0; i < N_SEG; i++) {
        p.segs[i] = dash_box(scr, seg_x(i), seg_y(i), SEG_W, seg_h(i), C_SEG_OFF, 1);
    }
    for (int k = 1; k * 1000 <= DASH_RPM_MAX && k < 13; k++) {
        int i = k * 1000 * N_SEG / DASH_RPM_MAX - 1;
        char t[4];
        snprintf(t, sizeof(t), "%d", k);
        lv_obj_t *l = dash_label(scr, 26, C_TEXT, t);
        lv_obj_set_width(l, 30);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(l, seg_x(i) + SEG_W / 2 - 15 + (i < RAMP_SEGS ? 12 : 0), seg_y(i) + seg_h(i) + 4);
        p.scale_lbl[k] = l;
    }
    paint_off();

    /* kiirus + pöörded paremal üleval */
    p.speed = dash_label(scr, 110, C_TEXT, "0");
    lv_obj_set_width(p.speed, 200);
    lv_obj_set_style_text_align(p.speed, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(p.speed, W - 268, 34);
    lv_obj_t *u = dash_label(scr, 20, C_DIM, "km/h");
    lv_obj_set_pos(u, W - 60, 112);
    p.rpm = dash_label(scr, 30, C_DIM, "0");
    lv_obj_set_width(p.rpm, 160);
    lv_obj_set_style_text_align(p.rpm, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(p.rpm, W - 228, 162);
    lv_obj_t *ru = dash_label(scr, 17, C_DIM, "rpm");
    lv_obj_set_pos(ru, W - 60, 174);

    /* tänavarežiim: suunatuled ekraani äärtes keskkõrgusel, kaugtuled kella ees, läbisõit pöörete all */
    dash_lamps_create(&p.lamps, scr, 16, W - 16 - 52, 16, 280, 40);
    lv_obj_set_pos(p.lamps.o[2], 16, 5);
    lv_obj_set_size(p.lamps.o[2], 38, 30);
    p.odo = dash_label(scr, 20, C_DIM, "");
    lv_obj_set_width(p.odo, 160);
    lv_obj_set_style_text_align(p.odo, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(p.odo, W - 36 - 160, 208);
    lv_obj_set_hidden(p.odo, true);

    /* käik */
    p.gear = dash_label(scr, 230, C_TEXT, "-");
    lv_obj_set_width(p.gear, 300);
    lv_obj_set_style_text_align(p.gear, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(p.gear, W / 2 - 150, 118);

    /* alumine osa: eraldusjooned, segmentribad, ruudustik */
    dash_box(scr, 236, 396, 2, 190, G_DIM, 0);
    dash_box(scr, W - 238, 396, 2, 190, G_DIM, 0);
    stack_create(&p.st[0], scr, 40, false);
    stack_create(&p.st[1], scr, 140, false);
    stack_create(&p.st[2], scr, W - 120, true);

    const int gx = 250, gw = W - 500, cw = gw / 3, ch = 96, gy = 392;
    for (size_t i = 0; i < N_GRID; i++) {
        cell_t *c = &p.cells[i];
        c->alarm = -1;
        lv_obj_t *cell = dash_box(scr, gx + (i % 3) * cw, gy + (i / 3) * ch, cw, ch, C_BG, 0);
        lv_obj_set_style_bg_opa(cell, LV_OPA_TRANSP, 0);
        c->val = dash_value_with_unit(cell, 46, C_TEXT, "", -30, 6);
        c->unit = lv_obj_get_child(lv_obj_get_parent(c->val), 1);
        lv_label_set_text(c->val, "--");
        c->lbl = dash_label(cell, 15, C_DIM, "");
        lv_obj_align(c->lbl, LV_ALIGN_BOTTOM_MID, 0, -8);
    }
}

/* näidud (telefonist valitud või vaikimisi) siltidele ja skaalale */
static void apply_tiles(void)
{
    p.rev = tiles_rev();
    for (int i = 0; i < 3; i++) {
        vstack_t *s = &p.st[i];
        s->cfg = tiles_get(TG_RACE2_STACK, i);
        lv_label_set_text(s->cap, s->cfg.label);
        s->lit = s->alarm = -1;
        if (!s->tick[0]) continue;
        int minor, k = 0;
        const float lo = s->cfg.bar_min, hi = s->cfg.bar_max, step = dash_nice_step(hi - lo, 4, &minor);
        for (float v = ceilf(lo / step - 1e-3f) * step; v <= hi + step * 1e-3f && k < 6; v += step, k++) {
            char t[12];
            snprintf(t, sizeof(t), "%.4g", fabsf(v) < step * 1e-3f ? 0.0 : (double)v);
            lv_label_set_text(s->tick[k], t);
            lv_obj_set_y(s->tick[k], ST_TOP + (int)((1.0f - (v - lo) / (hi - lo)) * ST_LEN) - 12);
        }
        for (; k < 6; k++) lv_label_set_text(s->tick[k], "");
    }
    for (int i = 0; i < N_GRID; i++) {
        cell_t *c = &p.cells[i];
        c->cfg = tiles_get(TG_RACE2_GRID, i);
        lv_label_set_text(c->lbl, c->cfg.label);
        lv_label_set_text(c->unit, c->cfg.unit);
        c->alarm = -1;
    }
}

static void update(const dash_state_t *s)
{
    char buf[16];
    if (p.rev != tiles_rev()) apply_tiles();
    float rpm = s->rpm;
    if (s->rev_limit != p.rev_limit) {
        p.rev_limit = s->rev_limit;
        paint_off();
    }

    int lit = (int)(rpm / DASH_RPM_MAX * N_SEG + 0.5f);
    for (int i = 0; i < N_SEG; i++) {
        int r = seg_rpm(i);
        int8_t st = 0;
        if (i < lit) {
            if (r > p.rev_limit) st = 3;   /* pöördepiirist edasi püsivalt punane */
            else if (s->flashing) st = s->blink_fast ? 4 : 0;
            else st = r >= g_set.shift_start ? 2 : 1;
        }
        if (st != p.seg_st[i]) {
            lv_color_t c = st == 1 ? G_LINE : st == 2 ? C_YELLOW : st == 3 ? C_RED : st == 4 ? C_BLUE
                         : r > p.rev_limit ? C_LIMIT : C_SEG_OFF;
            lv_obj_set_style_bg_color(p.segs[i], c, 0);
            p.seg_st[i] = st;
        }
    }

    dash_gear_text(s, buf, sizeof(buf));
    dash_set_text_if(p.gear, p.gear_txt, sizeof(p.gear_txt), buf);
    int8_t gs = s->flashing ? (s->blink_fast ? 2 : 1) : 0;
    if (gs != p.glow_st) {
        /* 0 sinine (tavaline), 1 punane, 2 tugev sinine (shift) */
        int c = gs == 2 ? 2 : gs == 1 ? 1 : 0;
        lv_image_set_src(p.glow, &s_glow_img[c]);
        p.glow_st = gs;
    }
    snprintf(buf, sizeof(buf), "%d", s->d.valid[SIG_SPEED] ? (int)(s->d.v[SIG_SPEED] + 0.5f) : 0);
    dash_set_text_if(p.speed, p.speed_txt, sizeof(p.speed_txt), buf);
    snprintf(buf, sizeof(buf), "%d", (int)rpm);
    dash_set_text_if(p.rpm, p.rpm_txt, sizeof(p.rpm_txt), buf);

    for (int i = 0; i < 3; i++) stack_update(&p.st[i], s);
    for (size_t i = 0; i < N_GRID; i++) {
        cell_t *c = &p.cells[i];
        dash_fmt(s, &c->cfg, buf, sizeof(buf));
        dash_set_text_if(c->val, c->last, sizeof(c->last), buf);
        int8_t al = dash_sig_alarm(s, c->cfg.sig) && s->blink;
        if (al != c->alarm) {
            lv_obj_set_style_text_color(c->val, al ? C_RED : C_TEXT, 0);
            lv_obj_set_style_text_color(c->lbl, al ? C_RED : C_DIM, 0);
            c->alarm = al;
        }
    }
    dash_flags_update(&p.flags, s);
    dash_lamps_update(&p.lamps, s);
    dash_odo_update(p.odo, p.odo_txt, sizeof(p.odo_txt));
}

const dash_page_t page_street = { "RACE 2", 400, create, update, NULL, NULL, 938, 4, 16, 4, 856, 4, 50 };
