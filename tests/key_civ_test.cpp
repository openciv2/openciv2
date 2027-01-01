// SOURCE src/include/auto_common.h human_civ_at
// SOURCE src/include/auto_common.h best_human_civ
// SOURCE src/include/auto_common.h worst_human_civ
// SOURCE src/auto/civ.cpp civ_research_cost
// B63 (docs/BUGS.md): research costs compare with the strongest human, not
// with the civilization whose number is that human's rank ("Key Civ").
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
static GameState game;
static Civ civs[CIV_MAX];
static struct { int year_increment, tech_paradigm; } scenario;
static Cosmic cosmic;
static uint64_t fixes;
static inline int bugfix_state(int n) { return (int)(fixes >> n & 1) && game.multiplayer < 3; }
static int int_clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
#include "production.inc"

// An Emperor game: the human is civilization 2, with 30 advances, of RANK;
// the computer's 5 has 33, 7 and the others 21.
static void begin(int on, int net, int rank) {
    memset(&game, 0, sizeof game);
    memset(civs, 0, sizeof civs);
    fixes = on ? (uint64_t)1 << 63 : 0;
    game.multiplayer = (u8)net;
    game.difficulty = DIFF_EMPEROR;
    game.turn = 200;
    game.num_advances = 67;
    game.human_players = 1 << 2;
    cosmic.tech_paradigm = 10;
    for (int civ = 1; civ < 8; civ++) {
        civs[civ].num_advances = civ == 2 ? 30 : civ == 5 ? 33 : 21;
        game.civ_by_rank[civ] = (u8)civ;
    }
    game.civ_by_rank[2] = (u8)rank, game.civ_by_rank[rank] = 2;   // (swapped)
    game.best_human_rank = game.worst_human_rank = (u8)rank;
}

int main() {
    for (int net = 0; net < 4; net += 3) {
        // as the original: the strongest human's rank, 7, taken for civilization 7
        begin(net != 0, net, 7);
        assert(best_human_civ() == 7 && worst_human_civ() == 7);
        int ahead = civ_research_cost(2);
        begin(net != 0, net, 5);        // and 5, which is ahead of the human
        assert(best_human_civ() == 5);
        assert(civ_research_cost(2) < ahead);
    }
    int human = 0, ai = 0, leader = 0;
    for (int rank = 1; rank < 8; rank++) {  // fixed: the same at any rank
        begin(1, 0, rank);
        assert(best_human_civ() == 2 && worst_human_civ() == 2);
        if (rank == 1)
            human = civ_research_cost(2), ai = civ_research_cost(3), leader = civ_research_cost(5);
        assert(human == civ_research_cost(2) && ai == civ_research_cost(3) && leader == civ_research_cost(5));
    }
    // multiplier, by the formula: 14 and no more or less for the human; 9 behind
    // it and 10 + 1 ahead for the computers; half as much again and a half of that
    assert(human == (14 + 5 + (19 * 3 >> 2)) * 30);
    printf("human %d, behind %d, ahead %d\n", human, ai, leader);
    assert(ai == (9 + (9 * 3 >> 2)) * 21);
    assert(leader == (11 + 6 + (17 * 3 >> 2)) * 33);
    // no human left, and a number out of range: the original's
    begin(1, 0, 7), game.best_human_rank = 0;
    assert(best_human_civ() == 0);
    begin(1, 0, 7), game.civ_by_rank[7] = 200;
    assert(best_human_civ() == 7);
    puts("ok");
    return 0;
}
