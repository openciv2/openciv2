/*
 * A scenario's own music under any file names (docs/EXTRAS.md): the tunes
 * of its playlist (.m3u, .wpl), as its author ordered them for a music
 * player beside the original, else every tune of its Music folder in the
 * order of their names (TrackNN, a track of the CD in its place, is
 * sound.c's).  The game asks for a track of the CD by chance when one ends
 * (snd_cd_play_random_track): with a list the next of it is played.
 */
#include <ctype.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "plat.h"
#include "../host/host.h"
#include "plat_files.h"

#define TUNES_MAX 256

static struct {
    char of[300];                   /* the scenario's folder it is for ("": none) */
    char *file[TUNES_MAX];          /* host paths */
    int count, next;
} tunes;

static int tune_kind(const char *name)
{
    const char *ext = strrchr(name, '.');
    return ext && (!strcasecmp(ext, ".mp3") || !strcasecmp(ext, ".ogg") || !strcasecmp(ext, ".wav"));
}

/* "TrackNN.ext": the CD's track NN (sound.c: cd_open_track) */
static int tune_is_track(const char *name)
{
    return !strncasecmp(name, "track", 5) && isdigit((unsigned char)name[5]) && isdigit((unsigned char)name[6]) &&
           name[7] == '.';
}

/* By name, numbers by their value: 2 before 10. */
static int tune_order(const void *a, const void *b)
{
    const char *s = *(char *const *)a, *t = *(char *const *)b;
    while (*s && *t) {
        if (isdigit((unsigned char)*s) && isdigit((unsigned char)*t)) {
            char *se, *te;
            unsigned long m = strtoul(s, &se, 10), n = strtoul(t, &te, 10);
            if (m != n)
                return m < n ? -1 : 1;
            s = se;
            t = te;
        } else {
            int d = tolower((unsigned char)*s) - tolower((unsigned char)*t);
            if (d)
                return d;
            s++;
            t++;
        }
    }
    return (unsigned char)*s - (unsigned char)*t;
}

static void tune_add(const char *host)
{
    if (tunes.count < TUNES_MAX && (tunes.file[tunes.count] = strdup(host)))
        tunes.count++;
}

/* A playlist's entry: a path from the scenario's folder ("Music\a.mp3"), or
   from the author's own disk, whose file is then looked for by its name in
   Music.  Never outside the scenario. */
static void tune_add_entry(char *entry)
{
    char rel[400], host[1200], *base = entry, *p;
    for (p = entry; *p; p++) {
        if (*p == '/')
            *p = '\\';
        if (*p == '\\')
            base = p + 1;
    }
    if (!tune_kind(base) || strlen(base) > 260)
        return;
    if (!strchr(entry, ':') && !strstr(entry, "..") && *entry != '\\' && strlen(entry) < sizeof rel &&
        plat_scenario_file(entry, host, sizeof host)) {
        tune_add(host);
        return;
    }
    snprintf(rel, sizeof rel, "Music\\%s", base);
    if (!strchr(base, ':') && plat_scenario_file(rel, host, sizeof host))
        tune_add(host);
}

/* XML's own characters in a .wpl's names, in place */
static void tune_unescape(char *s)
{
    static const struct { const char *name; char c; } known[] = {
        {"&amp;", '&'}, {"&apos;", '\''}, {"&quot;", '"'}, {"&#39;", '\''}, {"&lt;", '<'}, {"&gt;", '>'}};
    char *to = s;
    while (*s) {
        size_t i, n = sizeof known / sizeof *known;
        for (i = 0; i < n && strncmp(s, known[i].name, strlen(known[i].name)); i++)
            ;
        *to++ = i < n ? known[i].c : *s;
        s += i < n ? strlen(known[i].name) : 1;
    }
    *to = 0;
}

