/*
 * Vaadete näidud: mida iga koht ekraanil näitab. Vaikimisi dash_config.h tabelid; telefonist (Näidikud) saab igale
 * kohale valida kataloogist teise näidu. Valikud on püsimälus võtme "tiles" all.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "dash_config.h"

#define TILE_MAX 24      /* kohti ühes rühmas */

/* Rühmad (püsimälus indeksi järgi): uus rühm lisa ALATI lõppu, olemasolevate järjekorda ära muuda */
typedef enum {
    TG_RACE_L, TG_RACE_R, TG_RACE_B, TG_RACE2_GRID, TG_RACE2_STACK,
    TG_STREET_CENTER, TG_STREET_BAR, TG_STREET_B, TG_STREET_DIAL, TG_ANALOG, TG_NIGHT,
    TG_SWEEP_L, TG_SWEEP_R, TG_BARS, TG_BARS_MINI, TG_COCKPIT, TG_LAP_L, TG_LAP_R, TG_DATA,
    TG_COUNT
} tile_group_id_t;

typedef struct {
    const char *view, *name;   /* vaade ja rühma nimi (veebileht) */
    char        pos;           /* veebilehel: 'L' / 'R' pool laiust, 'F' täislaius */
    uint8_t     cols;          /* veerge */
    bool        colwise;       /* järjekord ülevalt alla (muidu vasakult paremale) */
    bool        brief;         /* kitsas koht: kataloogist lühike silt */
    uint8_t     n;
    const dash_tile_t *def;    /* vaikenäidud */
} tile_group_t;

typedef struct {
    uint8_t     id;            /* püsiv number (püsimälu, veeb) – ära muuda ega taaskasuta */
    const char *cat, *brief;   /* liik ja lühike silt */
    dash_tile_t t;
} tile_cat_t;

void tiles_init(void);         /* settings_init kutsub */
void tiles_save(void);         /* salvesta, kui muudetud (settings_tick kutsub) */
void tiles_reset(const char *view);   /* vaate vaikenäidud; NULL = kõik vaated */

/* Muutub, kui mõni valik või ühik (°C/°F, bar/psi) muutus – vaade võtab siis oma näidud uuesti */
uint32_t tiles_rev(void);
dash_tile_t tiles_raw(int g, int i);  /* meetrilistes ühikutes */
dash_tile_t tiles_get(int g, int i);  /* kuvatavates ühikutes */
bool tiles_custom(int g, int i);      /* valik erineb vaikimisi näidust */

const tile_group_t *tiles_group(int g);
int  tiles_catalog(const tile_cat_t **out);
int  tiles_id(int g, int i);          /* praegune näit (kataloogi id) */
int  tiles_def_id(int g, int i);      /* vaikimisi näit */
bool tiles_set(int g, int i, int id); /* false = sellist kohta või näitu pole */
