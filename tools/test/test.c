/*
 * SimplDash testid arvutis (sama kood nagu plaadil): dekooder, õlirõhu kõver, ringi joon,
 * veebilehe seadete sisend, sildi teksti vahemälu.   tools/test/run.sh
 */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "alarms.h"
#include "dash_common.h"
#include "lap_core.h"
#include "gps_pages.h"
#include "maxxecu.h"
#include "settings.h"
#include "stats.h"
#include "tiles.h"
#include "web_api.h"
#include "lamps.h"
#include "store.h"
#include <stdlib.h>
#include <unistd.h>

int64_t g_fake_time_us = 1000000;
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
#define NEAR(a, b, e) CHECK(fabsf((float)(a) - (float)(b)) <= (e))

static void test_decoder(void)
{
    /* 0x520: rpm 6500, TPS 45.6 %, MAP 180.5 kPa, lambda 0.812 (little-endian int16) */
    uint8_t d[8] = { 0x64, 0x19, 0xC8, 0x01, 0x0D, 0x07, 0x2C, 0x03 };
    CHECK(maxxecu_decode(0x520, d, 8));
    ecu_data_t e;
    maxxecu_snapshot(&e);
    NEAR(e.v[SIG_RPM], 6500, 0.5f);
    NEAR(e.v[SIG_TPS], 45.6f, 0.01f);
    NEAR(e.v[SIG_MAP], 180.5f, 0.01f);
    NEAR(e.v[SIG_LAMBDA], 0.812f, 0.0005f);
    /* negatiivne väärtus (märgiga int16): IAT −12.3 °C kaadris 0x530 baidid 4..5 */
    float v[SIG_COUNT] = { 0 };
    v[SIG_IAT] = -12.3f;
    v[SIG_BATT] = 13.85f;
    uint8_t o[8];
    CHECK(maxxecu_encode(0x530, v, 0, o));
    CHECK(maxxecu_decode(0x530, o, 8));
    maxxecu_snapshot(&e);
    NEAR(e.v[SIG_IAT], -12.3f, 0.06f);
    NEAR(e.v[SIG_BATT], 13.85f, 0.006f);
    /* lühike või võõras kaader ei muuda midagi */
    CHECK(!maxxecu_decode(0x520, d, 4));
    CHECK(!maxxecu_decode(0x123, d, 8));
}

static void test_limits(void)
{
    static dash_state_t s;
    float lo, hi;
    s.rpm = 3000;
    alarms_sig_limits(&s, SIG_OIL_PRESS, &lo, &hi);
    NEAR(lo, 160, 0.01f);                     /* õlirõhk: pöörete kõverast */
    CHECK(isnan(hi));
    alarms_sig_limits(&s, SIG_CLT, &lo, &hi);
    CHECK(isnan(lo)); NEAR(hi, 105, 0.01f);
    alarms_sig_limits(&s, SIG_AFR, &lo, &hi);
    CHECK(isnan(lo) && isnan(hi));            /* hoiatust pole */
    s.rpm = 0;
    alarms_sig_limits(&s, SIG_OIL_PRESS, &lo, &hi);
    CHECK(isnan(lo));                         /* mootor seisab: ei kontrollita */
}

static void test_nice_step(void)
{
    int m;
    NEAR(dash_nice_step(3.5f, 6, &m), 1, 1e-4f);  CHECK(m == 5);    /* ülerõhk −1..2,5 */
    NEAR(dash_nice_step(7, 6, &m), 2, 1e-4f);     CHECK(m == 4);
    NEAR(dash_nice_step(110, 6, &m), 20, 1e-3f);                    /* õli 40..150 °C */
    NEAR(dash_nice_step(198, 6, &m), 50, 1e-3f);  CHECK(m == 5);    /* sama °F */
    NEAR(dash_nice_step(144, 6, &m), 25, 1e-3f);  CHECK(m == 5);    /* vesi °F */
    NEAR(dash_nice_step(5, 6, &m), 1, 1e-4f);
    NEAR(dash_nice_step(6, 6, &m), 1, 1e-4f);                       /* täpselt mahub */
}

