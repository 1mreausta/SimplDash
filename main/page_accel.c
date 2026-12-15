/*
 * Vaade KIIRENDUS: 0–100 aja mõõtmine GPS-kiiruse järgi (nähtav ainult GPS-iga) koos drag-foorituledega.
 * Peatu ≥ 1 s → stage-tuled, kollased süttivad 0,5 s kaupa, siis roheline. Aeg jookseb rohelisest
 * (sisaldab reaktsiooniaega, nagu kiirendusrajal); liikumine enne rohelist = valestart (punane).
 * Režiimid (nupp, jääb meelde): 0–100 km/h (vaheaeg 0–60) või 400 m (vaheaeg 0–100, lõpukiirus);
 * distants arvutatakse GPS-kiirusest. Ajad interpoleeritakse GPS-mõõtmiste vahel, seega täpsus on parem kui GPS-i uuendusintervall.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "dash_common.h"
#include "gps_pages.h"

#define N_HIST 8      /* VIIMASED: 2 veergu × 4 */
#define N_SEG  48      /* pöörete riba segmendid (kiiruse riba asemel) */
#define SEG_X  170
#define SEG_W  630
#define SEG_Y  358
#define SEG_H  46

enum { ST_NOFIX, ST_WAIT, ST_READY, ST_RUN, ST_DONE, ST_FOUL };

#define TREE_STEP_US  500000                 /* kollaste vahe */
#define TREE_GREEN_US (4 * TREE_STEP_US)     /* roheline 3 kollase järel */
#define TREE_HOLD_US  5000000                /* kui rohelise järel ei sõideta, alustatakse uuesti */

static struct {
    /* mõõtmine */
    int      st;
    uint32_t last_sample;
    int64_t  t_prev, still_since, t_start, t_split, t_tree;
    float    v_prev;
    struct {                     /* tulemused režiimi kaupa: [0] 0–100, [1] 400 m */
        float result, split, best, trap;   /* trap = lõpukiirus (400 m) */
        float hist[N_HIST];
        int   n_hist;
    } r[2];
    float    react;              /* reaktsiooniaeg (s), valestardil negatiivne */
    float    dist;               /* 400 m: läbitud distants (m) */
    int8_t   mode_shown;
    /* ekraan */
    lv_obj_t *bulb[6][2];   /* pre-stage, stage, 3 kollast, roheline; punane eraldi */
    lv_obj_t *red[2];
    int8_t   bulb_on[7];
    lv_obj_t *time, *status, *seg[N_SEG], *speed, *rpm, *split_v, *best_v, *hist_l[2], *title, *split_t, *mode_b, *dbar, *dist_l;
    char     t_dist[12];
    int8_t   seg_st[N_SEG];
    int      seg_rl, seg_ss;   /* pöördepiir ja shift_start, millega segmendid on värvitud */
    char     t_time[16], t_status[48], t_speed[16], t_rpm[16], t_split_v[16], t_best_v[16], t_hist[2][64];
    int8_t   status_col;
} p;

/* hetk, mil kiirus ületas target-i (lineaarne interpolatsioon kahe mõõtmise vahel) */
static int64_t interp_t(int64_t t0, float v0, int64_t t1, float v1, float target)
{
    double f = v1 > v0 ? (target - v0) / (double)(v1 - v0) : 1.0;
    f = f < 0 ? 0 : f > 1 ? 1 : f;
    return t0 + (int64_t)(f * (double)(t1 - t0));
}

#define DRAG_M 400.0f
static int mode(void) { return g_set.accel_mode ? 1 : 0; }

float accel_dist_step(float *dist, float v0, float v1, float dt, float target)
{
    float d0 = *dist, seg = (v0 + v1) / 2 / 3.6f * dt;
    *dist = d0 + seg;
    if (d0 >= target || *dist < target || seg <= 0) return -1;
    /* kiirus muutub lõigul lineaarselt → distants on aja ruutfunktsioon; lahenda d0 + v0·x·dt + (v1−v0)·x²·dt/2 = target */
    float a = (v1 - v0) / 3.6f * dt / 2, b = v0 / 3.6f * dt, c = d0 - target;
    float x = fabsf(a) < 1e-6f ? -c / b : (-b + sqrtf(b * b - 4 * a * c)) / (2 * a);
    return x < 0 ? 0 : x > 1 ? 1 : x;
}

