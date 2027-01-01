// SOURCE src/auto/unit_combat.cpp unit_resolve_attack_city_defenses
// SOURCE src/auto/game.cpp barbarian_raid_size
// SOURCE src/auto/ai.cpp ai_barb_head_for_city
// SOURCE src/auto/ai.cpp ai_treaties_broken
// SOURCE src/auto/unit_spy.cpp unit_bribe_distance
// SOURCE src/auto/city.cpp city_calc_unit_support
// SOURCE src/auto/city.cpp city_commodity_supply_scores
// SOURCE src/auto/unit_move.cpp unit_move_dir_expel_to_city
// SOURCE src/auto/city_production.cpp city_choose_production_count_units
// SOURCE src/auto/city_production.cpp city_choose_production_diplomat_score
// SOURCE src/auto/spaceship.cpp spaceship_add_part
// B53 to B62: slips of the original's rules and computer players, each a wrong
// variable or test (docs/BUGS.md).  Each with its fix, with the fix off and in a
// network game, where the original's rules hold.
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
#define RANK(n) ((n) == 7 ? CIV_SLOTS - 1 : (n))

static GameState game;
static Civ civs[8];
static City cities[8];
static Unit units[8];
static UnitType unit_types[UNIT_TYPE_COUNT + 2];
static Improvement improvements[IMP_COUNT + 8];
static Leader leaders[21];
static Cosmic cosmic;
static struct { int width, height; } map = {80, 50};
// by commodity, as src/data/state/city.h's: hides, wool, beads, cloth, salt ...
static union {
    int by_commodity[16];
    struct { int hides, wool, beads, cloth, salt, coal, copper, dye, wine, silk, silver, spice, gems, gold, oil, uranium; };
} commodity_supply;
static struct { uptr combat_defender_city; } sprite_picker_sprite_block;
static struct { struct { int tiles; } landmass_recs[64]; } landmass_table_block;
static struct { struct { short max_count; int label_id; } spaceship_parts[6]; } spaceship_part_table_block;
static struct { int success_pct; } spaceship_stats;
static char str_component[12], str_module[12], str_nofurther[12];
static struct { int string_ids[1]; } label_table;
static struct {
    int shield_rows, shield_support, support_unit_count, settlers_supported, aggressive_units, home_attack_units;
} city_calc;

static uint64_t plat_fixes;
static inline int bugfix_state(int n) { return (int)((plat_fixes >> n) & 1) && game.multiplayer < 3; }
static uint best_human_civ() { return game.best_human_rank; }     // (B63: key_civ_test.cpp)

static uint64_t buildings[8];                   // a city's improvements, a bit each
static int launched;                            // the civilization that launched its spaceship
static int launches;
static int int_clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int int_shift_signed(int v, int n) { return n < 0 ? v >> -n : v << n; }
static int city_has_improvement(int c, int i) { assert(c >= 0); return (int)(buildings[c] >> i & 1); }
static int civ_has_advance(int, int) { return 1; }
static int iabs(int v) { return v < 0 ? -v : v; }
static int map_distance(int x, int y, int x2, int y2) { return (iabs(x - x2) + iabs(y - y2)) / 2; }
static int map_distance_diag(int x, int y, int x2, int y2) { return map_distance(x, y, x2, y2); }
static int tile_landmass(int, int) { return 1; }
static int tile_city_owner(int, int) { return -1; }
static int tile_improvements(int, int) { return 0; }
static void city_calc_food_box_rows(int, int) {}
static int city_count_unit_support(int, int, int) { return 0; }
static int unit_goto_next_dir(int) { return 3; }
static void unit_relocate(int u, int x, int y, int) { units[u].x = (i16)x; units[u].y = (i16)y; }
static void text_set_string_arg(int, const char *) {}
static void text_set_number_arg(int, int) {}
static void text_set_label_arg(int, int) {}
static int unit_home(const Unit &u) { return u.home_city == 0xff ? -1 : u.home_city; }
static int popup_game(const char *) { return 0; }
static int ai_spaceship_race_behind(int) { return 0; }
static void spaceship_calc_stats(int, int) {}
static int civ_spaceship_launched(int civ) { return civ == launched; }
static int civ_spaceship_exists(int) { return 0; }
static void spaceship_launch(int) { launches++; }