static void test_oil_curve(void)
{
    /* vaikekõver: 800→70, 2000→120, 4000→200, 6000→250 kPa */
    NEAR(alarms_oil_min(500), 70, 0.01f);     /* alla esimese punkti: konstant */
    NEAR(alarms_oil_min(800), 70, 0.01f);
    NEAR(alarms_oil_min(1400), 95, 0.01f);    /* poolel teel 70 → 120 */
    NEAR(alarms_oil_min(3000), 160, 0.01f);
    NEAR(alarms_oil_min(9000), 250, 0.01f);   /* üle viimase: konstant */
}

static void gps_at(dash_state_t *s, double y_m, uint32_t n)
{
    s->gps.fix = true;
    s->gps.lat = 59.0 + y_m / 110540.0;
    s->gps.lon = 24.0;
    s->gps.speed_kmh = 100;
    s->gps.course = 0;
    s->gps.samples = n;
    s->gps.sample_us = n * 100000LL;   /* 10 Hz */
}

static void test_lap_line(void)
{
    static dash_state_t s;
    lap_set_line(59.0, 24.0, 0, false);   /* joon põhja suunas, ring algab ületamisel */
    uint32_t n = 1;
    for (double y = -45; y <= 45; y += 10) { gps_at(&s, y, n++); lap_sample(&s); }
    CHECK(lap_info()->running);
    /* joon ületati −5 m (mõõtmine 5) ja +5 m (mõõtmine 6) vahel → aeg interpoleeritakse poole peale */
    CHECK(lap_info()->lap_start == 5 * 100000LL + 50000);
    /* tagasi lõunasse ületades (vale suund) ring ei lõpe */
    for (double y = 45; y >= -45; y -= 10) { gps_at(&s, y, n++); lap_sample(&s); }
    CHECK(lap_info()->done == 0);
}

/* 400 m: distants GPS-kiirusest, sihi ületamise koht lõigul */
static void test_drag_dist(void)
{
    float d = 0;
    CHECK(accel_dist_step(&d, 0, 36, 1, 400) < 0);          /* 0 → 10 m/s: 5 m */
    NEAR(d, 5, 0.01f);
    d = 395;
    float f = accel_dist_step(&d, 36, 36, 1, 400);           /* 10 m/s ühtlaselt: 5 m pärast pool lõiku */
    NEAR(f, 0.5f, 0.01f);
    d = 390;
    f = accel_dist_step(&d, 0, 72, 1, 400);                  /* 0 → 20 m/s: 10 m, 400 täpselt lõpus */
    NEAR(f, 1.0f, 0.01f);
    d = 399;
    f = accel_dist_step(&d, 0, 72, 1, 400);                  /* kiirenev: 1 m läbitakse x²·10 = 1 → x ≈ 0,316 */
    NEAR(f, 0.316f, 0.01f);
    d = 401;
    CHECK(accel_dist_step(&d, 36, 36, 1, 400) < 0);          /* juba üle – teist korda ei lõpeta */
}

static void test_delta_px(void)
{
    CHECK(dash_delta_px(0, 2, 200) == 0);
    CHECK(dash_delta_px(-1, 2, 200) == -100);        /* ees: roheline vasakule */
    CHECK(dash_delta_px(0.5f, 2, 200) == 50);        /* maas: punane paremale */
    CHECK(dash_delta_px(-9, 2, 200) == -200);        /* piiratud riba laiusega */
    CHECK(dash_delta_px(9, 2, 200) == 200);
    CHECK(dash_delta_px(NAN, 2, 200) == 0);
    CHECK(dash_delta_px(1, 0, 200) == 0);
}

