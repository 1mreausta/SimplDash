/* ÖÖ: öiseks tänavasõiduks – ainult kiirus ja käik tumepunasena, et silmad ei pimestuks.
 *   üleval 5 shift-tuld (süttivad shift_start → shift_flash, siis vilguvad), all vesi · õlirõhk · aku.
 *   Tänavarežiimis lisaks (samuti punased): kaugtuli, suunatuled ja CHECK ENGINE.
 *   Hoiatuse korral läheb vastav väärtus heledaks (hoiatusriba tuleb nagu teisteski vaadetes). */
#include <stdio.h>
#include <string.h>
#include "dash_common.h"

#define N_DOT  5
#define N_ON   lv_color_hex(0xB3241F)   /* põhitekst */
#define N_LOW  lv_color_hex(0x5C1512)   /* ühikud, lisaväärtused */
#define N_OFF  lv_color_hex(0x2A0707)   /* kustunud tuli */
#define N_HOT  lv_color_hex(0xFF3B30)   /* hoiatus / vilkuv tuli */

#define N_INFO 3

static struct {
    lv_obj_t   *dot[N_DOT], *speed, *gear, *info[N_INFO], *cel;
    dash_lamps_t lamps;
    int8_t      cel_on, road;
    dash_tile_t cfg[N_INFO];
    int8_t      dot_on[N_DOT], info_hot[N_INFO];
    char        t_speed[8], t_gear[4], t_info[N_INFO][40];
    uint32_t    rev;      /* näitude valik (tiles_rev) */
} p;

static lv_obj_t *centered(lv_obj_t *scr, int font, lv_color_t c, int x, int y, int w)
{
    lv_obj_t *l = dash_label(scr, font, c, "");
    lv_obj_set_width(l, w);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(l, x, y);
    return l;
}

static void create(lv_obj_t *scr)
{
    for (int i = 0; i < N_DOT; i++) {
        p.dot[i] = dash_box(scr, W / 2 - 2 * 60 + i * 60 - 14, 30, 28, 28, N_OFF, LV_RADIUS_CIRCLE);
        p.dot_on[i] = 0;
    }
    p.speed = centered(scr, 240, N_ON, W / 2 - 300, 120, 600);
    lv_label_set_text(centered(scr, 30, N_LOW, W / 2 - 300, 380, 600), "km/h");
    p.gear = centered(scr, 140, N_ON, 780, 190, 200);
    /* tänavarežiim: kaugtuli vasakul, nooled shift-tulede kõrval, CHECK ENGINE paremal */
    dash_lamps_create(&p.lamps, scr, W / 2 - 150 - 52, W / 2 + 150, 50, 24, 40);
    dash_lamps_tint(&p.lamps, N_ON, N_OFF);
    p.cel = dash_label(scr, 20, N_OFF, "CHECK ENGINE");
    lv_obj_set_pos(p.cel, W - 50 - 130, 32);
    p.cel_on = -1;
    p.road = -1;
    for (int i = 0; i < N_INFO; i++) {
        p.info[i] = centered(scr, 30, N_LOW, 112 + i * 270, 520, 260);
        p.info_hot[i] = -1;
    }
}

static void update(const dash_state_t *s)
{
    char buf[16];
    /* shift-tuled: shift_start..shift_flash süttivad järjest, flash'i ajal kõik vilguvad */
    int span = g_set.shift_flash - g_set.shift_start, n = 0;
    if (s->rpm >= g_set.shift_start && span > 0) n = 1 + (int)((s->rpm - g_set.shift_start) * (N_DOT - 1) / span);
    if (n > N_DOT) n = N_DOT;
    for (int i = 0; i < N_DOT; i++) {
        int8_t st = s->flashing ? (s->blink_fast ? 2 : 0) : i < n ? 1 : 0;
        if (st != p.dot_on[i]) {
            lv_obj_set_style_bg_color(p.dot[i], st == 2 ? N_HOT : st == 1 ? N_ON : N_OFF, 0);
            p.dot_on[i] = st;
        }
    }
    snprintf(buf, sizeof(buf), "%d", s->d.valid[SIG_SPEED] ? (int)(s->d.v[SIG_SPEED] + 0.5f) : 0);
    dash_set_text_if(p.speed, p.t_speed, sizeof(p.t_speed), buf);
    dash_gear_text(s, buf, sizeof(buf));
    dash_set_text_if(p.gear, p.t_gear, sizeof(p.t_gear), buf);
    dash_lamps_update(&p.lamps, s);
    int8_t road = g_set.road_mode != 0;
    if (road != p.road) {
        lv_obj_set_hidden(p.cel, !road);
        p.road = road;
    }
    if (road) {
        /* sama reegel nagu hoiatus "ECU viga" (alarms.c) */
        int8_t cel = !s->stale && s->d.valid[SIG_ERROR_CODE] && s->d.v[SIG_ERROR_CODE] != 0;
        if (cel != p.cel_on) {
            lv_obj_set_style_text_color(p.cel, cel ? N_ON : N_OFF, 0);
            p.cel_on = cel;
        }
    }
    if (p.rev != tiles_rev()) {
        p.rev = tiles_rev();
        for (int i = 0; i < N_INFO; i++) {
            p.cfg[i] = tiles_get(TG_NIGHT, i);
            if (!tiles_custom(TG_NIGHT, i)) p.cfg[i].label = "";   /* vaikenäidud on tuttavad: silti pole */
            p.info_hot[i] = -1;
        }
    }
    for (int i = 0; i < N_INFO; i++) {
        char v[12], t[40];
        dash_fmt(s, &p.cfg[i], v, sizeof(v));
        snprintf(t, sizeof(t), "%s%s%s%s%s", p.cfg[i].label, p.cfg[i].label[0] ? " " : "", v,
                 strncmp(p.cfg[i].unit, "°", 2) ? " " : "", p.cfg[i].unit);
        dash_set_text_if(p.info[i], p.t_info[i], sizeof(p.t_info[i]), t);
        int8_t hot = dash_sig_alarm(s, p.cfg[i].sig);
        if (hot != p.info_hot[i]) {
            lv_obj_set_style_text_color(p.info[i], hot ? N_HOT : N_LOW, 0);
            p.info_hot[i] = hot;
        }
    }
}

/* kell ja GPS peidus (vähem valgust), DEMO märk vasakul üleval */
const dash_page_t page_night = { "ÖÖ", 80, create, update, NULL, NULL, -1, 0, -1, 0, 16, 4 };