static void tune_read_list(const char *host)
{
    const char *ext = strrchr(host, '.');
    int wpl = ext && !strcasecmp(ext, ".wpl");
    char *text, *p, *end;
    size_t n;
    FILE *f;
    if (!host_file_ready(host) || !(f = fopen(host, "rb")))
        return;
    if (!(text = malloc(65536))) {
        fclose(f);
        return;
    }
    n = fread(text, 1, 65535, f);
    fclose(f);
    text[n] = 0;
    p = text;
    if (!strncmp(p, "\xef\xbb\xbf", 3))
        p += 3;
    if (wpl) {
        while ((p = strstr(p, "<media")) && (p = strstr(p, "src=\"")) && (end = strchr(p += 5, '"'))) {
            *end = 0;
            tune_unescape(p);
            tune_add_entry(p);
            p = end + 1;
        }
    } else {
        for (; *p; p = end) {
            char *last;
            end = p + strcspn(p, "\r\n");
            last = end;
            if (*end)
                *end++ = 0;
            while (last > p && (last[-1] == ' ' || last[-1] == '\t'))
                *--last = 0;
            if (*p && *p != '#')
                tune_add_entry(p);
        }
    }
    free(text);
}

/* The files of the scenario's folder sub ("Music\") with a name wanted, in
   order: each to use, until one gives tunes (lists) or all of them. */
static void tunes_of_folder(const char *dir, const char *sub, int lists)
{
    char *names[TUNES_MAX], win[1200], host[1200];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    int i, count = 0;
    snprintf(win, sizeof win, "%s\\%s*.*", dir, sub);
    if ((h = FindFirstFileA(win, &fd)) == INVALID_HANDLE_VALUE)
        return;
    do {
        const char *ext = strrchr(fd.cFileName, '.');
        int want = lists ? ext && (!strcasecmp(ext, ".m3u") || !strcasecmp(ext, ".m3u8") || !strcasecmp(ext, ".wpl"))
                         : tune_kind(fd.cFileName) && !tune_is_track(fd.cFileName);
        if (want && !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && count < TUNES_MAX &&
            (names[count] = strdup(fd.cFileName)))
            count++;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    qsort(names, (size_t)count, sizeof *names, tune_order);
    for (i = 0; i < count; i++) {
        if (!lists || !tunes.count) {
            snprintf(win, sizeof win, "%s\\%s%s", dir, sub, names[i]);
            plat_host_path(win, host, sizeof host, 0);
            if (lists)
                tune_read_list(host);
            else
                tune_add(host);
        }
        free(names[i]);
    }
}

/* The next tune of the scenario played: 1, its host path in host; 0: it has
   none of its own (or no scenario is played). */
int plat_scenario_tune(char *host, size_t n)
{
    static const char *const lists[] = {"", "Music\\", "1EXTRA_FILES\\", "1EXTRA_FILES\\Music\\",
                                        "EXTRA_FILES\\", "EXTRA_FILES\\Music\\"};
    const char *dir = plat_scenario_dir ? plat_scenario_dir() : NULL;
    int i;
    if (strcmp(tunes.of, dir ? dir : "")) {
        while (tunes.count)
            free(tunes.file[--tunes.count]);
        tunes.next = 0;
        snprintf(tunes.of, sizeof tunes.of, "%s", dir ? dir : "");
        for (i = 0; dir && i < 6 && !tunes.count; i++)
            tunes_of_folder(dir, lists[i], 1);
        for (i = 1; dir && i < 6 && !tunes.count; i += 2)
            tunes_of_folder(dir, lists[i], 0);
        if (tunes.count)
            plat_log("cdaudio: the scenario's own music, %d tunes\n", tunes.count);
    }
    if (!tunes.count)
        return 0;
    snprintf(host, n, "%s", tunes.file[tunes.next]);
    tunes.next = (tunes.next + 1) % tunes.count;
    return 1;
}

/* How many it has (after plat_scenario_tune) */
int plat_scenario_tunes(void)
{
    return tunes.count;
}