static void finish(float res, float trap)
{
    __typeof__(p.r[0]) *R = &p.r[mode()];
    R->result = res;
    R->trap = trap;
    if (R->best <= 0 || res < R->best) R->best = res;
    memmove(&R->hist[1], &R->hist[0], sizeof(float) * (N_HIST - 1));
    R->hist[0] = res;
    if (R->n_hist < N_HIST) R->n_hist++;
    p.st = ST_DONE;
}

static void go_ready(int64_t t)
{
    p.st = ST_READY;
    p.t_tree = t;
}

static void background(const dash_state_t *s)
{
    const gps_data_t *g = &s->gps;
    if (!g->fix) {
        if (p.st != ST_DONE) p.st = ST_NOFIX;
        p.last_sample = g->samples;
        return;
    }
    if (g->samples == p.last_sample) return;   /* uut mõõtmist pole */
    float v = g->speed_kmh;
    int64_t t = g->sample_us;
    bool have_prev = p.last_sample != 0 && p.t_prev != 0;
    p.last_sample = g->samples;

    /* usutavus: mõõtmiste vahe ≤ 0,5 s ja kiirendus ≤ DASH_ACCEL_MAX_KMHS (nt GPS-i hüpe) */
    float dt = have_prev ? (t - p.t_prev) / 1e6f : 0;
    bool plausible = have_prev && dt > 0 && dt <= 0.5f && (v - p.v_prev) / dt <= DASH_ACCEL_MAX_KMHS;

    if (v < DASH_ACCEL_START_KMH) {
        if (!p.still_since) p.still_since = t;
    } else {
        p.still_since = 0;
    }

    switch (p.st) {
    case ST_NOFIX:
    case ST_WAIT:
    case ST_DONE:
    case ST_FOUL:
        if (p.st == ST_NOFIX) p.st = ST_WAIT;
        if (p.still_since && t - p.still_since >= 1000000) go_ready(t);
        break;
    case ST_READY:
        if (v >= DASH_ACCEL_START_KMH) {
            if (!plausible) {
                p.st = ST_WAIT;                      /* hüpe – ei ole päris start */
                break;
            }
            int64_t t_move = interp_t(p.t_prev, p.v_prev, t, v, DASH_ACCEL_START_KMH);
            int64_t t_green = p.t_tree + TREE_GREEN_US;
            p.react = (t_move - t_green) / 1e6f;
            if (t_move < t_green) {
                p.st = ST_FOUL;                      /* liikus enne rohelist */
            } else {
                p.t_start = t_green;                 /* aeg jookseb rohelisest */
                p.t_split = 0;
                p.dist = 0;
                p.r[mode()].split = 0;
                p.st = ST_RUN;
            }
        } else if (t - p.t_tree > TREE_GREEN_US + TREE_HOLD_US) {
            go_ready(t);                             /* ei sõitnud – uus start */
        }
        break;
    case ST_RUN: {
        if (!plausible) {
            p.st = ST_WAIT;                          /* GPS-i hüpe või katkestus mõõtmise ajal */
            break;
        }
        /* vaheaeg: 0–100 režiimis 0–60, 400 m režiimis 0–100 */
        float vs = mode() ? DASH_ACCEL_TARGET : DASH_ACCEL_SPLIT;
        if (!p.t_split && v >= vs) {
            p.t_split = interp_t(p.t_prev, p.v_prev, t, v, vs);
            p.r[mode()].split = (p.t_split - p.t_start) / 1e6f;
        }
        float f = mode() ? accel_dist_step(&p.dist, p.v_prev, v, dt, DRAG_M) : -1;
        if (!mode() && v >= DASH_ACCEL_TARGET) {
            int64_t te = interp_t(p.t_prev, p.v_prev, t, v, DASH_ACCEL_TARGET);
            finish((te - p.t_start) / 1e6f, 0);
        } else if (f >= 0) {
            int64_t te = p.t_prev + (int64_t)(f * (t - p.t_prev));
            finish((te - p.t_start) / 1e6f, p.v_prev + f * (v - p.v_prev));
        } else if (v < DASH_ACCEL_START_KMH) {
            go_ready(t);                             /* katkestatud */
        } else if (t - p.t_start > 30000000) {
            p.st = ST_WAIT;                          /* liiga kaua */
        }
        break;
    }
    }
    p.t_prev = t;
    p.v_prev = v;
}

