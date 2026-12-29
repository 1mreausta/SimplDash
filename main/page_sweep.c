/*
 * Vaade KIIRUS: suur kaartahhomeeter keskel, kiirus ja pöörded selle sees,
 * käik all keskel, 3 + 3 näidikut külgedel.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "dash_common.h"

#define CX     (W / 2)
#define CY     358      /* sisu (kaar, näidikud, käik) ekraani keskel: üleval ja all sama palju ruumi */
#define R      284
#define ARC_W  44
#define ROT    150      /* kaar algab vasakult alt */
#define SWEEP  240

#define N_SEG     (DASH_RPM_MAX / 250)   /* segmente kaarel (eraldusjooned iga 250 rpm järel) */
#define SEG_FILLET 4.5f                  /* segmendi nurkade ümarus (px) */

/* Segmendi nurkade ümardus: iga eraldusjoone juures 4 nurka (2 külge × sise- ja välisserv), kaare otstes 2.
 * Nurka joonistatakse taustavärviga "täide" – ruut miinus veerandring. LVGL-i kolmnurgad on täispiksli
 * täpsusega (ujukomata) ja jätsid valgustatud segmendile sakke, seega arvutatakse iga nurga katvus
 * (4×4 alamproovi pikslis) käivitusel väikeseks A8-maskiks ja joonistatakse see taustavärviga. */
#define FIL_N  ((N_SEG + 1) * 4)
#define FIL_SZ 16   /* ≥ 2·SEG_FILLET·√2 + 3 */
static struct {
    uint8_t px[FIL_SZ * FIL_SZ];
    lv_image_dsc_t img;
    int16_t x, y;
} fil[FIL_N];
static int n_fil;
static int16_t fil_first[N_SEG + 2];   /* eraldusjoone i nurgad: fil[fil_first[i] .. fil_first[i+1]) */

static void fillet_make(float cx, float cy, float e1x, float e1y, float e2x, float e2y)
{
    const float r = SEG_FILLET;
    __typeof__(fil[0]) *f = &fil[n_fil++];
    f->x = (int16_t)floorf(cx) - FIL_SZ / 2;
    f->y = (int16_t)floorf(cy) - FIL_SZ / 2;
    for (int py = 0; py < FIL_SZ; py++)
        for (int px = 0; px < FIL_SZ; px++) {
            int n = 0;
            for (int sy = 0; sy < 4; sy++)
                for (int sx = 0; sx < 4; sx++) {
                    const float dx = f->x + px + (sx + 0.5f) / 4 - cx, dy = f->y + py + (sy + 0.5f) / 4 - cy;
                    const float a = dx * e1x + dy * e1y, b = dx * e2x + dy * e2y;   /* nurga teljed */
                    if (a >= -0.5f && b >= -0.5f && a < r && b < r && (r - a) * (r - a) + (r - b) * (r - b) > r * r) n++;
                }
            f->px[py * FIL_SZ + px] = (uint8_t)(n * 255 / 16);
        }
    f->img.header.magic = LV_IMAGE_HEADER_MAGIC;
    f->img.header.cf = LV_COLOR_FORMAT_A8;
    f->img.header.w = FIL_SZ;
    f->img.header.h = FIL_SZ;
    f->img.header.stride = FIL_SZ;
    f->img.data_size = sizeof(f->px);
    f->img.data = f->px;
}

static void fillets_init(void)
{
    if (n_fil) return;
    for (int i = 0; i <= N_SEG; i++) {
        fil_first[i] = (int16_t)n_fil;
        const float ang = (ROT + (float)SWEEP * i / N_SEG) * (float)M_PI / 180;
        const float ux = cosf(ang), uy = sinf(ang), tx = -uy, ty = ux;   /* u väljapoole, t nurga kasvu suunas */
        const float hw = 1.0f;                                           /* pool eraldusjoone laiusest */
        for (int side = -1; side <= 1; side += 2) {
            if ((i == 0 && side < 0) || (i == N_SEG && side > 0)) continue;   /* kaare otsas ainult sissepoole */
            for (int edge = 0; edge < 2; edge++) {
                const float re = edge ? R - ARC_W : R, in = edge ? 1 : -1;     /* e1: serva juurest kaare sisse */
                fillet_make(CX + re * ux + side * hw * tx, CY + re * uy + side * hw * ty,
                            in * ux, in * uy, side * tx, side * ty);
            }
        }
    }
    fil_first[N_SEG + 1] = (int16_t)n_fil;
}

static void sep_draw(lv_event_t *e)
{
    const int i = (int)(intptr_t)lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_draw_image_dsc_t d;
    lv_draw_image_dsc_init(&d);
    d.recolor = C_BG;
    for (int k = fil_first[i]; k < fil_first[i + 1]; k++) {
        d.src = &fil[k].img;
        lv_area_t a = { fil[k].x, fil[k].y, fil[k].x + FIL_SZ - 1, fil[k].y + FIL_SZ - 1 };
        lv_draw_image(layer, &d, &a);
    }
}

