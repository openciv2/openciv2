/*
 * Services of the platform layer used by the game's C runtime
 * (src/native/crt.cpp): Windows paths, the clock and diagnostics.
 *
 * Windows paths map to host paths the way Wine maps them: "Z:\a\b" is
 * "/a/b"; the game directory is the current directory; any other drive
 * letter is the game directory too.  Names match case-insensitively.
 */
#ifndef CIV2_PLAT_FILES_H
#define CIV2_PLAT_FILES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Host path for a Windows path; for_create: the last component may not exist. */
void plat_host_path(const char *win, char *host, size_t n, int for_create);
/* The folder of the scenario played, as the game has it (NULL: none);
   the game's (src/game/scenario_files.cpp). */
extern const char *(*plat_scenario_dir)(void);
/* The scenario's own file for the game folder's rel ("VIDEO\\OPENING.AVI"),
   in its folder or that folder's (1)EXTRA_FILES: 1, its host path in host. */
int plat_scenario_file(const char *rel, char *host, size_t n);
/* Whether the scenario has a picture library (module, "mk.dll") of its own
   with the picture id. */
int plat_scenario_picture(const char *module, int id);
/* The next tune of the scenario's own music (scenario_music.c): 1, its host
   path in host; 0: it has none.  How many there are. */
int plat_scenario_tune(char *host, size_t n);
int plat_scenario_tunes(void);
extern int plat_music_any;      /* the game plays a track of its choice next: any of the scenario's will do (sound.c) */
int plat_chdir(const char *win);
int plat_getcwd(char *win, int n);
void plat_win_path(const char *host, char *win, size_t n);   /* a host path as the game sees it */
int64_t plat_time(void);                /* seconds since 1970 (virtual in replay) */
void plat_trace_rand(unsigned value, const char *caller);   /* caller: function name */
unsigned plat_srand(unsigned seed);         /* the seed to use (CIV2_SEED forces one) */
void plat_suspicious(const char *fmt, ...);  /* see plat.h */
void plat_fatal(const char *fmt, ...);

#ifdef __cplusplus
}
#endif
#endif
