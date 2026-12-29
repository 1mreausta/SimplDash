/* KOKPIT: kaks kandilist "kaart" äärtes (murdjoon: põhi, kaldu, püsti, kaldu, ülemine serv) – vasakul tahhomeeter (0 all → 9000 üleval), paremal spidomeeter (0 all → 300 üleval).
 *   Kaarte sees pöörded ning käik + kiirus, keskel 2 × 5 näidikut ribaga (hoiatuse korral punane).
 *   Üleval keskel olekulipud, tänavarežiimis nende all suunatuled ja kaugtuli. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dash_common.h"

#define LX     360     /* vasaku kaare keskpunkt */
#define RX     664     /* parema kaare keskpunkt */
#define CY     300
#define R      280
#define ARC_W  10
#define BAND_D 13      /* segmendiriba keskjoon: nii palju kontuurist sissepoole */
#define BAND_W 20      /* segmendiriba laius */
#define C_OUTLINE lv_color_hex(0x2A313B)
#define C_SEG_OFF lv_color_hex(0x1A1F26)
#define SPD_MAX 300

#define N_LIST 10

static struct {
    lv_obj_t   *rpm, *gear, *speed, *lbl[N_LIST], *val[N_LIST], *bar[N_LIST];
    uint32_t    rev;      /* näitude valik (tiles_rev) */
    dash_tile_t cfg[N_LIST];
    dash_flags_t flags;
    dash_lamps_t lamps;
    int8_t      hot[N_LIST], col;
    int         rev_limit;
    lv_obj_t   *odo, *odo_t, *sl[6];
    int8_t      sl_on[6];
    int8_t      road;
    char        t_odo[24];
    char        t_rpm[8], t_gear[4], t_speed[8], t_val[N_LIST][16];
} p;

static const char *RPM_TXT[] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9" };
static const char *SPD_TXT[] = { "0", "30", "60", "90", "120", "150", "180", "210", "240", "270", "300" };

/* Rada: murdjoon alt keskelt üles keskele (vasak pool; parem on peegelpilt).
 * Joonistatakse ise, sest LVGL-i kaar oskab ainult ringi. */
#define NV 5
static const int16_t PX[NV] = { 330, 165, -12, 104, 300 };   /* külgtipp ekraanist väljas – ümardatult jääb ~10 px servast */
static const int16_t PY[NV] = { 546, 546, 300, 54, 54 };
/* kontuuri keskosa (süvendid): üleval suunatuled ja kaugtuli, all läbisõit; parem pool peegelpilt.
 * Algavad kaare otsast, et ka kaare ja süvendi vaheline nurk saaks ümaraks. */
static const int16_t TOP_X[] = { 300, 326, 371 }, TOP_Y[] = { 54, 54, 138 };
static const int16_t BOT_X[] = { 330, 371, 405 }, BOT_Y[] = { 546, 546, 482 };
#define CORNER_R 40     /* nurkade ümarus (px) */
static const float GAUGE_R[NV] = { 0, 70, 160, 70, 0 };   /* kaarte nurgad (külgtipp ümaram) */
#define CORNER_K 12     /* lõike nurga kohta */
#define MAXV (NV + (NV - 2) * CORNER_K)

/* murdjoone nurgad ümaraks: nurga asemel ringikaar raadiusega rad[i] (lühikesel lõigul väiksem);
 * tagastab punktide arvu */
