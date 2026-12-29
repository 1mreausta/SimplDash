#include "tiles.h"
#include <string.h>
#include "dash_common.h"
#include "settings.h"
#include "store.h"

static const dash_tile_t RACE_L[] = DASH_TILES_LEFT, RACE_R[] = DASH_TILES_RIGHT, RACE_B[] = DASH_TILES_BOTTOM;
static const dash_tile_t R2_GRID[] = DASH_STREET_GRID;
static const dash_tile_t R2_STACK[] = { DASH_STREET_STACK_L1, DASH_STREET_STACK_L2, DASH_STREET_STACK_R };
static const dash_tile_t ST_CENTER[] = DASH_GAUGES_CENTER, ST_BOTTOM[] = DASH_GAUGES_BOTTOM;
static const dash_tile_t ST_BAR[] = { DASH_GAUGES_BAR_LEFT, DASH_GAUGES_BAR_RIGHT };
static const dash_tile_t ST_DIAL[] = { DASH_GAUGES_DIAL };
static const dash_tile_t ANALOG[] = DASH_CLASSIC_SMALL, NIGHT[] = DASH_NIGHT;
static const dash_tile_t SWEEP_L[] = DASH_SWEEP_LEFT, SWEEP_R[] = DASH_SWEEP_RIGHT;
static const dash_tile_t BARS[] = DASH_BARS, BARS_MINI[] = DASH_BARS_MINI, COCKPIT[] = DASH_COCKPIT;
static const dash_tile_t LAP_L[] = DASH_LAP_LEFT, LAP_R[] = DASH_LAP_RIGHT, DATA[] = DASH_DATA_ROWS;

#define G(view, name, pos, cols, colwise, brief, a) { view, name, pos, cols, colwise, brief, sizeof(a) / sizeof(a[0]), a }
static const tile_group_t GROUPS[TG_COUNT] = {
    [TG_RACE_L]        = G("RACE", "Vasak tulp", 'L', 1, false, false, RACE_L),
    [TG_RACE_R]        = G("RACE", "Parem tulp", 'R', 1, false, false, RACE_R),
    [TG_RACE_B]        = G("RACE", "Alumine rida", 'F', 3, false, false, RACE_B),
    [TG_RACE2_GRID]    = G("RACE 2", "Keskel all", 'F', 3, false, false, R2_GRID),
    [TG_RACE2_STACK]   = G("RACE 2", "Segmentribad: 2 vasakul, 1 paremal", 'F', 3, false, true, R2_STACK),
    [TG_STREET_CENTER] = G("TÄNAV", "Keskmine tulp", 'F', 1, false, true, ST_CENTER),
    [TG_STREET_BAR]    = G("TÄNAV", "Püstribad: vasak ja parem", 'F', 2, false, true, ST_BAR),
    [TG_STREET_B]      = G("TÄNAV", "Alumine rida", 'F', 2, false, false, ST_BOTTOM),
    [TG_STREET_DIAL]   = G("TÄNAV", "Kiiruse all", 'F', 1, false, false, ST_DIAL),
    [TG_ANALOG]        = G("ANALOOG", "Väikesed kellad: vasak ja parem", 'F', 2, false, true, ANALOG),
    [TG_NIGHT]         = G("ÖÖ", "Alumine rida", 'F', 3, false, true, NIGHT),
    [TG_SWEEP_L]       = G("KIIRUS", "Vasak tulp", 'L', 1, false, false, SWEEP_L),
    [TG_SWEEP_R]       = G("KIIRUS", "Parem tulp", 'R', 1, false, false, SWEEP_R),
    [TG_BARS]          = G("TULBAD", "Kaardid vasakult paremale", 'F', 3, false, false, BARS),
    [TG_BARS_MINI]     = G("TULBAD", "Käigu kõrval: 2 vasakul, 2 paremal", 'F', 2, false, true, BARS_MINI),
    [TG_COCKPIT]       = G("KOKPIT", "Keskmised kaardid", 'F', 2, true, false, COCKPIT),
    [TG_LAP_L]         = G("RING", "Vasak tulp", 'L', 1, false, false, LAP_L),
    [TG_LAP_R]         = G("RING", "Parem tulp", 'R', 1, false, false, LAP_R),
    [TG_DATA]          = G("ANDMED", "Tabel", 'F', 2, true, false, DATA),
};
#define FITS(a) _Static_assert(sizeof(a) / sizeof(a[0]) <= TILE_MAX, "liiga palju näite: " #a)
FITS(DATA); FITS(COCKPIT); FITS(RACE_B); FITS(R2_GRID);

