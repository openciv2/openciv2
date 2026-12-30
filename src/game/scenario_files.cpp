/*
 * (port) A scenario's own files (docs/EXTRAS.md): the folder of the scenario
 * played, where the platform layer looks for its pictures, videos, sounds
 * and music before the game's (src/platform/files.c: plat_scenario_file).
 */
#include "game.h"
#include "../platform/plat_files.h"

/* The scenario's folder as the game has it, or NULL: none is played. */
static const char *scenario_folder(void)
{
    const char *dir = (const char *)&net_map_lock_slots_block.scenario_dir_path, *home = (const char *)&game_dirs.home;
    return *dir && *home && strcasecmp(dir, home) ? dir : NULL;
}

static const struct ScenarioFolder {
    ScenarioFolder() { plat_scenario_dir = scenario_folder; }
} scenario_folder_known;
