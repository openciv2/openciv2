/*
 * (port) A scenario's own files (docs/EXTRAS.md): the folder of the scenario
 * played, where the platform layer looks for its pictures, videos, sounds
 * and music before the game's (src/platform/files.c: plat_scenario_file).
 */
#include "game.h"
#include "../platform/plat_files.h"
#include "../platform/hd.h"

/* The scenario's folder as the game has it, or NULL: none is played. */
static const char *scenario_folder(void)
{
    const char *dir = (const char *)&net_map_lock_slots_block.scenario_dir_path, *home = (const char *)&game_dirs.home;
    return *dir && *home && strcasecmp(dir, home) ? dir : NULL;
}

/* Whether the High Council opens: always with Classic graphics; with HD
   graphics only where the scenario played has council videos of its own
   (docs/HD-GRAPHICS.md). */
extern "C" int council_available(void)
{
    char host[1200];
    return !hd_art || plat_scenario_file("Video\\COUNCIL0.AVI", host, sizeof host);
}

/* Whether the throne room is improved in a scenario: the original has none
   in scenarios; one that brings its own room does. */
extern "C" int scenario_throne_room(void)
{
    return plat_scenario_picture("pv.dll", 100);
}

static const struct ScenarioFolder {
    ScenarioFolder() { plat_scenario_dir = scenario_folder; }
} scenario_folder_known;