static int round_poly(const float *ix, const float *iy, int n, const float *rad, float *ox, float *oy)
{
    int m = 0;
    ox[m] = ix[0]; oy[m++] = iy[0];
    for (int i = 1; i < n - 1; i++) {
        float ax = ix[i - 1] - ix[i], ay = iy[i - 1] - iy[i], bx = ix[i + 1] - ix[i], by = iy[i + 1] - iy[i];
        float la = hypotf(ax, ay), lb = hypotf(bx, by);
        ax /= la; ay /= la; bx /= lb; by /= lb;
        float cosf_ = ax * bx + ay * by, half = acosf(fmaxf(-1, fminf(1, cosf_))) / 2;   /* pool nurgast lõikude vahel */
        float r = rad ? rad[i] : CORNER_R, t = half > 1e-3f ? r / tanf(half) : 0;
        float tmax = fminf(la, lb) / 2;
        if (t > tmax) { r *= tmax / t; t = tmax; }
        if (r < 0.5f || half > 1.55f) {      /* terav või peaaegu sirge */
            for (int k = 0; k <= CORNER_K; k++) { ox[m] = ix[i]; oy[m++] = iy[i]; }
            continue;
        }
        float t1x = ix[i] + ax * t, t1y = iy[i] + ay * t, t2x = ix[i] + bx * t, t2y = iy[i] + by * t;
        float mx = ax + bx, my = ay + by, ml = hypotf(mx, my), dc = r / sinf(half);
        float cx = ix[i] + mx / ml * dc, cy = iy[i] + my / ml * dc;
        float a0 = atan2f(t1y - cy, t1x - cx), a1 = atan2f(t2y - cy, t2x - cx), da = a1 - a0;
        if (da > (float)M_PI) da -= 2 * (float)M_PI;
        if (da < -(float)M_PI) da += 2 * (float)M_PI;
        for (int k = 0; k <= CORNER_K; k++) {
            float a = a0 + da * k / CORNER_K;
            ox[m] = cx + r * cosf(a);
            oy[m++] = cy + r * sinf(a);
        }
    }
    ox[m] = ix[n - 1]; oy[m++] = iy[n - 1];
    return m;
}

/* teravate nurkadega kuju nihutatud d võrra sissepoole (keskpunkti cx, CY poole; nurkades kaldlõige) */
static void sharp_inset(const float *sx, const float *sy, float cx, float d, float *px, float *py)
{
    float nx[NV - 1], ny[NV - 1];
    for (int i = 0; i < NV - 1; i++) {
        float dx = sx[i + 1] - sx[i], dy = sy[i + 1] - sy[i], l = hypotf(dx, dy);
        nx[i] = -dy / l; ny[i] = dx / l;
        if (nx[i] * (cx - sx[i]) + ny[i] * (CY - sy[i]) < 0) { nx[i] = -nx[i]; ny[i] = -ny[i]; }
    }
    for (int i = 0; i < NV; i++) {
        float mx, my;
        if (i == 0) { mx = nx[0]; my = ny[0]; }
        else if (i == NV - 1) { mx = nx[NV - 2]; my = ny[NV - 2]; }
        else { float k = 1 + nx[i - 1] * nx[i] + ny[i - 1] * ny[i]; mx = (nx[i - 1] + nx[i]) / k; my = (ny[i - 1] + ny[i]) / k; }
        px[i] = sx[i] + d * mx;
        py[i] = sy[i] + d * my;
    }
}

typedef struct {
    lv_obj_t   *scale, *dyn;
    float       x[MAXV], y[MAXV], nx[MAXV], ny[MAXV], at[MAXV], total;
    int         n;            /* punktide arv (ümarate nurkadega) */
    float       sx[NV], sy[NV];   /* teravate nurkadega kuju (numbrite paigutuseks) */  /* at = kaugus raja algusest tipuni */
    float       f, band;          /* täidetud osa ja punase ala algus (0..1; band ≥ 1 = pole) */
    lv_color_t  col;
    const char **txt;
    int         ticks, major;
    int         side;          /* 0 vasak, 1 parem */
    lv_image_dsc_t img;        /* riba pikslipilt */
} gauge_t;

static gauge_t gl, gr;

static void gauge_init(gauge_t *g, bool right)
{
    const float cx = right ? RX : LX;
    float ix[NV], iy[NV];
    for (int i = 0; i < NV; i++) {
        ix[i] = right ? W - PX[i] : PX[i];
        iy[i] = PY[i];
    }
    memcpy(g->sx, ix, sizeof(ix));
    memcpy(g->sy, iy, sizeof(iy));
    /* põhijoon = segmendiriba keskjoon (kontuurist BAND_D sissepoole, nurgad sama keskpunktiga ringikaared), et
     * plokid oleksid ka kurvis ühtlaste vahedega; kontuur ja kriipsud nihutatakse sellest */
    float px[NV], py[NV], rad[NV];
    sharp_inset(ix, iy, cx, BAND_D, px, py);
    for (int i = 0; i < NV; i++) rad[i] = fmaxf(GAUGE_R[i] - BAND_D, 0);
    g->n = round_poly(px, py, NV, rad, g->x, g->y);
    g->at[0] = 0;
    for (int i = 0; i < g->n - 1; i++) {
        float dx = g->x[i + 1] - g->x[i], dy = g->y[i + 1] - g->y[i], l = sqrtf(dx * dx + dy * dy);
        float nx = -dy / l, ny = dx / l;                       /* normaal; pööra sissepoole (keskpunkti poole) */
        if (nx * (cx - (g->x[i] + g->x[i + 1]) / 2) + ny * (CY - (g->y[i] + g->y[i + 1]) / 2) < 0) { nx = -nx; ny = -ny; }
        g->nx[i] = nx;
        g->ny[i] = ny;
        g->at[i + 1] = g->at[i] + l;
    }
    g->total = g->at[g->n - 1];
    g->f = 0;
    g->band = 2;
}