// the members the functions use, as src/auto/ai.cpp's and city_production.cpp's
struct AiBarbMove { iptr &unit, &civ2; int &x2; iptr &y; int &y2, &check; i32 &misc; int &dy_toward; uint &x3; iptr &city; };
struct ChooseProdState {
    iptr civ; uptr civ5; int landmass2, policy, threatened, defense_urgent, unit_total, flagged_settlers, homeless_settlers;
    iptr choice; int *units_in_build, *unit_counts;
};

#include "production.inc"

static void reset() {
    memset(&game, 0, sizeof game);
    memset(civs, 0, sizeof civs);
    memset(cities, 0, sizeof cities);
    memset(units, 0, sizeof units);
    memset(buildings, 0, sizeof buildings);
    for (int i = 0; i < 8; i++) {
        cities[i].id = i + 1;
        units[i].id = i + 1;
    }
    game.human_players = 2;
    launched = -1;
    launches = 0;
}

// What CHECK gives with the original's rules and with fix N: the former in a
// network game too, and with every other fix on.
template <class F> static void both(int n, int original, int fixed, F check) {
    uint64_t others = ~(uint64_t)0 & ~((uint64_t)1 << n);
    int got[4];
    reset(), plat_fixes = 0, got[0] = check();
    reset(), plat_fixes = others, got[1] = check();
    reset(), plat_fixes = ~(uint64_t)0, got[2] = check();
    reset(), plat_fixes = (uint64_t)1 << n, game.multiplayer = 3, got[3] = check();
    if (got[0] != original || got[1] != original || got[2] != fixed || got[3] != original)
        printf("B%d: %d %d %d %d, not %d and %d\n", n, got[0], got[1], got[2], got[3], original, fixed), assert(0);
}

// The defence of 8 a city's unit has, its city with BUILDING.
static int defence(int city, int building, int domain, int flags, int *shown) {
    int strength = 8, sdi = 0, scramble = 0;
    iptr improvement = -1;
    memset(unit_types, 0, sizeof unit_types);
    units[1].type = 1;
    units[2].type = 2;
    unit_types[1].domain = (i8)domain;
    unit_types[1].flags = flags;
    unit_types[1].attack = 10;
    if (city >= 0)
        buildings[city] = (uint64_t)1 << building;
    sprite_picker_sprite_block.combat_defender_city = city;
    unit_resolve_attack_city_defenses(1, 2, 1, strength, improvement, sdi, scramble);
    if (shown)
        *shown = improvement;
    return strength;
}

static int barbarian_way(int city_y, int unit_y) {
    iptr unit = 1, civ2 = 0, y = unit_y, city = 2;
    int x2 = 10, y2 = 0, check = 0, dy = 0;
    i32 misc = 0;
    uint x3 = 0;
    cities[2].x = 20;
    cities[2].y = (i16)city_y;
    cities[2].owner = 1;
    civs[1].num_cities = 3;
    civs[1].gold = 200;
    AiBarbMove move = {unit, civ2, x2, y, y2, check, misc, dy, x3, city};
    ai_barb_head_for_city(&move);
    assert((int)x3 == 1 && units[1].goto_x == 20 && units[1].goto_y == city_y);
    return dy;
}

static int aircraft_home(int x, int y) {
    memset(unit_types, 0, sizeof unit_types);
    unit_types[1].attack = 4;
    unit_types[1].domain = DOMAIN_AIR;
    unit_types[1].role = ROLE_AIR_SUPERIORITY;
    cities[2].owner = 1;
    cities[2].x = cities[2].y = 20;
    game.num_units = 2;
    units[0].owner = 5;
    units[1].owner = 1;
    units[1].type = 1;
    units[1].home_city = 2;
    units[1].x = (i16)x;
    units[1].y = (i16)y;
    city_calc_unit_support(2);
    return city_calc.home_attack_units;
}

// silk * 10000 + silver of a city of TRIBE
static int goods(int tribe) {
    int terrain[11] = {1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1};
    civs[1].tribe = (u8)tribe;
    cities[2].owner = 1;
    cities[2].size = 6;
    city_commodity_supply_scores(2, 1, terrain, 1, 2, 1, 0, 30, 3, 0, 5);
    return commodity_supply.silk * 10000 + commodity_supply.silver;
}