static const dash_tile_t TL[] = DASH_SWEEP_LEFT;
static const dash_tile_t TR[] = DASH_SWEEP_RIGHT;
#define N_TL (sizeof(TL) / sizeof(TL[0]))
#define N_TR (sizeof(TR) / sizeof(TR[0]))

static struct {
    lv_obj_t *arc, *band, *scale;
    lv_obj_t *zone[3];                /* kaare taust: tume sinine / kollane / punane tsoon */
    int       zone_yellow;
    lv_scale_section_t *red;
    int32_t   last;
    int8_t    col;
    int       rev_limit;
    lv_obj_t *speed, *rpm, *gear, *gear_box;
    char      speed_txt[8], rpm_txt[8], gear_txt[4];
    int8_t    gear_state;
    dash_tile_obj_t tiles[N_TL + N_TR];
    dash_flags_t flags;
    dash_lamps_t lamps;      /* tänavarežiim: suunatuled, kaugtuled, läbisõit */
    lv_obj_t *odo;
    char      odo_txt[20];
} p;

static lv_style_t st_red_ind, st_red_items;
static const char *TXT[] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", NULL };


/* tsoon [from, to) rpm taustakaarel; tühi tsoon peidetakse */
static void zone_set(lv_obj_t *z, int from, int to)
{
    lv_obj_set_hidden(z, to <= from);
    if (to > from)
        lv_arc_set_bg_angles(z, (int32_t)((float)from / DASH_RPM_MAX * SWEEP), (int32_t)((float)to / DASH_RPM_MAX * SWEEP));
}

static void set_zones(int yellow, int red)
{
    if (red > DASH_RPM_MAX) red = DASH_RPM_MAX;
    if (yellow > red) yellow = red;
    zone_set(p.zone[0], 0, yellow);
    zone_set(p.zone[1], yellow, red);
    zone_set(p.zone[2], red, DASH_RPM_MAX);
}

static void set_limit(int limit)
{
    if (limit >= DASH_RPM_MAX) {
        lv_obj_set_hidden(p.band, true);
        return;
    }
    if (!p.red) {
        p.red = lv_scale_add_section(p.scale);
        lv_scale_set_section_style_indicator(p.scale, p.red, &st_red_ind);
        lv_scale_set_section_style_items(p.scale, p.red, &st_red_items);
    }
    lv_scale_set_section_range(p.scale, p.red, limit, DASH_RPM_MAX);
    lv_arc_set_bg_angles(p.band, (int32_t)((float)limit / DASH_RPM_MAX * SWEEP), SWEEP);
    lv_obj_set_hidden(p.band, false);
}