/* tipp i nihkega d sissepoole (nurkades kaldlõikega, et joon jääks ühtlase vahega) */
static void vtx(const gauge_t *g, int i, float d, float *x, float *y)
{
    float nx, ny;
    if (i == 0) { nx = g->nx[0]; ny = g->ny[0]; }
    else if (i == g->n - 1) { nx = g->nx[g->n - 2]; ny = g->ny[g->n - 2]; }
    else {
        float k = 1 + g->nx[i - 1] * g->nx[i] + g->ny[i - 1] * g->ny[i];
        nx = (g->nx[i - 1] + g->nx[i]) / k;
        ny = (g->ny[i - 1] + g->ny[i]) / k;
    }
    *x = g->x[i] + d * nx;
    *y = g->y[i] + d * ny;
}

/* punkt kaugusel s raja algusest, nihkega d sissepoole */
static void point_at(const gauge_t *g, float s, float d, float *x, float *y)
{
    int k = 0;
    while (k < g->n - 2 && s > g->at[k + 1]) k++;
    float ax, ay, bx, by;
    vtx(g, k, d, &ax, &ay);
    vtx(g, k + 1, d, &bx, &by);
    float t = (s - g->at[k]) / (g->at[k + 1] - g->at[k]);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    *x = ax + (bx - ax) * t;
    *y = ay + (by - ay) * t;
}

/* numbri asukoht: sama osa teekonnast sissepoole nihutatud joonel. Nihutatud joon = teravate nurkadega kuju
 * nihutatud d võrra ja ümardatud raadiusega r − d (otse ümara raja nihutamine läheks väikestes nurkades sõlme). */
static void label_at(const gauge_t *g, float s, float d, float *x, float *y)
{
    float px[NV], py[NV], rad[NV], qx[MAXV], qy[MAXV], len = 0;
    sharp_inset(g->sx, g->sy, g->sx[0] < W / 2 ? LX : RX, d, px, py);
    for (int i = 0; i < NV; i++) rad[i] = fmaxf(GAUGE_R[i] - d, 0);
    const int n = round_poly(px, py, NV, rad, qx, qy);
    for (int i = 1; i < n; i++) len += hypotf(qx[i] - qx[i - 1], qy[i] - qy[i - 1]);
    float want = s / g->total * len;
    for (int i = 1; i < n; i++) {
        float l = hypotf(qx[i] - qx[i - 1], qy[i] - qy[i - 1]);
        if (want <= l || i == n - 1) {
            float t = l > 0 ? fminf(want / l, 1) : 0;
            *x = qx[i - 1] + (qx[i] - qx[i - 1]) * t;
            *y = qy[i - 1] + (qy[i] - qy[i - 1]) * t;
            return;
        }
        want -= l;
    }
}




/* raam, kriipsud ja numbrid – ei muutu */
static void scale_draw(lv_event_t *e)
{
    const gauge_t *g = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_draw_line_dsc_t l;
    lv_draw_line_dsc_init(&l);
    lv_draw_label_dsc_t t;
    lv_draw_label_dsc_init(&t);
    t.font = dash_font(30);
    t.color = C_TEXT;
    t.align = LV_TEXT_ALIGN_CENTER;
    for (int i = 0; i < g->ticks; i++) {
        const bool maj = i % g->major == 0;
        const float s = g->total * i / (g->ticks - 1);
        float x0, y0, x1, y1;
        point_at(g, s, BAND_W / 2 + 5, &x0, &y0);
        point_at(g, s, BAND_W / 2 + 5 + (maj ? 14 : 7), &x1, &y1);
        const bool red = g->band < 1 && s >= g->band * g->total - 0.5f;
        l.color = red ? C_RED : maj ? C_TEXT : C_DIM;
        l.width = maj ? 3 : 2;
        l.p1.x = (int32_t)lroundf(x0); l.p1.y = (int32_t)lroundf(y0);
        l.p2.x = (int32_t)lroundf(x1); l.p2.y = (int32_t)lroundf(y1);
        lv_draw_line(layer, &l);
        if (maj) {
            float cx, cy;
            label_at(g, s, BAND_D + BAND_W / 2 + 46, &cx, &cy);
            t.text = g->txt[i / g->major];
            t.color = red ? C_RED : C_TEXT;
            lv_area_t a = { (int32_t)cx - 40, (int32_t)cy - 18, (int32_t)cx + 40, (int32_t)cy + 18 };
            lv_draw_label(layer, &t, &a);
        }
    }
}

