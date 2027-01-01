// SOURCE src/auto/map.cpp mapgen_place_rivers
// B65: near the equator, half the forests around a river's start become jungle
// (docs/BUGS.md).  The original, a network game and the fix off draw the
// number and leave the forest.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "native.h"
#include "win32_types.h"
#include "civ2types.h"
typedef unsigned int uint;
typedef unsigned char byte;
#include "civ2classes.h"
#include "enums.h"
enum { W = 40, H = 50 };
static GameState game;
static struct { int width, height, area; } map = {W * 2, H, W * H};
static struct { Tile *tiles; } map_data;
static Tile squares[W * H];
static struct { int land_mass, climate; } mapgen;
static struct { signed char diag_dx_table[4], diag_dy_table[4]; } diag_neighbor_bits_block = {{1, 1, -1, -1}, {-1, 1, 1, -1}};
static struct { signed char city_tile_dx_table[21], city_tile_dy_table[21]; } dir_dy_table_block = {
    {1, 2, 1, 0, -1, -2, -1, 0, 1, 2, 3, 3, 3, 2, 1, -1, -2, -3, -3, -3, 0},
    {-1, 0, 1, 2, 1, 0, -1, -2, -3, -2, -1, 1, 1, 2, 3, 3, 2, 1, -1, -1, 0}};
static uint64_t fixes;
static int draws;
static uint32_t seed;
static inline int bugfix_state(int n) { return n == 65 && fixes && game.multiplayer < 3; }
static int _rand() { draws++; seed = seed * 214013 + 2531011; return (int)(seed >> 16 & 0x7fff); }
static int map_wrap_x(int x) { return (x + W * 2) % (W * 2); }
static int map_in_bounds(int x, int y) { return x >= 0 && x < W * 2 && y >= 0 && y < H; }
static Tile *tile_at(int x, int y) { assert(map_in_bounds(x, y)); return squares + y * W + (x >> 1); }
static int tile_is_ocean(int x, int y) { return (tile_at(x, y)->terrain & 0xf) == TERRAIN_OCEAN; }
static void map_copy_tile_byte(i8 *to, i8 *from) { for (int i = 0; i < W * H; i++) to[i * sizeof(Tile)] = from[i * sizeof(Tile)]; }
static void ui_pump_messages_net() {}
#include "production.inc"

// A world of forest with a sea in every eighth column; its jungles after the
// rivers: near the equator, and elsewhere
static void world(int on, int net, int &near, int &far, int &rivers) {
    memset(squares, 0, sizeof squares);
    for (int i = 0; i < W * H; i++)
        squares[i].terrain = i % W % 8 ? TERRAIN_FOREST : TERRAIN_OCEAN;
    map_data.tiles = squares;
    mapgen.land_mass = mapgen.climate = 1;
    fixes = (uint64_t)on, game.multiplayer = net, seed = 7, draws = 0;
    mapgen_place_rivers();
    near = far = rivers = 0;
    for (int i = 0; i < W * H; i++) {
        int off = i / W - H / 2;
        rivers += squares[i].terrain >> 7;
        if ((squares[i].terrain & 0xf) == TERRAIN_JUNGLE)
            (off > -H * 3 / 10 && off < H * 3 / 10 ? near : far)++;
    }
}

int main() {
    int near, far, rivers;
    world(0, 0, near, far, rivers);
    assert(!near && !far && rivers > 20);
    world(1, 3, near, far, rivers);
    assert(!near && !far && rivers > 20);
    world(1, 0, near, far, rivers);
    printf("with the fix: %d jungles near the equator, %d elsewhere, %d river squares\n", near, far, rivers);
    assert(near > 10 && !far && rivers > 20);
    puts("ok");
    return 0;
}