static void create(lv_obj_t *scr)
{
    lv_style_init(&st_red_ind);
    lv_style_set_line_color(&st_red_ind, C_RED);
    lv_style_set_text_color(&st_red_ind, C_RED);
    lv_style_init(&st_red_items);
    lv_style_set_line_color(&st_red_items, C_RED);

    dash_flags_create(&p.flags, scr, W / 2, 10);

    /* kaar: välisservas punane tsoon, siis näidukaar */
    p.band = dash_arc(scr, CX, CY, R + 8, 6, ROT, SWEEP, lv_color_hex(0x8A1414), C_BG);
    lv_obj_set_style_arc_opa(p.band, LV_OPA_TRANSP, LV_PART_INDICATOR);
    /* taust tsoonide kaupa tumedalt (sinine – kollane alates shift_start – punane alates pöördepiirist), täidetud osa peal praeguse värviga */
    static const uint32_t ZONE_DARK[] = { 0x0B3440, 0x3D330A, 0x400F0F };
    for (int i = 0; i < 3; i++) {
        p.zone[i] = dash_arc(scr, CX, CY, R, ARC_W, ROT, SWEEP, lv_color_hex(ZONE_DARK[i]), C_BG);
        lv_obj_set_style_arc_opa(p.zone[i], LV_OPA_TRANSP, LV_PART_INDICATOR);
    }
    p.arc = dash_arc(scr, CX, CY, R, ARC_W, ROT, SWEEP, C_TRACK, C_ACCENT);
    lv_obj_set_style_arc_opa(p.arc, LV_OPA_TRANSP, LV_PART_MAIN);
    /* kaar segmentideks: taustavärvi jooned iga 250 rpm järel üle kaare laiuse */
    lv_obj_t *seg = lv_scale_create(scr);
    /* jooned ulatuvad kaarest 2 px üle mõlemalt servalt, et pehmendatud serv ei jätaks otsa õhukest riba */
    lv_obj_set_size(seg, 2 * (R + 2), 2 * (R + 2));
    lv_obj_set_pos(seg, CX - R - 2, CY - R - 2);
    lv_scale_set_mode(seg, LV_SCALE_MODE_ROUND_INNER);
    lv_scale_set_range(seg, 0, DASH_RPM_MAX);
    lv_scale_set_total_tick_count(seg, N_SEG + 1);
    lv_scale_set_major_tick_every(seg, 1);
    lv_scale_set_label_show(seg, false);
    lv_scale_set_angle_range(seg, SWEEP);
    lv_scale_set_rotation(seg, ROT);
    lv_obj_set_style_bg_opa(seg, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(seg, 0, 0);
    lv_obj_set_style_pad_all(seg, 0, 0);
    lv_obj_set_style_arc_opa(seg, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_length(seg, ARC_W + 4, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(seg, 2, LV_PART_INDICATOR);
    lv_obj_set_style_line_color(seg, C_BG, LV_PART_INDICATOR);
    lv_obj_set_clickable(seg, false);
    lv_obj_set_scrollable(seg, false);
    fillets_init();
    for (int i = 0; i <= N_SEG; i++) {
        const float a = (ROT + (float)SWEEP * i / N_SEG) * (float)M_PI / 180;
        const int m = FIL_SZ;
        int x0 = CX + (int)lroundf(fminf(R * cosf(a), (R - ARC_W) * cosf(a))) - m;
        int x1 = CX + (int)lroundf(fmaxf(R * cosf(a), (R - ARC_W) * cosf(a))) + m;
        int y0 = CY + (int)lroundf(fminf(R * sinf(a), (R - ARC_W) * sinf(a))) - m;
        int y1 = CY + (int)lroundf(fmaxf(R * sinf(a), (R - ARC_W) * sinf(a))) + m;
        lv_obj_t *o = lv_obj_create(scr);
        lv_obj_remove_style_all(o);
        lv_obj_set_pos(o, x0, y0);
        lv_obj_set_size(o, x1 - x0 + 1, y1 - y0 + 1);
        lv_obj_set_clickable(o, false);
        lv_obj_add_event_cb(o, sep_draw, LV_EVENT_DRAW_MAIN, (void *)(intptr_t)i);
    }

    lv_obj_t *s = lv_scale_create(scr);
    const int sr = R - ARC_W - 6;
    lv_obj_set_size(s, 2 * sr, 2 * sr);
    lv_obj_set_pos(s, CX - sr, CY - sr);
    lv_scale_set_mode(s, LV_SCALE_MODE_ROUND_INNER);
    lv_scale_set_range(s, 0, DASH_RPM_MAX);
    lv_scale_set_total_tick_count(s, DASH_RPM_MAX / 250 + 1);
    lv_scale_set_major_tick_every(s, 4);
    lv_scale_set_label_show(s, true);
    lv_scale_set_text_src(s, TXT);
    lv_scale_set_angle_range(s, SWEEP);
    lv_scale_set_rotation(s, ROT);
    lv_obj_set_style_bg_opa(s, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s, 0, 0);
    lv_obj_set_style_pad_all(s, 0, 0);
    lv_obj_set_style_arc_width(s, 0, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(s, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_length(s, 16, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(s, 4, LV_PART_INDICATOR);
    lv_obj_set_style_line_color(s, C_TEXT, LV_PART_INDICATOR);
    lv_obj_set_style_text_color(s, C_TEXT, LV_PART_INDICATOR);
    lv_obj_set_style_text_font(s, dash_font(34), LV_PART_INDICATOR);
    lv_obj_set_style_pad_radial(s, 6, LV_PART_INDICATOR);
    lv_obj_set_style_length(s, 8, LV_PART_ITEMS);
    lv_obj_set_style_line_width(s, 2, LV_PART_ITEMS);
    lv_obj_set_style_line_color(s, C_DIM, LV_PART_ITEMS);
    lv_obj_set_clickable(s, false);
    lv_obj_set_scrollable(s, false);
    p.scale = s;

    /* keskel: kiirus, ühik, pöörded */
    p.speed = dash_label(scr, 170, C_TEXT, "0");
    lv_obj_set_width(p.speed, 340);
    lv_obj_set_style_text_align(p.speed, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(p.speed, CX - 170, CY - 202);
    lv_obj_t *u = dash_label(scr, 20, C_DIM, "km/h");
    lv_obj_set_width(u, 100);
    lv_obj_set_style_text_align(u, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(u, CX - 50, CY - 22);
    p.rpm = dash_label(scr, 40, C_DIM, "0");
    lv_obj_set_width(p.rpm, 200);
    lv_obj_set_style_text_align(p.rpm, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(p.rpm, CX - 100, CY + 4);

    /* käik */
    p.gear_box = dash_box(scr, CX - 60, CY + 62, 120, 120, C_PANEL, 14);
    lv_obj_set_style_border_color(p.gear_box, C_LINE, 0);
    lv_obj_set_style_border_width(p.gear_box, 2, 0);
    p.gear = dash_label(p.gear_box, 110, C_TEXT, "-");
    lv_obj_center(p.gear);
    p.gear_state = -1;

    /* külgede näidikud */
    const int tw = 200, th = 140, gap = 12, top = CY - 278;
    for (size_t i = 0; i < N_TL; i++) {
        dash_tile_create(&p.tiles[i], &TL[i], scr, 12, top + i * (th + gap), tw, th, 64);
    }
    for (size_t i = 0; i < N_TR; i++) {
        dash_tile_create(&p.tiles[N_TL + i], &TR[i], scr, W - 12 - tw, top + i * (th + gap), tw, th, 64);
    }

    /* tänavarežiim: suunatuled all äärtes, läbisõit all keskel, kaugtuled kella ees */
    dash_lamps_create(&p.lamps, scr, 16, W - 16 - 57, 16, 542, 44);
    lv_obj_set_pos(p.lamps.o[2], 16, 5);
    lv_obj_set_size(p.lamps.o[2], 38, 30);
    p.odo = dash_label(scr, 24, C_DIM, "");
    lv_obj_set_width(p.odo, 240);
    lv_obj_set_style_text_align(p.odo, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(p.odo, CX - 120, 556);
    lv_obj_set_hidden(p.odo, true);

    p.last = -1;
    p.col = -1;
    p.rev_limit = DASH_RPM_MAX - 500;
    set_limit(p.rev_limit);
    p.zone_yellow = g_set.shift_start;
    set_zones(p.zone_yellow, p.rev_limit);
}

static void update(const dash_state_t *s)
{
    char buf[16];
    if (s->rev_limit != p.rev_limit) {
        p.rev_limit = s->rev_limit;
        set_limit(p.rev_limit);
        set_zones(p.zone_yellow, p.rev_limit);
    }
    if (g_set.shift_start != p.zone_yellow) {
        p.zone_yellow = g_set.shift_start;
        set_zones(p.zone_yellow, p.rev_limit);
    }

    float rpm = s->rpm;
    int32_t pm = (int32_t)(rpm / DASH_RPM_MAX * 1000 + 0.5f);
    pm = pm < 0 ? 0 : pm > 1000 ? 1000 : pm;
    if (pm != p.last) {
        lv_arc_set_value(p.arc, pm);
        p.last = pm;
    }
    /* pöördepiiril püsivalt punane (ka siis, kui "vaheta käiku" on madalam ja vilgub) */
    int8_t cid = rpm >= s->rev_limit ? 2 : s->flashing ? (s->blink_fast ? 3 : 2) : rpm >= g_set.shift_start ? 1 : 0;
    if (cid != p.col) {
        static const uint32_t COL[] = { 0x00D4FF, 0xFFD21F, 0xFF2D2D, 0x2F7BFF };
        lv_obj_set_style_arc_color(p.arc, lv_color_hex(COL[cid]), LV_PART_INDICATOR);
        p.col = cid;
    }

    snprintf(buf, sizeof(buf), "%d", s->d.valid[SIG_SPEED] ? (int)(s->d.v[SIG_SPEED] + 0.5f) : 0);
    dash_set_text_if(p.speed, p.speed_txt, sizeof(p.speed_txt), buf);
    snprintf(buf, sizeof(buf), "%d", (int)rpm);
    dash_set_text_if(p.rpm, p.rpm_txt, sizeof(p.rpm_txt), buf);

    dash_gear_text(s, buf, sizeof(buf));
    dash_set_text_if(p.gear, p.gear_txt, sizeof(p.gear_txt), buf);
    int8_t gs = s->flashing ? (s->blink_fast ? 1 : 0) : 0;
    if (gs != p.gear_state) {
        lv_obj_set_style_bg_color(p.gear_box, gs ? C_BLUE : C_PANEL, 0);
        lv_obj_set_style_border_color(p.gear_box, gs ? C_BLUE : C_LINE, 0);
        p.gear_state = gs;
    }

    for (size_t i = 0; i < N_TL + N_TR; i++) dash_tile_update(&p.tiles[i], s);
    dash_flags_update(&p.flags, s);
    dash_lamps_update(&p.lamps, s);
    dash_odo_update(p.odo, p.odo_txt, sizeof(p.odo_txt));
}

const dash_page_t page_sweep = { "KIIRUS", 44, create, update, NULL, NULL, 938, 4, 16, 4, 856, 4, 50 };