void accel_seed_history(const float *times, int n, float split)
{
    __typeof__(p.r[0]) *R = &p.r[0];
    if (R->n_hist || n <= 0) return;
    if (n > N_HIST) n = N_HIST;
    for (int i = 0; i < n; i++) {
        R->hist[i] = times[i];
        if (R->best <= 0 || times[i] < R->best) R->best = times[i];
    }
    R->n_hist = n;
    R->result = times[0];
    R->split = split;
}

static void on_reset(lv_event_t *e)
{
    (void)e;
    memset(&p.r[mode()], 0, sizeof(p.r[0]));   /* nullib ainult praeguse režiimi */
    if (p.st == ST_DONE || p.st == ST_FOUL) p.st = ST_WAIT;
}

static void on_mode(lv_event_t *e)
{
    (void)e;
    g_set.accel_mode = !mode();
    settings_changed();
    if (p.st == ST_RUN || p.st == ST_DONE) p.st = ST_WAIT;
}

static void create(lv_obj_t *scr)
{
    /* foorituled vasakul (x 20..150): 2 veergu, pre-stage ja stage väikesed, siis 3 kollast, roheline, punane */
    dash_box(scr, 20, 40, 130, 546, C_PANEL, 14);
    static const int BY[7] = { 90, 150, 232, 306, 380, 454, 528 };
    for (int r = 0; r < 7; r++) {
        int rad = r < 2 ? 14 : 26;
        for (int c = 0; c < 2; c++) {
            lv_obj_t *b = dash_box(scr, 55 + c * 60 - rad, BY[r] - rad, 2 * rad, 2 * rad, C_OFF, LV_RADIUS_CIRCLE);
            if (r < 6) p.bulb[r][c] = b;
            else p.red[c] = b;
        }
        p.bulb_on[r] = -1;
    }
    static const char *const TL[2] = { "PRE-STAGE", "STAGE" };
    for (int i = 0; i < 2; i++) {
        lv_obj_t *l = dash_label(scr, 16, C_DIM, TL[i]);
        lv_obj_set_width(l, 130);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(l, 20, 54 + i * 60);
    }

    const int cx = 170 + (W - 170) / 2;   /* sisu keskkoht fooritulede kõrval */
    p.title = dash_label(scr, 30, C_DIM, "");
    lv_obj_set_width(p.title, 400);
    lv_obj_set_style_text_align(p.title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(p.title, cx - 200, 8);
    p.mode_shown = -1;
    /* 400 m: läbitud distants (riba suure aja kohal + meetrid) */
    p.dbar = dash_bar(scr, 620, 10, false);
    lv_obj_set_pos(p.dbar, cx - 360, 62);
    p.dist_l = dash_label(scr, 30, C_TEXT, "0 m");
    lv_obj_set_width(p.dist_l, 110);
    lv_obj_set_style_text_align(p.dist_l, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(p.dist_l, cx + 360 - 110, 48);

    p.time = dash_label(scr, 190, C_TEXT, "0.00");
    lv_obj_set_width(p.time, 700);
    lv_obj_set_style_text_align(p.time, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(p.time, cx - 350, 70);

    p.status = dash_label(scr, 30, C_DIM, "");
    lv_obj_set_width(p.status, 820);
    lv_obj_set_style_text_align(p.status, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(p.status, cx - 410, 300);
    p.status_col = -1;

    /* pöörete riba: sinine, alates "Kollane / esimene tuli" kollane, üle pöördepiiri punane; "Vaheta käiku" vilgub */
    const int gap = 3, sw = (SEG_W - (N_SEG - 1) * gap) / N_SEG;
    for (int i = 0; i < N_SEG; i++) {
        p.seg[i] = dash_box(scr, SEG_X + i * (sw + gap), SEG_Y, sw, SEG_H, C_OFF, 2);
        p.seg_st[i] = -1;
    }
    p.seg_rl = p.seg_ss = -1;
    p.speed = dash_label(scr, 30, C_TEXT, "0");
    lv_obj_set_width(p.speed, 180);
    lv_obj_set_style_text_align(p.speed, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(p.speed, W - 220, SEG_Y - 10);
    p.rpm = dash_label(scr, 30, C_ACCENT, "0");
    lv_obj_set_width(p.rpm, 180);
    lv_obj_set_style_text_align(p.rpm, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(p.rpm, W - 220, SEG_Y + 22);

    lv_obj_t *b1 = dash_panel(scr, 170, 200, "");
    p.split_t = lv_obj_get_child(b1, 0);
    p.split_v = dash_label(b1, 64, C_TEXT, "--");
    lv_obj_align(p.split_v, LV_ALIGN_BOTTOM_RIGHT, -14, -10);
    lv_obj_t *b2 = dash_panel(scr, 382, 200, "PARIM");
    p.best_v = dash_label(b2, 64, C_YELLOW, "--");
    lv_obj_align(p.best_v, LV_ALIGN_BOTTOM_RIGHT, -14, -10);
    lv_obj_t *b3 = dash_panel(scr, 594, 222, "VIIMASED");
    for (int c = 0; c < 2; c++) {
        p.hist_l[c] = dash_label(b3, 22, C_TEXT, "");
        lv_obj_set_pos(p.hist_l[c], 14 + c * 104, 30);
    }

    p.mode_b = lv_obj_get_child(dash_button(scr, "", 828, 430, 184, 72, on_mode, NULL), 0);
    dash_button(scr, "NULLI", 828, 514, 184, 72, on_reset, NULL);
}

static void update(const dash_state_t *s)
{
    char buf[96];
    float v = s->gps.fix ? s->gps.speed_kmh : 0;
    const int m = mode();
    __typeof__(p.r[0]) *R = &p.r[m];
    if (m != p.mode_shown) {
        lv_label_set_text(p.title, m ? "400 m" : "0–100 km/h");
        lv_label_set_text(p.split_t, m ? "0–100 km/h" : "0–60 km/h");
        lv_label_set_text(p.mode_b, m ? "VAHETA: 0–100" : "VAHETA: 400 m");
        lv_obj_set_hidden(p.dbar, !m);
        lv_obj_set_hidden(p.dist_l, !m);
        p.mode_shown = (int8_t)m;
    }

    /* suur aeg: mõõtmise ajal jookseb, muidu viimane tulemus */
    if (p.st == ST_RUN) dash_fmt_time((s->now_us - p.t_start) / 1e6f, false, buf, 16);
    else dash_fmt_time(R->result, false, buf, 16);
    dash_set_text_if(p.time, p.t_time, sizeof(p.t_time), buf);
    if (m) {
        float d = p.st == ST_RUN ? p.dist : p.st == ST_DONE ? DRAG_M : 0;
        d = d > DRAG_M ? DRAG_M : d;
        dash_bar_set(p.dbar, d, 0, DRAG_M);
        snprintf(buf, 16, "%d m", (int)d);
        dash_set_text_if(p.dist_l, p.t_dist, sizeof(p.t_dist), buf);
    }

    /* foorituled: 0 pre-stage, 1 stage, 2..4 kollased, 5 roheline, 6 punane */
    int64_t el = p.st == ST_READY ? s->now_us - p.t_tree : -1;
    bool green = (p.st == ST_READY && el >= TREE_GREEN_US) || p.st == ST_RUN;
    int8_t bl[7] = { p.st == ST_READY || p.st == ST_FOUL, p.st == ST_READY || p.st == ST_FOUL,
                      el >= TREE_STEP_US && !green, el >= 2 * TREE_STEP_US && !green, el >= 3 * TREE_STEP_US && !green,
                      green, p.st == ST_FOUL };
    static const uint32_t ON[7] = { 0xFFE8A0, 0xFFE8A0, 0xFFB21F, 0xFFB21F, 0xFFB21F, 0x22E06B, 0xFF3B3B };
    static const uint32_t OFF[7] = { 0x1D1F22, 0x1D1F22, 0x2A1E06, 0x2A1E06, 0x2A1E06, 0x06261A, 0x2A0909 };
    for (int r = 0; r < 7; r++) {
        if (bl[r] == p.bulb_on[r]) continue;
        for (int c = 0; c < 2; c++)
            lv_obj_set_style_bg_color(r < 6 ? p.bulb[r][c] : p.red[c], lv_color_hex(bl[r] ? ON[r] : OFF[r]), 0);
        p.bulb_on[r] = bl[r];
    }

    static const char *TXT[] = { "OOTAN GPS SIGNAALI", "PEATU – ootan seismist",
                                 "VALMIS – oota rohelist", "MÕÕDAN…", "TULEMUS", "VALESTART" };
    static const uint32_t COL[] = { 0xFFD21F, 0x7D8794, 0xFFB21F, 0xFFD21F, 0x00D4FF, 0xFF3B3B };
    int8_t sc = p.st == ST_READY && green ? 6 : (int8_t)p.st;
    if (sc == 6) snprintf(buf, sizeof(buf), "SÕIDA!");
    else if (p.st == ST_DONE && m) snprintf(buf, sizeof(buf), "%s  ·  %d km/h  ·  reaktsioon %.2f s", TXT[p.st], (int)(R->trap + 0.5f), p.react);
    else if (p.st == ST_DONE || p.st == ST_FOUL) snprintf(buf, sizeof(buf), "%s  ·  reaktsioon %.2f s", TXT[p.st], p.react);
    else snprintf(buf, sizeof(buf), "%s", TXT[p.st]);
    dash_set_text_if(p.status, p.t_status, sizeof(p.t_status), buf);
    if (p.status_col != sc) {
        lv_obj_set_style_text_color(p.status, lv_color_hex(sc == 6 ? 0x22E06B : COL[p.st]), 0);
        lv_obj_set_style_text_color(p.time, p.st == ST_DONE ? C_ACCENT : C_TEXT, 0);
        p.status_col = sc;
    }

    if (s->rev_limit != p.seg_rl || g_set.shift_start != p.seg_ss) {
        memset(p.seg_st, -1, sizeof(p.seg_st));   /* värvi uuesti */
        p.seg_rl = s->rev_limit;
        p.seg_ss = g_set.shift_start;
    }
    int lit = (int)(s->rpm / DASH_RPM_MAX * N_SEG + 0.5f);
    for (int i = 0; i < N_SEG; i++) {
        int r = (i + 1) * DASH_RPM_MAX / N_SEG;
        /* 0 kustunud, 1 põleb, 2 vilkumise tume faas */
        int8_t st = i >= lit ? 0 : s->flashing && !s->blink_fast ? 2 : 1;
        if (st == p.seg_st[i]) continue;
        lv_color_t off = r > s->rev_limit ? C_LIMIT : C_OFF;
        lv_color_t on = r > s->rev_limit ? C_RED : r >= g_set.shift_start ? C_YELLOW : C_ACCENT;
        lv_obj_set_style_bg_color(p.seg[i], st == 1 ? on : off, 0);
        p.seg_st[i] = st;
    }
    snprintf(buf, 16, "%d km/h", (int)(v + 0.5f));
    dash_set_text_if(p.speed, p.t_speed, sizeof(p.t_speed), buf);
    snprintf(buf, 16, "%d", (int)s->rpm);
    dash_set_text_if(p.rpm, p.t_rpm, sizeof(p.t_rpm), buf);

    if (R->split > 0) dash_fmt_time(R->split, false, buf, 16);
    else snprintf(buf, 16, "--");
    dash_set_text_if(p.split_v, p.t_split_v, sizeof(p.t_split_v), buf);
    if (R->best > 0) dash_fmt_time(R->best, false, buf, 16);
    else snprintf(buf, 16, "--");
    dash_set_text_if(p.best_v, p.t_best_v, sizeof(p.t_best_v), buf);

    for (int c = 0; c < 2; c++) {
        buf[0] = 0;
        for (int i = c * N_HIST / 2; i < R->n_hist && i < (c + 1) * N_HIST / 2; i++) {
            char t[16];
            dash_fmt_time(R->hist[i], false, t, sizeof(t));
            size_t l = strlen(buf);
            snprintf(buf + l, sizeof(buf) - l, "%s%d.  %s", buf[0] ? "\n" : "", i + 1, t);
        }
        if (!c && !R->n_hist) snprintf(buf, sizeof(buf), "–");
        dash_set_text_if(p.hist_l[c], p.t_hist[c], sizeof(p.t_hist[c]), buf);
    }
}

const dash_page_t page_accel = { "KIIRENDUS", 470, create, update, background, dash_need_gps, 938, 4, 16, 4, 856, 4 };
