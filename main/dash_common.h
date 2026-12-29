/*
 * Ühine osa kõigile vaadetele: värvid, fondid, abifunktsioonid, näidiku-plaat
 * ja iga kaadri olek (dash_state_t).
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "lvgl.h"
#include "dash_config.h"
#include "gps.h"
#include "maxxecu.h"
#include "settings.h"
#include "tiles.h"

#define W 1024
#define H 600

/* Värvid */
#define C_BG      lv_color_hex(0x000000)
#define C_PANEL   lv_color_hex(0x0B0D10)
#define C_LINE    lv_color_hex(0x1C2128)
#define C_TEXT    lv_color_hex(0xF2F4F7)
#define C_DIM     lv_color_hex(0x7D8794)
#define C_OFF     lv_color_hex(0x15181D)
#define C_TRACK   lv_color_hex(0x1A1E24)
#define C_GREEN   lv_color_hex(0x22E06B)
#define C_YELLOW  lv_color_hex(0xFFD21F)
#define C_RED     lv_color_hex(0xFF2D2D)
#define C_BLUE    lv_color_hex(0x2F7BFF)
#define C_ACCENT  lv_color_hex(0x00D4FF)
#define C_LIMIT   lv_color_hex(0x3A0B0B)


/* Ühe UI-kaadri olek – arvutatakse kord ja antakse aktiivsele vaatele */
typedef struct dash_state_s {
    ecu_data_t d;
    bool  stale;        /* ECU vaikib */
    bool  blink;        /* 2 Hz */
    bool  blink_fast;   /* shift flash */
    bool  flashing;     /* rpm >= DASH_SHIFT_FLASH */
    float rpm;
    int   rev_limit;
    bool  warn[SET_MAX_WARN];
    int   n_warn;            /* aktiivseid hoiatusi (ka ECU olek) */
    char  warn_txt[96];      /* hoiatusriba tekst */
    bool  alert_full;        /* täisekraani hoiatus */
    char  alert_txt[48];
    gps_data_t gps;     /* GPS olek */
    bool  gps_ok;       /* GPS on ühendatud (NMEA saabub) */
    bool  speed_gps;    /* d.v[SIG_SPEED] tuleb praegu GPS-ist */
    int   speed_src;    /* DASH_SPEED_ECU / _GPS / _AUTO */
    uint8_t lamps;      /* LAMP_* (lamps.h): suunatuled, kaugtuled */
    int64_t now_us;
} dash_state_t;

/* Vaade */
typedef struct {
    const char *name;
    int  warn_y;                                  /* hoiatusriba ülemine serv */
    void (*create)(lv_obj_t *parent);
    void (*update)(const dash_state_t *s);        /* ainult kui vaade on nähtav */
    void (*background)(const dash_state_t *s);    /* alati (võib olla NULL) */
    bool (*available)(const dash_state_t *s);     /* NULL = alati; nt ainult GPS-iga */
    int16_t gps_x, gps_y;                         /* GPS ikooni asukoht selles vaates (x < 0 = peidus) */
    int16_t clock_x, clock_y;                     /* kella asukoht (x < 0 = peidus) */
    int16_t demo_x, demo_y;                       /* DEMO märgi asukoht (x < 0 = peidus) */
    int16_t clock_road_dx;                        /* tänavarežiimis nihkub kell nii palju paremale (kaugtuled selle ees) */
} dash_page_t;

extern const dash_page_t page_race, page_gauges, page_sweep, page_street, page_data,
                         page_accel, page_lap, page_classic, page_track, page_settings,
                         page_night, page_bars, page_cockpit;
/* TULBAD vaate sõidu min/max nullimine (ANDMED → NULLI TIPUD) */
void bars_reset_peaks(void);
/* Skaala jaotus 1/2/2,5/5 × 10^n, nii et vahemikku mahub kuni max_steps jaotust; *minor = väikesi ühe suure kohta */
float dash_nice_step(float range, int max_steps, int *minor);
/* ECU nuppude paneel (SEADED vaate vahekaart, page_ecu.c) */
void ecu_panel_create(lv_obj_t *parent);
void ecu_panel_update(const dash_state_t *s);

/* Kas GPS on ühendatud (vaadete "available" jaoks) */
bool dash_need_gps(const dash_state_t *s);
/* Aeg kujul m:ss.cc või ss.cc */
void dash_fmt_time(float sec, bool minutes, char *buf, size_t cap);
/* Nupp (vajutatav); ud = sündmuse user_data */
lv_obj_t *dash_button(lv_obj_t *parent, const char *txt, int x, int y, int w, int h, lv_event_cb_t cb, void *ud);

/* Font Barlow Condensed Bold soovitud suuruses (loob esimesel korral) */
lv_font_t *dash_font(int px);

lv_obj_t *dash_box(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t bg, int radius);
lv_obj_t *dash_label(lv_obj_t *parent, int px, lv_color_t color, const char *txt);
void dash_set_text_if(lv_obj_t *l, char *cache, size_t cap, const char *txt);
/* suur number + väike ühik flex-reas (vanema alumise serva keskel, nihkega y_ofs) */
lv_obj_t *dash_value_with_unit(lv_obj_t *parent, int px, lv_color_t color, const char *unit,
                               int y_ofs, int unit_drop);
