// SOURCE src/auto/city.cpp city_happy_clamp_stage
// SOURCE src/auto/city.cpp city_calc_trade_happiness
// B52: the citizens luxuries make happy, one for every 2, are kept in a signed
// byte: from 256 luxuries the original has none happy.  Fixed: as many as the
// city has.  With the fix off, and in a network game, the original's.
#include <cassert>
#include <cstdio>
#include <cstring>
#include "native.h"
#include "win32_types.h"
#include "civ2types.h"
typedef unsigned int uint;
typedef unsigned short ushort;
typedef unsigned char byte;
#include "civ2classes.h"
#include "enums.h"
#include "../../tests/normal_game.inc"
static_assert(sizeof(void *) == 4, "run with a 32-bit compiler");

static GameState game;
static Civ civs[8];
static City cities[4];
static Unit units[4];
static UnitType unit_types[62];
static Cosmic cosmic;
// the members of CityCalc the two functions use, as src/data/state/city.h's
static struct {
    int trade_corruption, total_trade, happy_count, unhappy_count, angry_count, lux_total, science_total, tax_total;
    int aggressive_units, home_attack_units, martial_law_units, unassigned_citizens, total_shields;
    int route_trade_values[3], yield_totals[3];
    i8 happy_by_stage[8], unhappy_by_stage[8], angry_by_stage[8];
} city_calc;

static uint64_t plat_fixes;
static inline int bugfix_state(int n) { return (int)((plat_fixes >> n) & 1) && game.multiplayer < 3; }

static int luxuries;
static int int_clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int city_calc_corruption(int, int, int, int) { return 0; }
static void city_calc_commodity_demand(int) {}
static int map_road_connection(int, int, int, int, int) { return 0; }
static int city_has_improvement(int, int) { return 0; }
static int civ_has_advance(int, int) { return 0; }
static int civ_has_wonder(int, int) { return 0; }
static int wonder_get_city(int) { return -1; }
static int tile_first_unit(int, int) { return -1; }
static int unit_next_in_stack(int) { return -1; }
static void city_split_trade(int, int, int, int) { city_calc.lux_total = luxuries; }

#include "production.inc"

// The city's happy citizens after its luxuries, and at the end.
static int happy(int size, int lux) {
    memset(&city_calc, 0, sizeof city_calc);
    cities[1].size = (i8)size;
    cities[1].owner = 1;
    luxuries = lux;
    city_calc_trade_happiness(1);
    assert(city_calc.happy_by_stage[1] >= 0 && city_calc.happy_by_stage[1] <= size);
    return city_calc.happy_by_stage[1];
}

int main() {
    cosmic.unhappy_size = 7;
    cosmic.riot_factor = 14;
    game.human_players = 2;
    civs[1].government = GOV_MONARCHY;
    civs[1].num_cities = 1;

    for (int size = 1; size <= 40; size++)          // the same below 256
        for (int lux = 0; lux < 256; lux++) {
            plat_fixes = 0;
            int original = happy(size, lux);
            plat_fixes = (uint64_t)1 << 52;
            assert(happy(size, lux) == original);
        }

    // issue #41: the original's city has no happy citizen from 256 luxuries
    plat_fixes = 0;
    int most = happy(20, 254);
    assert(most > 0);
    assert(happy(20, 256) == 0 && happy(20, 510) == 0);
    plat_fixes = (uint64_t)1 << 52;
    for (int lux = 254; lux < 3000; lux++)
        assert(happy(20, lux) == most);
    for (int lux = 254; lux < 3000; lux++)
        assert(happy(127, lux) == happy(127, 254));

    // a network game computes what the original does
    game.multiplayer = 3;
    assert(happy(20, 256) == 0);
    return 0;
}