static int expelled_to(int role) {
    memset(unit_types, 0, sizeof unit_types);
    unit_types[1].role = (i8)role;
    units[1].type = 1;
    game.num_cities = 5;
    for (int i = 1; i < 5; i++) {
        cities[i].owner = 2;
        cities[i].size = 3;
        cities[i].x = cities[i].y = (i16)(i * 10);      // the unit at 31, 31: city 3 is near
    }
    cities[4].size = 9;
    cities[0].owner = 1;
    unit_move_dir_expel_to_city(1, 2, 0, 31, 31);
    return units[1].x / 10;
}

// settlers flagged * 100 + without a home * 10 + counted on the landmass
static int settlers() {
    int in_build[UNIT_TYPE_COUNT] = {0}, counts[UNIT_TYPE_COUNT] = {0};
    ChooseProdState s;
    memset(&s, 0, sizeof s);
    memset(unit_types, 0, sizeof unit_types);
    unit_types[0].role = ROLE_SETTLE;
    unit_types[2].role = ROLE_DEFEND;
    s.civ = 2;
    s.landmass2 = 1;
    s.units_in_build = in_build;
    s.unit_counts = counts;
    game.num_units = 5;
    for (int i = 0; i < 5; i++)
        units[i].owner = 2, units[i].home_city = 1;
    units[0].flags = UNITF_AI_COLONIST;
    units[1].home_city = 0xff;
    units[3].type = 2;
    units[3].flags = UNITF_AI_COLONIST;
    units[4].type = 2;
    units[4].home_city = 0xff;
    city_choose_production_count_units(&s, UNIT_TYPE_COUNT);
    assert(s.unit_total == 5 && counts[2] == 2);
    return s.flagged_settlers * 100 + s.homeless_settlers * 10 + counts[0];
}

// a diplomat's score for an AI at peace with the one rival on the landmass, 1
// (human): alliance, so that it is not left out; HAVE: one is there already
static int diplomat(int have, int hate) {
    int in_build[UNIT_TYPE_COUNT] = {0}, counts[UNIT_TYPE_COUNT] = {0};
    ChooseProdState s;
    uint score = 0, defensive = 0;
    memset(&s, 0, sizeof s);
    memset(unit_types, 0, sizeof unit_types);
    s.civ = 2;
    s.civ5 = 2;
    s.landmass2 = 1;
    s.units_in_build = in_build;
    s.unit_counts = counts;
    counts[UNIT_SPY] = have;
    game.difficulty = DIFF_KING;
    civs[1].continent_cities[1] = 3;
    civs[2].continent_cities[1] = 3;
    civs[1].num_advances = civs[2].num_advances = 30;
    civs[2].treaties[1] = TREATY_PEACE | TREATY_ALLIANCE | TREATY_CONTACT;
    civs[2].attitude[0] = (i8)hate;                     // past the treaties' end
    game.power_rank[1] = 7;
    assert(city_choose_production_diplomat_score(&s, 3, UNIT_SPY, &score, &defensive));
    return (int)score;
}

static int unforgiven() {
    civs[3].reputation = 9;
    civs[2].reputation_credit[2] = 1;
    civs[2].reputation_credit[3] = 5;
    return ai_treaties_broken(2, 3);
}

// An AI of Emperor with a part added: does it launch, another having launched
// a ship that arrives in THEIRS, its own in 1950?
static int ai_launch(int theirs) {
    for (int i = 0; i < 6; i++)
        spaceship_part_table_block.spaceship_parts[i].max_count = 9;
    game.difficulty = DIFF_EMPEROR;
    spaceship_stats.success_pct = 90;
    launched = 3;
    civs[3].spaceship_arrival_year = (i16)theirs;
    civs[2].spaceship_arrival_year = 1950;
    spaceship_add_part(2, 0);
    return launches;
}