/* Kaar ilma nuputa (keskpunkt cx,cy; rot = algusnurk, sweep = ulatus kraadides; väärtus 0..1000) */
lv_obj_t *dash_arc(lv_obj_t *parent, int cx, int cy, int r, int width, int rot, int sweep, lv_color_t bg, lv_color_t ind);
/* Alumise rea pealkirjaga paneel (y 430, kõrgus 156) – KIIRENDUS ja RING vaated */
lv_obj_t *dash_panel(lv_obj_t *parent, int x, int w, const char *title);
lv_obj_t *dash_bar(lv_obj_t *parent, int w, int h, bool vertical);
void dash_bar_set(lv_obj_t *bar, float v, float lo, float hi);

/* Delta-riba (peidus, kui vahet pole teada): keskel 0, parimast ringist ees (delta < 0) = roheline vasakule, maas = punane paremale.
 * Täis pikkus = DASH_DELTA_RANGE sekundit. */
#define DASH_DELTA_RANGE 2.0f
typedef struct {
    lv_obj_t *bg, *fill, *mid;
    int       cx, half, px;
    int8_t    shown;  /* keskkoht; px = praegune täidetud laius märgiga (-half..half) */
} dash_delta_bar_t;
void dash_delta_bar_create(dash_delta_bar_t *b, lv_obj_t *parent, int x, int y, int w, int h);
void dash_delta_bar_set(dash_delta_bar_t *b, bool ok, float delta);
/* täidetud laius märgiga: -half (palju ees) .. +half (palju maas) */
int dash_delta_px(float delta, float range, int half);

/* Käik tekstina: "-", "N", "R", "1".. */
void dash_gear_text(const dash_state_t *s, char *buf, size_t cap);
/* Kas mõni aktiivne hoiatus käib selle signaali kohta */
bool dash_sig_alarm(const dash_state_t *s, sig_id_t sig);
/* Ühikute teisendus seadete järgi (°C → °F, bar → psi); vaated kasutavad tiles_get-i, mis teisendab ise */
dash_tile_t dash_units(dash_tile_t c);
/* Näidiku väärtus kuvatavates ühikutes (v × scale + offset) */
float dash_tile_value(const dash_state_t *s, const dash_tile_t *cfg);
/* Suurim font (px või väiksem), millega skaala äärmised väärtused mahuvad laiusse w */
int dash_fit_px(const dash_tile_t *cfg, int px, int w);
int dash_text_w(const char *t, int px);   /* teksti laius pikslites */
/* Väärtus tekstina ("--" kui pole) */
void dash_fmt(const dash_state_t *s, const dash_tile_t *cfg, char *buf, size_t cap);

/* Näidiku-plaat: silt, ühik, väärtus, riba. Värvub hoiatuse korral punaseks. */
typedef struct {
    dash_tile_t cfg;
    uint8_t     group, idx;    /* koht (tiles.h) */
    uint32_t    rev;
    lv_obj_t   *panel, *val, *bar, *lbl, *unit;
    char        last[16];
    int8_t      alarm;
    int8_t      cold;
} dash_tile_obj_t;

/* näit = tiles_get(group, idx); valiku muutumisel uuendab dash_tile_update sildi ise */
void dash_tile_create(dash_tile_obj_t *t, int group, int idx, lv_obj_t *parent,
                      int x, int y, int w, int h, int val_px);
void dash_tile_update(dash_tile_obj_t *t, const dash_state_t *s);

/* Olekulippude rida (LAUNCH, ALS, LIMIT, KNOCK, LOG) */
#define DASH_N_FLAGS 5
typedef struct {
    lv_obj_t *box[DASH_N_FLAGS];
    int8_t    on[DASH_N_FLAGS];
} dash_flags_t;
/* Loob rea, mille keskpunkt on (cx, y) */
void dash_flags_create(dash_flags_t *f, lv_obj_t *parent, int cx, int y);
void dash_flags_update(dash_flags_t *f, const dash_state_t *s);

/* Tänavarežiimi märgutuled (SEADED → Režiim = TÄNAV): nooled (rohelised) ja kaugtuled (sinine).
 * h = kõrgus, laius h × 1,3; *_x = vasak serv. AINULT RADA režiimis peidus. */
typedef struct {
    lv_obj_t  *o[3];
    int8_t     on[3], shown;
    lv_color_t col_on[3], col_off;   /* vaikimisi rohelised nooled, sinine kaugtuli */
} dash_lamps_t;
void dash_lamps_create(dash_lamps_t *l, lv_obj_t *parent, int left_x, int right_x, int high_x, int y, int h);
/* kõik tuled ühte värvi (nt ÖÖ vaade): on = põlev, off = kustunud */
void dash_lamps_tint(dash_lamps_t *l, lv_color_t on, lv_color_t off);
void dash_lamps_update(dash_lamps_t *l, const dash_state_t *s);
/* Läbisõit tekstina: "123 456 km" */
void dash_fmt_odo(char *buf, size_t cap);
/* läbisõidu silt: nähtav ainult tänavarežiimis; last = viimati näidatud tekst */
void dash_odo_update(lv_obj_t *l, char *last, size_t cap);