/* Kataloog. Id-d on püsivad: uus näit saab järgmise vaba numbri. Skaala (min, max) on ribade ja kellade jaoks. */
#define C(id, cat, brief, sig, label, unit, dec, scale, lo, hi) { id, cat, brief, { sig, label, unit, dec, scale, lo, hi, 0 } }
#define N_CUST 8
static tile_cat_t s_cat[80 + N_CUST] = {
#define K "Mootor"
    C(1,  K, "RPM",    SIG_RPM,           "PÖÖRDED",     "rpm",  0, 1, 0, DASH_RPM_MAX),
    C(10, K, "TPS",    SIG_TPS,           "TPS",         "%",    0, 1, 0, 100),
    C(20, K, "AKU",    SIG_BATT,          "AKU",         "V",    1, 1, 10, 15),
    C(39, K, "PAAK",   SIG_FUEL_TANK,     "KÜTUSEPAAK",  "L",    1, 1, 0, 60),
    C(14, K, "E%",     SIG_ETHANOL,       "ETANOOL",     "%",    0, 1, 0, 100),
    C(40, K, "KNOCK",  SIG_KNOCK_COUNT,   "KNOCK",       "",     0, 1, 0, 50),
    C(41, K, "K TIPP", SIG_KNOCK_PEAK,    "KNOCK TIPP",  "",     0, 1, 0, 1000),
    C(42, K, "K KORR", SIG_KNOCK_CORR,    "KNOCK KORR",  "°",    1, 1, -10, 0),
#undef K
#define K "Rõhud"
    C(3,  K, "BOOST",  SIG_BOOST_BAR,     "ÜLERÕHK",     "bar",  2, 1, -1, 2.5f),
    C(17, K, "ÕLI",    SIG_OIL_PRESS,     "ÕLI RÕHK",    "bar",  1, 0.01f, 0, 7),
    C(18, K, "KÜTUS",  SIG_FUEL_PRESS,    "KÜTUSE RÕHK", "bar",  1, 0.01f, 0, 6),
    C(34, K, "VESI R", SIG_CLT_PRESS,     "VEE RÕHK",    "bar",  1, 0.01f, 0, 3),
    C(35, K, "WG",     SIG_WG_PRESS,      "WG RÕHK",     "bar",  2, 0.01f, 0, 3),
    C(4,  K, "MAP",    SIG_MAP,           "MAP",         "kPa",  0, 1, 0, 350),
    C(36, K, "SIHT",   SIG_BOOST_TARGET,  "RÕHU SIHT",   "kPa",  0, 1, 0, 350),
    C(37, K, "B DUTY", SIG_BOOST_DUTY,    "BOOST DUTY",  "%",    0, 1, 0, 100),
    C(38, K, "BARO",   SIG_BARO,          "ÕHURÕHK",     "kPa",  0, 1, 80, 110),
#undef K
#define K "Temperatuurid"
    C(15, K, "VESI",   SIG_CLT,           "VESI",        "°C",   0, 1, 40, 120),
    C(16, K, "ÕLI T",  SIG_OIL_TEMP,      "ÕLI TEMP",    "°C",   0, 1, 40, 150),
    C(19, K, "IAT",    SIG_IAT,           "SISSELASE",   "°C",   0, 1, 0, 80),
    C(31, K, "ECU T",  SIG_ECU_TEMP,      "ECU TEMP",    "°C",   0, 1, 0, 100),
    C(32, K, "KAST",   SIG_TRANS_TEMP,    "KASTI TEMP",  "°C",   0, 1, 20, 150),
    C(33, K, "DIFF",   SIG_DIFF_TEMP,     "DIFRI TEMP",  "°C",   0, 1, 20, 150),
    C(21, K, "EGT",    SIG_EGT_MAX,       "EGT MAX",     "°C",   0, 1, 0, 1100),
    C(22, K, "EGT V",  SIG_EGT_DIFF,      "EGT VAHE",    "°C",   0, 1, 0, 200),
    C(23, K, "EGT1",   SIG_EGT1,          "EGT 1",       "°C",   0, 1, 0, 1100),
    C(24, K, "EGT2",   SIG_EGT2,          "EGT 2",       "°C",   0, 1, 0, 1100),
    C(25, K, "EGT3",   SIG_EGT3,          "EGT 3",       "°C",   0, 1, 0, 1100),
    C(26, K, "EGT4",   SIG_EGT4,          "EGT 4",       "°C",   0, 1, 0, 1100),
    C(27, K, "EGT5",   SIG_EGT5,          "EGT 5",       "°C",   0, 1, 0, 1100),
    C(28, K, "EGT6",   SIG_EGT6,          "EGT 6",       "°C",   0, 1, 0, 1100),
    C(29, K, "EGT7",   SIG_EGT7,          "EGT 7",       "°C",   0, 1, 0, 1100),
    C(30, K, "EGT8",   SIG_EGT8,          "EGT 8",       "°C",   0, 1, 0, 1100),
#undef K
#define K "Segu ja süüde"
    C(5,  K, "AFR",    SIG_AFR,           "AFR",         "",     1, 1, 10, 18),
    C(6,  K, "LAMBDA", SIG_LAMBDA,        "LAMBDA",      "",     2, 1, 0.6f, 1.4f),
    C(8,  K, "LAMB A", SIG_LAMBDA_A,      "LAMBDA A",    "",     2, 1, 0.6f, 1.4f),
    C(9,  K, "LAMB B", SIG_LAMBDA_B,      "LAMBDA B",    "",     2, 1, 0.6f, 1.4f),
    C(7,  K, "L SIHT", SIG_LAMBDA_TARGET, "LAMBDA SIHT", "",     2, 1, 0.6f, 1.4f),
    C(44, K, "KORR A", SIG_LAMBDA_CORR_A, "KORR. A",     "%",    1, 1, -25, 25),
    C(45, K, "KORR B", SIG_LAMBDA_CORR_B, "KORR. B",     "%",    1, 1, -25, 25),
    C(43, K, "TRIM",   SIG_FUEL_TRIM,     "KÜTUSE TRIM", "%",    1, 1, -25, 25),
    C(12, K, "DUTY",   SIG_FUEL_DUTY,     "INJ. DUTY",   "%",    0, 1, 0, 100),
    C(13, K, "INJ",    SIG_FUEL_PW,       "INJ. AEG",    "ms",   2, 1, 0, 20),
    C(11, K, "SÜÜDE",  SIG_IGN_ANGLE,     "SÜÜDE",       "°",    1, 1, -10, 45),
#undef K
#define K "Sõit"
    C(2,  K, "KIIRUS", SIG_SPEED,         "KIIRUS",      "km/h", 0, 1, 0, DASH_SPEED_MAX),
    C(59, K, "VEDAV",  SIG_DRIVEN_SPEED,  "VEDAV TELG",  "km/h", 0, 1, 0, DASH_SPEED_MAX),
    C(60, K, "VABA",   SIG_UNDRIVEN_SPEED, "VABA TELG",  "km/h", 0, 1, 0, DASH_SPEED_MAX),
    C(50, K, "KÄIK",   SIG_GEAR,          "KÄIK",        "",     0, 1, 0, 6),
    C(46, K, "LIBIS",  SIG_WHEEL_SLIP,    "LIBISEMINE",  "%",    1, 1, 0, 50),
    C(47, K, "L SIHT", SIG_TARGET_SLIP,   "LIBIS. SIHT", "%",    1, 1, 0, 50),
    C(53, K, "TC",     SIG_TC_POWER_LIMIT, "TC PIIRANG", "%",    0, 1, 0, 100),
    C(48, K, "G PIKI", SIG_ACC_FWD,       "G PIKI",      "g",    2, 1, -1.5f, 1.5f),
    C(49, K, "G KÜLG", SIG_ACC_RIGHT,     "G KÜLG",      "g",    2, 1, -1.5f, 1.5f),
#undef K
#define K "ECU"
    C(51, K, "SEADE",  SIG_TUNE_SELECTOR, "SEADE",       "",     0, 1, 0, 8),
    C(52, K, "B TASE", SIG_BOOST_TABLE,   "BOOST TASE",  "",     0, 1, 0, 8),
    C(54, K, "S KATK", SIG_IGN_CUT,       "SÜÜTE KATK.", "%",    0, 1, 0, 100),
    C(55, K, "K KATK", SIG_FUEL_CUT,      "KÜTUSE KATK.", "%",   0, 1, 0, 100),
    C(56, K, "VIGA",   SIG_ERROR_CODE,    "VEAKOOD",     "",     0, 1, 0, 1000),
    C(57, K, "VEAD",   SIG_ERROR_COUNT,   "VIGADE ARV",  "",     0, 1, 0, 20),
    C(58, K, "SÜNK",   SIG_LOST_SYNC,     "SÜNK. KADU",  "",     0, 1, 0, 20),
#undef K
#define K "Lisasisendid"
    C(61, K, "AIN1",   SIG_AIN1,          "AIN 1",       "",     1, 1, 0, 5),
    C(62, K, "AIN2",   SIG_AIN2,          "AIN 2",       "",     1, 1, 0, 5),
    C(63, K, "AIN3",   SIG_AIN3,          "AIN 3",       "",     1, 1, 0, 5),
    C(64, K, "AIN4",   SIG_AIN4,          "AIN 4",       "",     1, 1, 0, 5),
    C(101, K, "KAN1",  SIG_USER_CH1,      "KANAL 1",     "",     1, 1, 0, 100),
    C(102, K, "KAN2",  SIG_USER_CH2,      "KANAL 2",     "",     1, 1, 0, 100),
    C(103, K, "KAN3",  SIG_USER_CH3,      "KANAL 3",     "",     1, 1, 0, 100),
    C(104, K, "KAN4",  SIG_USER_CH4,      "KANAL 4",     "",     1, 1, 0, 100),
    C(105, K, "KAN5",  SIG_USER_CH5,      "KANAL 5",     "",     1, 1, 0, 100),
    C(106, K, "KAN6",  SIG_USER_CH6,      "KANAL 6",     "",     1, 1, 0, 100),
    C(107, K, "KAN7",  SIG_USER_CH7,      "KANAL 7",     "",     1, 1, 0, 100),
    C(108, K, "KAN8",  SIG_USER_CH8,      "KANAL 8",     "",     1, 1, 0, 100),
    C(109, K, "KAN9",  SIG_USER_CH9,      "KANAL 9",     "",     1, 1, 0, 100),
    C(110, K, "KAN10", SIG_USER_CH10,     "KANAL 10",    "",     1, 1, 0, 100),
    C(111, K, "KAN11", SIG_USER_CH11,     "KANAL 11",    "",     1, 1, 0, 100),
    C(112, K, "KAN12", SIG_USER_CH12,     "KANAL 12",    "",     1, 1, 0, 100),
#undef K
    /* 121–128: DASH_CUSTOM_CAN kanalid, lisatakse tiles_init-is */
};
static int s_ncat;