/* rada, täide ja punane ala */
static void dyn_draw(lv_event_t *e)
{
    const gauge_t *g = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    /* pidev riba: eelarvutatud pikslipilt (sile serv ka kurvis; joonte otspunktid on täisarvulised) */
    const float end = g->f * g->total;
    lv_draw_image_dsc_t id;
    lv_draw_image_dsc_init(&id);
    id.src = &g->img;
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target_obj(e), &a);
    lv_draw_image(layer, &id, &a);
    if (end < 1) return;
    /* osuti: valge põikkriips täite otsas */
    lv_draw_line_dsc_t l;
    lv_draw_line_dsc_init(&l);
    float x0, y0, x1, y1;
    point_at(g, end, -BAND_D - 4, &x0, &y0);
    point_at(g, end, BAND_W / 2 + 6, &x1, &y1);
    l.color = lv_color_white();
    l.width = 4;
    l.round_start = l.round_end = 1;
    l.p1.x = (int32_t)lroundf(x0); l.p1.y = (int32_t)lroundf(y0);
    l.p2.x = (int32_t)lroundf(x1); l.p2.y = (int32_t)lroundf(y1);
    lv_draw_line(layer, &l);
}

/* riba piksel: asukoht puhvris, kaugus raja algusest, kate (servade silumiseks) */
void lv_image_cache_drop(const void *src);   /* LVGL lv_image_cache.h (pole avalikus päises) */
typedef struct { uint32_t off; float s; uint8_t cov, kind; } band_px_t;   /* kind: 0 riba, 1 kontuur */
#define GW 380
#define GH 600
static struct { uint32_t *buf; band_px_t *px; int n; } s_band[2];   /* kuju ei muutu: arvutatakse üks kord */

static int band_px_cmp(const void *a, const void *b)
{
    float d = ((const band_px_t *)a)->s - ((const band_px_t *)b)->s;
    return d < 0 ? -1 : d > 0;
}

