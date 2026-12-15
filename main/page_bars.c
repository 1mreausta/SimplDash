/* TULBAD: kuus püsttulpa (suur väärtus kohal, silt all) – ühe pilguga näeb, kas kõik on korras.
 *   Hoiatuse korral läheb tulp koos väärtusega punaseks. Üleval pöörete riba (sinine → kollane shift_start-ist
 *   → punane pöördepiiril, vahetamise hetkel vilgub), selle all pöörded, käik ja kiirus. */
#include <stdio.h>
#include <string.h>
#include "dash_common.h"

static const dash_tile_t COLS[] = DASH_BARS;
#define N_COL (int)(sizeof(COLS) / sizeof(COLS[0]))
#define COL_W  90
#define COL_DX 163
#define COL_X0 60
#define BAR_Y  196
#define BAR_H  320

static struct {
    lv_obj_t   *rpm_bar, *rpm, *gear, *speed, *bar[N_COL], *val[N_COL];
    dash_tile_t cfg[N_COL];
    int8_t      hot[N_COL], rpm_col;
    char        t_rpm[8], t_gear[4], t_speed[12], t_val[N_COL][16];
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
    p.rpm_bar = dash_bar(scr, W - 80, 40, false);
    lv_obj_set_pos(p.rpm_bar, 40, 30);
    lv_obj_set_style_radius(p.rpm_bar, 8, 0);
    lv_obj_set_style_radius(p.rpm_bar, 8, LV_PART_INDICATOR);
    p.rpm_col = -1;
    p.rpm = dash_label(scr, 40, C_TEXT, "");
    lv_obj_set_pos(p.rpm, 40, 80);
    p.gear = centered(scr, 64, C_TEXT, W / 2 - 60, 72, 120);
    p.speed = dash_label(scr, 40, C_TEXT, "");
    lv_obj_set_width(p.speed, 300);
    lv_obj_set_style_text_align(p.speed, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(p.speed, W - 40 - 300, 80);
    for (int i = 0; i < N_COL; i++) {
        const int cx = COL_X0 + i * COL_DX + COL_W / 2;
        p.cfg[i] = dash_units(COLS[i]);
        p.val[i] = centered(scr, 40, C_TEXT, cx - 80, BAR_Y - 52, 160);
        p.bar[i] = dash_bar(scr, COL_W, BAR_H, true);
        lv_obj_set_pos(p.bar[i], cx - COL_W / 2, BAR_Y);
        lv_obj_set_style_radius(p.bar[i], 10, 0);
        lv_obj_set_style_radius(p.bar[i], 10, LV_PART_INDICATOR);
        char buf[48];
        snprintf(buf, sizeof(buf), p.cfg[i].unit[0] ? "%s · %s" : "%s", p.cfg[i].label, p.cfg[i].unit);
        lv_label_set_text(centered(scr, 20, C_DIM, cx - 80, BAR_Y + BAR_H + 14, 160), buf);
        p.hot[i] = -1;
    }
}

static void update(const dash_state_t *s)
{
    char buf[16];
    /* pöörded */
    dash_bar_set(p.rpm_bar, s->rpm, 0, DASH_RPM_MAX);
    const int rl = s->rev_limit > 0 ? s->rev_limit : DASH_RPM_MAX;
    /* vahetamise hetkel vilgub sinisena nagu teistes vaadetes */
    int8_t col = s->flashing ? (s->blink_fast ? 0 : 3) : s->rpm >= rl ? 2 : s->rpm >= g_set.shift_start ? 1 : 0;
    if (col != p.rpm_col) {
        static const uint32_t C[] = { 0x00D4FF, 0xFFD21F, 0xFF2D2D, 0x1A1E24 };
        lv_obj_set_style_bg_color(p.rpm_bar, lv_color_hex(C[col]), LV_PART_INDICATOR);
        p.rpm_col = col;
    }
    snprintf(buf, sizeof(buf), "%d", (int)s->rpm);
    dash_set_text_if(p.rpm, p.t_rpm, sizeof(p.t_rpm), buf);
    dash_gear_text(s, buf, sizeof(buf));
    dash_set_text_if(p.gear, p.t_gear, sizeof(p.t_gear), buf);
    snprintf(buf, sizeof(buf), "%d km/h", s->d.valid[SIG_SPEED] ? (int)(s->d.v[SIG_SPEED] + 0.5f) : 0);
    dash_set_text_if(p.speed, p.t_speed, sizeof(p.t_speed), buf);

    /* tulbad */
    for (int i = 0; i < N_COL; i++) {
        dash_fmt(s, &p.cfg[i], buf, sizeof(buf));
        dash_set_text_if(p.val[i], p.t_val[i], sizeof(p.t_val[i]), buf);
        if (s->d.valid[p.cfg[i].sig]) dash_bar_set(p.bar[i], dash_tile_value(s, &p.cfg[i]), p.cfg[i].bar_min, p.cfg[i].bar_max);
        else dash_bar_set(p.bar[i], 0, 0, 1);
        int8_t hot = dash_sig_alarm(s, p.cfg[i].sig);
        if (hot != p.hot[i]) {
            lv_obj_set_style_bg_color(p.bar[i], hot ? C_RED : C_ACCENT, LV_PART_INDICATOR);
            lv_obj_set_style_text_color(p.val[i], hot ? C_RED : C_TEXT, 0);
            p.hot[i] = hot;
        }
    }
}

const dash_page_t page_bars = { "TULBAD", 76, create, update, NULL, NULL, -1, 0, -1, 0, 16, 4 };