static void test_settings_input(void)
{
    const set_item_t *it;
    int n = settings_items(&it);
    const set_item_t *shift = NULL, *pass = NULL, *w0 = NULL;
    for (int i = 0; i < n; i++) {
        if (!strcmp(it[i].key, "shift_flash")) shift = &it[i];
        if (!strcmp(it[i].key, "wifi_pass")) pass = &it[i];
        if (!strcmp(it[i].key, "w0_hi")) w0 = &it[i];
    }
    CHECK(shift && pass && w0);
    CHECK(!settings_item_set(shift, "abc"));                 /* mitte-arv */
    CHECK(settings_item_set(shift, "99999") && g_set.shift_flash == 12000);   /* piiratakse */
    CHECK(settings_item_set(shift, "1000") && g_set.shift_start < g_set.shift_flash);   /* start nihkub alla */
    const set_item_t *start = NULL;
    for (int i = 0; i < n; i++) if (!strcmp(it[i].key, "shift_start")) start = &it[i];
    CHECK(start && settings_item_set(start, "11900") && g_set.shift_flash == 12000);   /* flash nihkub kaasa, mitte üle piiri */
    CHECK(settings_item_set(start, "99999") && g_set.shift_start == 11900 && g_set.shift_flash == 12000);
    const set_item_t *rl = NULL;   /* pöördepiir: punase värvi algus kõigis vaadetes */
    for (int i = 0; i < n; i++) if (!strcmp(it[i].key, "rev_limit")) rl = &it[i];
    CHECK(rl && g_set.rev_limit == 0);   /* vaikimisi ECU-lt */
    CHECK(settings_item_set(rl, "7250") && g_set.rev_limit == 7250);
    CHECK(settings_item_set(rl, "0") && g_set.rev_limit == 0);
    char big[100];
    memset(big, 'x', sizeof(big) - 1);
    big[99] = 0;
    CHECK(!settings_item_set(pass, big));                    /* liiga pikk tekst */
    CHECK(settings_item_set(w0, "") && isnan(g_set.warn_high[0]));   /* tühi = hoiatus väljas */
    CHECK(settings_item_set(w0, "104") && fabsf(g_set.warn_high[0] - 104) < 0.01f);
    settings_reset();
}

static void test_text_cache(void)
{
    lv_obj_t *l = lv_label_create(lv_screen_active());
    char c[16] = "";
    dash_set_text_if(l, c, sizeof(c), "12.5");
    CHECK(!strcmp(lv_label_get_text(l), "12.5"));
    const char *a = "abcdefghijklmnopqrstuvwxyz-1", *b = "abcdefghijklmnopqrstuvwxyz-2";
    dash_set_text_if(l, c, sizeof(c), a);
    CHECK(!strcmp(lv_label_get_text(l), a));
    lv_label_set_text(l, "MUUDETUD");          /* kui sama pikk tekst tuleb uuesti, ei joonistata */
    dash_set_text_if(l, c, sizeof(c), a);
    CHECK(!strcmp(lv_label_get_text(l), "MUUDETUD"));
    dash_set_text_if(l, c, sizeof(c), b);      /* muutus pika teksti lõpus jõuab ekraanile */
    CHECK(!strcmp(lv_label_get_text(l), b));
}

static void test_store_grow(void)
{
    char dir[] = "/tmp/simpldash_testXXXXXX";
    CHECK(mkdtemp(dir) != NULL);
    setenv("SIMPLDASH_DATA", dir, 1);
    /* vanem (lühem) plokk loetakse algusesse, lõpp jääb vaikeväärtuseks */
    const uint8_t old[4] = { 1, 2, 3, 4 };
    CHECK(store_save("t", old, sizeof(old)));
    uint8_t buf[8];
    memset(buf, 0xAA, sizeof(buf));
    CHECK(store_load_grow("t", buf, sizeof(buf)));
    CHECK(buf[0] == 1 && buf[3] == 4 && buf[4] == 0xAA && buf[7] == 0xAA);
    CHECK(!store_load("t", buf, sizeof(buf)));            /* täpne lugemine nõuab sama suurust */
    uint8_t small[2];
    CHECK(!store_load_grow("t", small, sizeof(small)));   /* uuem (pikem) plokk vanemasse versiooni ei sobi */
    /* seaded: salvestatud väärtus jääb alles, salvestis on ilma lõpu täiteta */
    g_set.shift_start = 5000;
    g_set.shift_flash = 7000;
    CHECK(store_save("settings", &g_set, SET_DATA_END));
    settings_reset();
    settings_init();
    CHECK(g_set.shift_start == 5000 && g_set.shift_flash == 7000);
    settings_reset();
    store_erase("t");
    store_erase("settings");
    rmdir(dir);
    unsetenv("SIMPLDASH_DATA");
}