/* iga piksli kaugus riba keskjoonest -> kate; projektsioon keskjoonele -> asukoht s */
static void band_build(const gauge_t *g)
{
    const int x0 = g->side ? W - GW : 0;
    const float hw = BAND_W / 2.0f, reach = BAND_D + 2;   /* kontuuri välisserv */
    int cap = 0;
    band_px_t *px = NULL;
    int n = 0;
    float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
    for (int i = 0; i < g->n; i++) {
        minx = fminf(minx, g->x[i]); maxx = fmaxf(maxx, g->x[i]);
        miny = fminf(miny, g->y[i]); maxy = fmaxf(maxy, g->y[i]);
    }
    const int ya = LV_MAX(0, (int)(miny - reach - 2)), yb = LV_MIN(GH - 1, (int)(maxy + reach + 2));
    const int xa = LV_MAX(x0, (int)(minx - reach - 2)), xb = LV_MIN(x0 + GW - 1, (int)(maxx + reach + 2));
    for (int y = ya; y <= yb; y++)
        for (int x = xa; x <= xb; x++) {
            float best = 1e9f, bs = 0, bt = 0, blen = 0, sgn = 1;
            int bi = -1;
            for (int i = 0; i < g->n - 1; i++) {
                const float dx = g->x[i + 1] - g->x[i], dy = g->y[i + 1] - g->y[i], l2 = dx * dx + dy * dy;
                if (l2 < 1e-6f) continue;
                const float t = ((x - g->x[i]) * dx + (y - g->y[i]) * dy) / l2, tc = t < 0 ? 0 : t > 1 ? 1 : t;
                const float ex = g->x[i] + dx * tc - x, ey = g->y[i] + dy * tc - y, d2 = ex * ex + ey * ey;
                if (d2 < best) { best = d2; bi = i; bt = t; blen = sqrtf(l2); bs = g->at[i] + tc * blen;
                                 sgn = -ex * g->nx[i] - ey * g->ny[i] < 0 ? -1 : 1; }
            }
            if (bi < 0 || best > (reach + 1) * (reach + 1)) continue;
            float d = sgn * sqrtf(best), endc = 1;   /* märgiga kaugus: + sissepoole */
            /* sirged otsad: riba algus ja lõpp lõigatakse risti */
            if (bi == 0 && bt < 0) {
                const float dx = g->x[1] - g->x[0], dy = g->y[1] - g->y[0];
                endc = 0.5f + bt * blen;
                d = sgn * fabsf(((x - g->x[0]) * dy - (y - g->y[0]) * dx) / blen);
            }
            const int m = g->n - 2;
            if (bi == m && bt > 1) {
                const float dx = g->x[m + 1] - g->x[m], dy = g->y[m + 1] - g->y[m];
                endc = 0.5f - (bt - 1) * blen;
                d = sgn * fabsf(((x - g->x[m]) * dy - (y - g->y[m]) * dx) / blen);
            }
            const float cb = hw + 0.5f - fabsf(d), co = 2 - fabsf(d + BAND_D);
            uint8_t kind = 0;
            float cov = cb;
            if (co > cov) { cov = co; kind = 1; }
            cov = fmaxf(fminf(cov, 1), 0) * fmaxf(fminf(endc, 1), 0);
            if (cov <= 0) continue;
            if (n == cap) { cap = cap ? cap * 2 : 16384; px = lv_realloc(px, cap * sizeof(*px)); LV_ASSERT_MALLOC(px); }
            px[n].off = (uint32_t)(y * GW + x - x0);
            px[n].s = bs;
            px[n].cov = (uint8_t)lroundf(cov * 255);
            px[n].kind = kind;
            n++;
        }
    qsort(px, n, sizeof(*px), band_px_cmp);
    uint32_t *buf = lv_malloc(GW * GH * 4);
    LV_ASSERT_MALLOC(buf);
    memset(buf, 0, GW * GH * 4);
    s_band[g->side].buf = buf;
    s_band[g->side].px = px;
    s_band[g->side].n = n;
}

/* värvib riba pikslid asukohtadega s0..s1 vastavalt täitele, värvile ja punasele alale */
static void band_paint(const gauge_t *g, float s0, float s1)
{
    if (s1 < s0) { float t = s0; s0 = s1; s1 = t; }
    const band_px_t *px = s_band[g->side].px;
    uint32_t *buf = s_band[g->side].buf;
    const int n = s_band[g->side].n;
    const float end = g->f * g->total, red_s = g->band < 1 ? g->band * g->total : g->total + 1;   /* +1: punast ala pole, ka viimane piksel mitte */
    const lv_color_t dark = lv_color_mix(g->col, C_BG, 160);
    int lo = 0, hi = n;
    while (lo < hi) { int mid = (lo + hi) / 2; if (px[mid].s < s0) lo = mid + 1; else hi = mid; }
    for (int i = lo; i < n && px[i].s <= s1; i++) {
        const float s = px[i].s;
        const bool red = s >= red_s;
        lv_color_t c;
        uint32_t a = px[i].cov;
        if (px[i].kind == 1) c = C_OUTLINE;
        else c = s < end ? (red ? C_RED : lv_color_mix(g->col, dark, (uint8_t)(255 * s / g->total)))
                         : (red ? C_LIMIT : C_SEG_OFF);
        buf[px[i].off] = a << 24 | (uint32_t)c.red << 16 | (uint32_t)c.green << 8 | c.blue;
    }
    lv_image_cache_drop(&g->img);
}

static void invalidate(const gauge_t *g, float s0, float s1)
{
    if (s1 < s0) { float t = s0; s0 = s1; s1 = t; }
    s0 -= BAND_W;
    s1 += BAND_W;
    for (int k = 0; k < g->n - 1; k++) {
        if (g->at[k + 1] < s0 || g->at[k] > s1) continue;
        float x0, y0, x1, y1;
        point_at(g, fmaxf(s0, g->at[k]), 0, &x0, &y0);
        point_at(g, fminf(s1, g->at[k + 1]), 0, &x1, &y1);
        const int m = BAND_D + BAND_W + 10;   /* segmendiriba ja osuti */
        lv_area_t a = { (int32_t)fminf(x0, x1) - m, (int32_t)fminf(y0, y1) - m,
                        (int32_t)fmaxf(x0, x1) + m, (int32_t)fmaxf(y0, y1) + m };
        lv_obj_invalidate_area(g->dyn, &a);
    }
}