static struct { uint8_t v[TG_COUNT][TILE_MAX]; } s_sel;   /* kataloogi id; 0 = vaikimisi */
static uint32_t s_rev = 1;
static bool s_dirty;

static const tile_cat_t *by_id(int id)
{
    for (int i = 0; id && i < s_ncat; i++) if (s_cat[i].id == id) return &s_cat[i];
    return NULL;
}

static bool valid(int g, int i)
{
    return g >= 0 && g < TG_COUNT && i >= 0 && i < GROUPS[g].n;
}

static void changed(void)
{
    s_rev++;
    s_dirty = true;
    settings_changed();   /* settings_tick salvestab ~2 s pärast viimast muutust */
}

void tiles_init(void)
{
    static const dash_can_ch_t CUST[] = DASH_CUSTOM_CAN;
    for (s_ncat = 0; s_cat[s_ncat].id && s_cat[s_ncat].id < 121; s_ncat++) {}
    for (int i = 0; i < (int)(sizeof(CUST) / sizeof(CUST[0])) && i < N_CUST; i++) {
        if (!CUST[i].id) continue;
        s_cat[s_ncat++] = (tile_cat_t){ (uint8_t)(121 + i), "Oma CAN-kanalid", CUST[i].name,
                                        { SIG_CUST1 + i, CUST[i].name, CUST[i].unit ? CUST[i].unit : "", 1, 1, 0, 100, 0 } };
    }
    memset(&s_sel, 0, sizeof(s_sel));
    store_load_grow("tiles", &s_sel, sizeof(s_sel));
    s_dirty = false;
    s_rev++;
}