/* veebi sisend: vigane läbisõit ja tühi Wi-Fi nimi lükatakse tagasi */
/* vaate peitmine käib vaate püsiva numbri järgi (järjekorra muutus ei muuda peidetud vaateid) */
static void test_page_ids(void)
{
    static const char *names[] = { "RACE", "RACE 2", "TÄNAV", "SEADED" };
    static const uint8_t ids[] = { 0, 3, 1, 9 };
    settings_set_pages(names, ids, 4);
    const set_item_t *it;
    int n = settings_items(&it);
    const set_item_t *r2 = NULL;
    bool settings_item = false;
    for (int i = 0; i < n; i++) {
        if (it[i].type == ST_PAGE && !strcmp(it[i].label, "RACE 2")) r2 = &it[i];
        if (it[i].type == ST_PAGE && !strcmp(it[i].label, "SEADED")) settings_item = true;
    }
    CHECK(r2 && !strcmp(r2->key, "page3") && !settings_item);
    g_set.pages_off = 0;
    CHECK(r2 && settings_item_set(r2, "0") && g_set.pages_off == (1u << 3));   /* peidus = bitt 3, mitte 1 */
    g_set.pages_off = 0;
    settings_set_pages(NULL, NULL, 0);
}

static void test_road_mode(void)
{
    static web_resp_t r;
    char b[20];
    stats_set_odo_km(123456.7);
    dash_fmt_odo(b, sizeof(b));
    CHECK(!strcmp(b, "123 456 km"));
    stats_set_odo_km(1005);
    dash_fmt_odo(b, sizeof(b));
    CHECK(!strcmp(b, "1 005 km"));
    stats_set_odo_km(42);
    dash_fmt_odo(b, sizeof(b));
    CHECK(!strcmp(b, "42 km"));
    web_api_handle("/api/set?key=road&val=1", &r);            /* veebilehelt TÄNAV */
    CHECK(g_set.road_mode == 1);
    g_set.road_mode = 0;
    lamps_set_test(LAMP_HIGH);                                 /* kaugtuled põlevad pidevalt */
    CHECK(lamps_get() == LAMP_HIGH);
    lamps_set_test(0);
    CHECK(lamps_get() == 0);
}

static void test_web_input(void)
{
    static web_resp_t r;
    stats_set_odo_km(100);
    const char *bad[] = { "/api/odo?km=nan", "/api/odo?km=-5", "/api/odo?km=1e400", "/api/set?key=wifi_ssid&val=" };
    for (int i = 0; i < 4; i++) {
        web_api_handle(bad[i], &r);
        CHECK(strstr(r.body, "\"ok\":false") != NULL);
    }
    CHECK(fabs(stats_get()->odo_m - 100000) < 1 && g_set.wifi_ssid[0]);
    web_api_handle("/api/odo?km=1234", &r);
    CHECK(strstr(r.body, "\"ok\":true") && fabs(stats_get()->odo_m - 1234000) < 1);
    web_api_handle("/api/status", &r);
    CHECK(!strstr(r.body, "nan") && !strstr(r.body, "inf"));
}