static void gauge_set(gauge_t *g, float f, lv_color_t col)
{
    f = f < 0 ? 0 : f > 1 ? 1 : f;
    const float old = g->f;
    if (!lv_color_eq(col, g->col)) {
        g->col = col;
        g->f = f;
        band_paint(g, 0, fmaxf(f, old) * g->total);
        invalidate(g, 0, fmaxf(f, old) * g->total);
        return;
    }
    if (fabsf(f - old) * g->total < 0.5f) return;
    g->f = f;
    band_paint(g, old * g->total, f * g->total);
    invalidate(g, old * g->total, f * g->total);
}

/* süvendite jooned (sama rada mis kaartel, ühendab kontuuri kinniseks) */
static void notch_draw(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_draw_line_dsc_t l;
    lv_draw_line_dsc_init(&l);
    l.color = C_OUTLINE;
    l.width = 3;
    l.round_start = l.round_end = 1;
    const int16_t *xs[2] = { TOP_X, BOT_X }, *ys[2] = { TOP_Y, BOT_Y };
    for (int n = 0; n < 2; n++) {
        float ix[6], iy[6], ox[6 + 4 * CORNER_K], oy[6 + 4 * CORNER_K];
        for (int k = 0; k < 3; k++) {
            ix[k] = xs[n][k];      iy[k] = ys[n][k];
            ix[5 - k] = W - xs[n][k]; iy[5 - k] = ys[n][k];
        }
        static const float SHARP[6] = { 0 };   /* süvendite nurgad teravad */
        int m = round_poly(ix, iy, 6, SHARP, ox, oy);
        for (int k = 0; k < m - 1; k++) {
            l.p1.x = (int32_t)lroundf(ox[k]);     l.p1.y = (int32_t)lroundf(oy[k]);
            l.p2.x = (int32_t)lroundf(ox[k + 1]); l.p2.y = (int32_t)lroundf(oy[k + 1]);
            lv_draw_line(layer, &l);
        }
    }
}

static void gauge_create(lv_obj_t *scr, gauge_t *g, bool right, const char **txt, int ticks, int major)
{
    gauge_init(g, right);
    g->txt = txt;
    g->ticks = ticks;
    g->major = major;
    g->col = C_ACCENT;
    g->side = right;
    if (!s_band[right].buf) band_build(g);
    g->img = (lv_image_dsc_t){ 0 };
    g->img.header.magic = LV_IMAGE_HEADER_MAGIC;
    g->img.header.cf = LV_COLOR_FORMAT_ARGB8888;
    g->img.header.w = GW;
    g->img.header.h = GH;
    g->img.header.stride = GW * 4;
    g->img.data_size = GW * GH * 4;
    g->img.data = (const uint8_t *)s_band[right].buf;
    band_paint(g, 0, g->total);
    for (int k = 0; k < 2; k++) {
        lv_obj_t *o = lv_obj_create(scr);
        lv_obj_remove_style_all(o);
        lv_obj_set_pos(o, right ? W - 380 : 0, 0);
        lv_obj_set_size(o, 380, 600);
        lv_obj_set_clickable(o, false);
        lv_obj_add_event_cb(o, k ? dyn_draw : scale_draw, LV_EVENT_DRAW_MAIN, g);
        if (k) g->dyn = o; else g->scale = o;
    }
}

static void set_band(int limit)
{
    p.rev_limit = limit;
    gl.band = (float)limit / DASH_RPM_MAX;
    band_paint(&gl, 0, gl.total);
    lv_obj_invalidate(gl.dyn);
    lv_obj_invalidate(gl.scale);   /* punased kriipsud ja numbrid */
}