void tiles_save(void)
{
    if (s_dirty) store_save("tiles", &s_sel, sizeof(s_sel));
    s_dirty = false;
}

void tiles_reset(const char *view)
{
    for (int g = 0; g < TG_COUNT; g++) if (!view || !strcmp(view, GROUPS[g].view)) memset(s_sel.v[g], 0, TILE_MAX);
    changed();
}

uint32_t tiles_rev(void)
{
    return s_rev << 2 | (g_set.unit_temp_f ? 2u : 0) | (g_set.unit_press_psi ? 1u : 0);
}

dash_tile_t tiles_raw(int g, int i)
{
    const dash_tile_t *d = &GROUPS[g].def[i];
    const tile_cat_t *c = by_id(s_sel.v[g][i]);   /* tundmatu id (vanem püsivara) = vaikimisi */
    if (!c) return *d;
    dash_tile_t t = c->t;
    if (GROUPS[g].brief) t.label = c->brief;
    if (d->bar_max <= d->bar_min) t.bar_min = t.bar_max = 0;   /* selles kohas riba pole */
    return t;
}

dash_tile_t tiles_get(int g, int i) { return dash_units(tiles_raw(g, i)); }
bool tiles_custom(int g, int i) { return by_id(s_sel.v[g][i]) != NULL; }
const tile_group_t *tiles_group(int g) { return &GROUPS[g]; }

int tiles_catalog(const tile_cat_t **out)
{
    *out = s_cat;
    return s_ncat;
}

int tiles_def_id(int g, int i)
{
    for (int k = 0; k < s_ncat; k++) if (s_cat[k].t.sig == GROUPS[g].def[i].sig) return s_cat[k].id;
    return 0;
}

int tiles_id(int g, int i)
{
    return tiles_custom(g, i) ? s_sel.v[g][i] : tiles_def_id(g, i);
}

bool tiles_set(int g, int i, int id)
{
    if (!valid(g, i) || !by_id(id)) return false;
    const uint8_t v = id == tiles_def_id(g, i) ? 0 : (uint8_t)id;
    if (v != s_sel.v[g][i]) {
        s_sel.v[g][i] = v;
        changed();
    }
    return true;
}