static void test_tiles(void)
{
    static web_resp_t r;
    const tile_cat_t *c;
    const int n = tiles_catalog(&c);
    for (int i = 0; i < n; i++) {                              /* id-d ei kordu, skaala on olemas */
        CHECK(c[i].id && c[i].t.bar_max > c[i].t.bar_min && c[i].brief && c[i].t.label && c[i].t.unit);
        for (int k = 0; k < i; k++) CHECK(c[k].id != c[i].id);
    }
    for (int i = 0; i < n; i++) {                              /* sildid mahuvad kõige kitsamatesse kohtadesse */
        char t[48];
        const dash_tile_t *q = &c[i].t;
        const char *f = q->unit[0] ? "%s · %s" : "%s";
        const int bars = dash_text_w(q->label, 20) + dash_text_w(q->unit, 20);      /* TULBAD kaart */
        snprintf(t, sizeof(t), f, q->label, q->unit);
        const int cockpit = dash_text_w(t, 16);
        snprintf(t, sizeof(t), f, c[i].brief, q->unit);
        const int mini = dash_text_w(t, 16), brief = dash_text_w(c[i].brief, 16);
        if (bars > 127 || cockpit > 134 || mini > 90 || brief > 48)
            printf("  ei mahu: %s (%d %d) %s (%d %d)\n", q->label, bars, cockpit, c[i].brief, mini, brief);
        CHECK(bars <= 127 && cockpit <= 134 && mini <= 90 && brief <= 48);
    }
    for (int g = 0; g < TG_COUNT; g++)                         /* iga vaikenäit on ka kataloogis */
        for (int i = 0; i < tiles_group(g)->n; i++) CHECK(tiles_def_id(g, i) > 0 && !tiles_custom(g, i));

    /* valik, sama rühma teised kohad ei muutu, vaikimisi näidu valimine = tagasi vaikimisi */
    uint32_t rev = tiles_rev();
    web_api_handle("/api/tile?g=0&i=1&id=5", &r);
    CHECK(strstr(r.body, "\"ok\":true") && tiles_rev() != rev);
    CHECK(tiles_get(TG_RACE_L, 1).sig == SIG_AFR && tiles_get(TG_RACE_L, 0).sig == SIG_CLT);
    CHECK(tiles_set(TG_RACE_L, 1, 16) && !tiles_custom(TG_RACE_L, 1));
    /* koht ilma ribata jääb ribata; kitsas koht saab lühikese sildi */
    CHECK(tiles_set(TG_RACE_B, 0, 5) && tiles_get(TG_RACE_B, 0).bar_max == tiles_get(TG_RACE_B, 0).bar_min);
    CHECK(tiles_set(TG_STREET_CENTER, 0, 16) && !strcmp(tiles_get(TG_STREET_CENTER, 0).label, "ÕLI T"));
    const char *bad[] = { "/api/tile?g=99&i=0&id=5", "/api/tile?g=0&i=4&id=5", "/api/tile?g=0&i=0&id=200", "/api/tile?g=0&i=0&id=0",
                          "/api/tile?g=0&i=-1&id=5", "/api/tile?g=x&i=0&id=5", "/api/tile?g=0&i=0" };
    for (int i = 0; i < 7; i++) {
        web_api_handle(bad[i], &r);
        CHECK(strstr(r.body, "\"ok\":false") != NULL);
    }
    web_api_handle("/api/tiles", &r);                          /* mahub puhvrisse */
    CHECK(r.len > 1000 && r.len < 20000 && !strcmp(r.body + r.len - 4, "]}]}"));

    /* ühikud kehtivad kohe; temperatuuride vahel pole +32 */
    rev = tiles_rev();
    g_set.unit_temp_f = 1;
    CHECK(tiles_rev() != rev && !strcmp(tiles_get(TG_RACE_L, 0).unit, "°F"));
    NEAR(dash_units((dash_tile_t){ SIG_EGT_DIFF, "", "°C", 0, 1, 0, 100 }).offset, 0, 1e-6f);
    g_set.unit_temp_f = 0;

    /* salvestus, tundmatu id (uuema püsivara valik) = vaikimisi */
    char dir[] = "/tmp/simpldash_testXXXXXX";
    CHECK(mkdtemp(dir) != NULL);
    setenv("SIMPLDASH_DATA", dir, 1);
    tiles_save();
    tiles_reset(NULL);
    CHECK(!tiles_custom(TG_RACE_B, 0));
    tiles_init();
    CHECK(tiles_get(TG_RACE_B, 0).sig == SIG_AFR);
    uint8_t raw[TILE_MAX] = { 250 };
    store_save("tiles", raw, sizeof(raw));
    tiles_init();
    CHECK(tiles_get(TG_RACE_L, 0).sig == SIG_CLT && tiles_id(TG_RACE_L, 0) == 15);
    store_erase("tiles");
    rmdir(dir);
    unsetenv("SIMPLDASH_DATA");
    /* ühe vaate taastamine ei puuduta teisi */
    tiles_set(TG_RACE_L, 0, 5);
    tiles_set(TG_NIGHT, 0, 5);
    web_api_handle("/api/tiles_reset?view=RACE", &r);
    CHECK(!tiles_custom(TG_RACE_L, 0) && tiles_custom(TG_NIGHT, 0));
    settings_reset();
    CHECK(!tiles_custom(TG_NIGHT, 0));
}

static uint32_t tick(void) { return (uint32_t)(g_fake_time_us / 1000); }
static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *p) { (void)a; (void)p; lv_display_flush_ready(d); }

int main(void)
{
    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *d = lv_display_create(64, 64);
    static uint8_t buf[64 * 64 * 2];
    lv_display_set_buffers(d, buf, NULL, sizeof(buf), LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(d, flush);
    settings_init();

    test_decoder();
    test_oil_curve();
    test_limits();
    test_nice_step();
    test_lap_line();
    test_drag_dist();
    test_delta_px();
    test_settings_input();
    test_text_cache();
    test_store_grow();
    test_web_input();
    test_road_mode();
    test_page_ids();
    test_tiles();
    puts(fails ? "TESTID EBAÕNNESTUSID" : "kõik testid OK");
    return fails != 0;
}