static void create(lv_obj_t *scr)
{
    /* taust: õrn tumehall üleminek ülevalt alla */
    lv_obj_t *bg = dash_box(scr, 0, 0, W, 600, lv_color_hex(0x0C1016), 0);
    lv_obj_set_style_bg_grad_color(bg, C_BG, 0);
    lv_obj_set_style_bg_grad_dir(bg, LV_GRAD_DIR_VER, 0);
    lv_obj_t *nt = lv_obj_create(scr);
    lv_obj_remove_style_all(nt);
    lv_obj_set_pos(nt, 280, 0);   /* süvendite jooned algavad kaarte otstest (x 297/300) */
    lv_obj_set_size(nt, W - 560, 600);
    lv_obj_set_clickable(nt, false);
    lv_obj_add_event_cb(nt, notch_draw, LV_EVENT_DRAW_MAIN, NULL);
    gauge_create(scr, &gl, false, RPM_TXT, DASH_RPM_MAX / 250 + 1, 4);
    gauge_create(scr, &gr, true, SPD_TXT, SPD_MAX / 10 + 1, 3);
    set_band(DASH_RPM_MAX - 500);
    p.col = -1;

    /* kaarte sees */
    /* vasakul: suured pöörded, all ühik (sama stiil mis kiirusel paremal) */
    p.rpm = dash_label(scr, 110, C_TEXT, "");
    lv_obj_set_width(p.rpm, 250);
    lv_obj_set_style_text_align(p.rpm, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(p.rpm, 112, 206);
    /* shift-tuled pöörete kohal: süttivad shift_start → shift_flash, vahetamise hetkel vilguvad siniselt */
    for (int i = 0; i < 6; i++) {
        p.sl[i] = dash_box(scr, 237 - 81 + i * 28, 186, 22, 8, C_TRACK, 4);
        p.sl_on[i] = -1;
    }
    lv_obj_t *ru = dash_label(scr, 20, C_DIM, "r/min");
    lv_obj_set_width(ru, 250);
    lv_obj_set_style_text_align(ru, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(ru, 112, 330);
    /* paremal: suur kiirus, selle all käik raamis */
    lv_obj_t *gb = dash_box(scr, 742, 372, 68, 64, C_PANEL, 12);
    lv_obj_set_style_border_color(gb, C_LINE, 0);
    lv_obj_set_style_border_width(gb, 2, 0);
    p.gear = dash_label(gb, 40, C_TEXT, "");
    lv_obj_center(p.gear);
    p.speed = dash_label(scr, 110, C_TEXT, "");
    lv_obj_set_width(p.speed, 260);
    lv_obj_set_style_text_align(p.speed, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(p.speed, 646, 206);
    lv_obj_t *ku = dash_label(scr, 20, C_DIM, "km/h");
    lv_obj_set_width(ku, 260);
    lv_obj_set_style_text_align(ku, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(ku, 646, 330);

    /* ülemine süvend: suunatuled ja kaugtuli (tänavarežiim); alumine: läbisõit (tänavarežiim) või olekulipud */
    dash_lamps_create(&p.lamps, scr, W / 2 - 102, W / 2 + 55, W / 2 - 24, 74, 36);
    dash_flags_create(&p.flags, scr, W / 2, 80);   /* rajarežiimis süvendis tulede asemel */
    p.odo_t = dash_label(scr, 16, C_DIM, "LÄBISÕIT");
    lv_obj_set_width(p.odo_t, 240);
    lv_obj_set_style_text_align(p.odo_t, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(p.odo_t, W / 2 - 120, 488);
    p.odo = dash_label(scr, 30, C_TEXT, "");
    lv_obj_set_width(p.odo, 240);
    lv_obj_set_style_text_align(p.odo, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(p.odo, W / 2 - 120, 505);
    p.road = -1;

    /* keskel 2 veergu × 5 rida, peened eraldusjooned */
    for (int c = 0; c < 2; c++) {
        lv_obj_t *card = dash_box(scr, 364 + c * 150, 158, 146, 304, lv_color_hex(0x10141A), 12);
        lv_obj_set_style_border_color(card, C_LINE, 0);
        lv_obj_set_style_border_width(card, 1, 0);
    }
    for (int r = 1; r < 5; r++) {
        dash_box(scr, 372, 164 + r * 60 - 4, 134, 1, C_LINE, 0);
        dash_box(scr, 518, 164 + r * 60 - 4, 134, 1, C_LINE, 0);
    }
    for (int i = 0; i < N_LIST; i++) {
        const int x = 372 + (i / 5) * 146, y = 164 + (i % 5) * 60;
        p.lbl[i] = dash_label(scr, 16, C_DIM, "");
        lv_obj_set_pos(p.lbl[i], x, y);
        p.val[i] = dash_label(scr, 30, C_TEXT, "");
        lv_obj_set_width(p.val[i], 134);
        lv_obj_set_style_text_align(p.val[i], LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_pos(p.val[i], x, y + 14);
        p.bar[i] = dash_bar(scr, 134, 4, false);
        lv_obj_set_pos(p.bar[i], x, y + 50);
        p.hot[i] = -1;
    }
}

static void apply_tiles(void)
{
    p.rev = tiles_rev();
    for (int i = 0; i < N_LIST; i++) {
        p.cfg[i] = tiles_get(TG_COCKPIT, i);
        lv_label_set_text_fmt(p.lbl[i], p.cfg[i].unit[0] ? "%s · %s" : "%s", p.cfg[i].label, p.cfg[i].unit);
        p.hot[i] = -1;
    }
}

static void update(const dash_state_t *s)
{
    char buf[16];
    if (p.rev != tiles_rev()) apply_tiles();
    if (s->rev_limit > 0 && s->rev_limit != p.rev_limit) set_band(s->rev_limit);
    float r = s->rpm > DASH_RPM_MAX ? DASH_RPM_MAX : s->rpm;
    const int rl = s->rev_limit > 0 ? s->rev_limit : DASH_RPM_MAX;
    /* sinine → kollane shift-alast → punane pöördepiiril; vahetamise hetkel vilgub */
    int8_t col = s->flashing ? (s->blink_fast ? 0 : 3) : s->rpm >= rl ? 2 : s->rpm >= g_set.shift_start ? 1 : 0;
    if (col != p.col) {
        lv_obj_set_style_text_color(p.rpm, col == 1 ? C_YELLOW : col == 2 ? C_RED : C_TEXT, 0);
        p.col = col;
    }
    static const uint32_t TC[] = { 0x00D4FF, 0xFFD21F, 0xFF2D2D, 0x1A1E24 };
    gauge_set(&gl, r / DASH_RPM_MAX, lv_color_hex(TC[col]));
    {
        int span = g_set.shift_flash - g_set.shift_start, n = 0;
        if (s->rpm >= g_set.shift_start && span > 0) n = 1 + (int)((s->rpm - g_set.shift_start) * 5 / span);
        for (int i = 0; i < 6; i++) {
            int8_t st = s->flashing ? (s->blink_fast ? 4 : 0) : i < n ? (i < 3 ? 1 : i < 5 ? 2 : 3) : 0;
            if (st != p.sl_on[i]) {
                static const uint32_t SC[] = { 0x1A1E24, 0x22E06B, 0xFFD21F, 0xFF2D2D, 0x2F7BFF };
                lv_obj_set_style_bg_color(p.sl[i], lv_color_hex(SC[st]), 0);
                p.sl_on[i] = st;
            }
        }
    }
    snprintf(buf, sizeof(buf), "%d", (int)s->rpm);
    dash_set_text_if(p.rpm, p.t_rpm, sizeof(p.t_rpm), buf);

    int spd = s->d.valid[SIG_SPEED] ? (int)(s->d.v[SIG_SPEED] + 0.5f) : 0;
    gauge_set(&gr, (float)spd / SPD_MAX, C_ACCENT);
    snprintf(buf, sizeof(buf), "%d", spd);
    dash_set_text_if(p.speed, p.t_speed, sizeof(p.t_speed), buf);
    dash_gear_text(s, buf, sizeof(buf));
    dash_set_text_if(p.gear, p.t_gear, sizeof(p.t_gear), buf);

    const int8_t road = g_set.road_mode != 0;
    if (road != p.road) {
        for (int i = 0; i < DASH_N_FLAGS; i++) lv_obj_set_hidden(p.flags.box[i], road);
        lv_obj_set_hidden(p.odo, !road);
        lv_obj_set_hidden(p.odo_t, !road);
        p.road = road;
    }
    if (road) {
        char o[24];
        dash_fmt_odo(o, sizeof(o));
        dash_set_text_if(p.odo, p.t_odo, sizeof(p.t_odo), o);
    }
    dash_flags_update(&p.flags, s);
    dash_lamps_update(&p.lamps, s);

    for (int i = 0; i < N_LIST; i++) {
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

const dash_page_t page_cockpit = { "KOKPIT", 484, create, update, NULL, NULL, -1, 0, -1, 0, 16, 4 };