int main() {
    int shown;
    // B53: city 0's Coastal Fortress, SAM Battery and SDI, as any other's
    both(53, 8, 16, [] { return defence(0, IMP_COASTAL_FORTRESS, DOMAIN_SEA, 0, 0); });
    both(53, 8, 16, [] { return defence(0, IMP_SAM_BATTERY, DOMAIN_AIR, 0, 0); });
    both(53, 8, 16, [] { return defence(0, IMP_SDI_DEFENSE, DOMAIN_AIR, UTYPE_DESTROYED_AFTER_ATTACK, 0); });
    both(53, 0, 1, [] { defence(0, IMP_COASTAL_FORTRESS, DOMAIN_SEA, 0, 0); return (cities[0].flags & CITYF_COASTAL_FORT_USED) != 0; });
    both(53, 16, 16, [] { return defence(1, IMP_COASTAL_FORTRESS, DOMAIN_SEA, 0, 0); });
    both(53, 8, 8, [] { return defence(-1, IMP_COASTAL_FORTRESS, DOMAIN_SEA, 0, 0); });
    both(53, 8, 8, [] { return defence(-1, IMP_SAM_BATTERY, DOMAIN_AIR, 0, 0); });
    both(53, 8, 8, [] { return defence(0, IMP_COASTAL_FORTRESS, DOMAIN_LAND, 0, 0); });
    reset(), plat_fixes = ~(uint64_t)0;
    assert(defence(0, IMP_SAM_BATTERY, DOMAIN_AIR, 0, &shown) == 16 && shown == IMP_SAM_BATTERY);

    // B54: roving bands a third, restless tribes half, raging hordes all
    both(54, 12, 4, [] { game.barbarian_activity = 1; return (int)barbarian_raid_size(12); });
    both(54, 12, 6, [] { game.barbarian_activity = 2; return (int)barbarian_raid_size(12); });
    both(54, 12, 12, [] { game.barbarian_activity = 3; return (int)barbarian_raid_size(12); });
    both(54, 1, 0, [] { game.barbarian_activity = 1; return (int)barbarian_raid_size(1); });

    // B55: toward the city's row
    both(55, 1, -1, [] { return barbarian_way(10, 30); });
    both(55, 1, 0, [] { return barbarian_way(30, 30); });
    both(55, 1, 1, [] { return barbarian_way(40, 30); });

    // B56: a Communist owner's units cost as 10 from the capital at most, whoever bribes
    both(56, 25, 10, [] { civs[2].government = GOV_COMMUNISM; return unit_bribe_distance(1, 2, 25); });
    both(56, 10, 25, [] { civs[1].government = GOV_COMMUNISM; return unit_bribe_distance(1, 2, 25); });
    both(56, 5, 5, [] { civs[2].government = GOV_COMMUNISM; return unit_bribe_distance(1, 2, 5); });

    // B57: an aircraft is at home in the city only
    both(57, 1, 1, [] { return aircraft_home(20, 20); });
    both(57, 1, 0, [] { return aircraft_home(20, 40); });
    both(57, 1, 0, [] { return aircraft_home(50, 20); });
    both(57, 0, 0, [] { return aircraft_home(50, 40); });

    // B58: the Aztecs' silver twice, their silk as others'
    reset(), plat_fixes = 0;
    int others = goods(0), silk = others / 10000, silver = others % 10000;
    assert(silk > 0 && silver > 0);
    both(58, silk * 2 * 10000 + silver, silk * 10000 + silver * 2, [] { return goods(10); });
    both(58, silk * 2 * 10000 + silver, silk * 2 * 10000 + silver, [] { return goods(11); });   // the Chinese
    both(58, others, others, [] { return goods(0); });

    // B59: an expelled unit to its nearest city (the original: the first); a diplomat to the biggest
    both(59, 1, 3, [] { return expelled_to(ROLE_ATTACK); });
    both(59, 4, 4, [] { return expelled_to(ROLE_DIPLOMACY); });

    // B60: the settlers are the settlers
    both(60, 3, 112, settlers);

    // B61: the treaty with the rival, and what was forgiven it
    both(61, 10, 999, [] { return diplomat(1, 0); });
    both(61, 10, 11, [] { return diplomat(0, 0); });
    both(61, 11, 11, [] { return diplomat(0, TREATY_PEACE); });
    both(61, 8, 4, unforgiven);

    // B62: no half-built spaceship after another computer's that arrives first
    both(62, 1, 0, [] { return ai_launch(1940); });
    both(62, 1, 1, [] { return ai_launch(1960); });
    puts("ok");
    return 0;
}
