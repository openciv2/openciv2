// SOURCE src/platform/scenario_music.c tune_kind
// SOURCE src/platform/scenario_music.c tune_is_track
// SOURCE src/platform/scenario_music.c tune_order
// SOURCE src/platform/scenario_music.c tune_add
// SOURCE src/platform/scenario_music.c tune_add_entry
// SOURCE src/platform/scenario_music.c tune_unescape
// SOURCE src/platform/scenario_music.c tune_read_list
// SOURCE src/platform/scenario_music.c tunes_of_folder
// SOURCE src/platform/scenario_music.c plat_scenario_tune
// A scenario's own music (docs/EXTRAS.md): its playlist's tunes in their
// order (.m3u, .wpl; paths of the author's disk by the file's name), else
// its Music folder's by name, 2 before 10, TrackNN left to the CD's tracks;
// MIDI never; again from the first after the last.
#include <cassert>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <unistd.h>
#ifdef _WIN32
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#endif

struct Any { void *p; template <class T> operator T *() const { return (T *)p; } };
typedef void *HANDLE;
struct WIN32_FIND_DATAA { unsigned dwFileAttributes; char cFileName[260]; };
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define TUNES_MAX 256
static struct { char of[300]; char *file[TUNES_MAX]; int count, next; } tunes;

static std::string scenario;                        // the scenario's folder ("": none)
static std::map<std::string, std::string> files;    // its files, their texts
static const char *folder() { return scenario.empty() ? nullptr : scenario.c_str(); }
static const char *(*plat_scenario_dir)(void) = folder;
static void plat_log(const char *, ...) {}
static int host_file_ready(const char *) { return 1; }
static void plat_host_path(const char *win, char *host, size_t n, int) { snprintf(host, n, "%s", win); }
static int plat_scenario_file(const char *rel, char *host, size_t n)
{
    for (const char *sub : {"\\", "\\1EXTRA_FILES\\", "\\EXTRA_FILES\\"}) {
        std::string path = scenario + sub + rel;
        if (files.count(path)) {
            snprintf(host, n, "%s", path.c_str());
            return 1;
        }
    }
    return 0;
}
static std::vector<std::string> found;
static size_t at;
static int FindNextFileA(HANDLE, WIN32_FIND_DATAA *fd)
{
    if (at == found.size())
        return 0;
    fd->dwFileAttributes = 0;
    snprintf(fd->cFileName, sizeof fd->cFileName, "%s", found[at++].c_str());
    return 1;
}
static HANDLE FindFirstFileA(const char *spec, WIN32_FIND_DATAA *fd)
{
    std::string dir(spec, strlen(spec) - 3);
    found.clear();
    at = 0;
    for (auto &f : files)
        if (f.first.compare(0, dir.size(), dir) == 0 && f.first.find('\\', dir.size()) == std::string::npos)
            found.push_back(f.first.substr(dir.size()));
    return FindNextFileA(nullptr, fd) ? (HANDLE)&found : INVALID_HANDLE_VALUE;
}
static void FindClose(HANDLE) {}
static FILE *open_text(const char *path)
{
    FILE *f = tmpfile();
    assert(f);
    fwrite(files[path].data(), 1, files[path].size(), f);
    rewind(f);
    return f;
}
#define fopen(path, mode) open_text(path)
#define malloc(n) (Any{std::malloc(n)})
#include "production.inc"
#undef malloc
#undef fopen

static std::string play(const char *name, std::map<std::string, std::string> in, int n)
{
    files.clear();
    for (auto &f : in)
        files[std::string(name) + "\\" + f.first] = f.second;
    scenario = name;
    std::string all;
    char host[1200];
    for (int i = 0; i < n && plat_scenario_tune(host, sizeof host); i++)
        all += std::string(host + strlen(name) + 1) + "|";
    return all;
}

int main()
{
    char host[1200];
    assert(!plat_scenario_tune(host, sizeof host));                 // (no scenario)
    // no playlist: the folder's, numbers by their value, from the first again
    assert(play("A", {{"Music\\10 - c.mp3", ""}, {"Music\\2 - b.ogg", ""}, {"Music\\1 - a.WAV", ""}, {"Music\\x.mid", ""},
                      {"Music\\Track02.mp3", ""}}, 4) ==
           "Music\\1 - a.WAV|Music\\2 - b.ogg|Music\\10 - c.mp3|Music\\1 - a.WAV|");
    // a .m3u: its order; the author's own disk by name; what is not there, MIDI and what is outside left out
    std::map<std::string, std::string> m = {{"Music\\a.mp3", ""}, {"Music\\b.mp3", ""}, {"Music\\c.mp3", ""}, {"t\\d.mp3", ""},
        {"list.m3u", "\xef\xbb\xbf#EXTM3U\r\n#EXTINF:1,B\r\nMusic\\b.mp3\r\nC:\\My Music\\a.mp3 \r\nmissing.mp3\r\nMusic\\x.mid\r\n"
                     "..\\..\\secret.mp3\r\nt/d.mp3"}};
    assert(play("B", m, 4) == "Music\\b.mp3|Music\\a.mp3|t\\d.mp3|Music\\b.mp3|");
    // a .wpl, in Music, its names with XML's characters
    assert(play("C", {{"Music\\list.wpl", "<?wpl version=\"1.0\"?><smil><body><seq><media src=\"Rock &amp; Roll.mp3\"/>\n"
                                          "<media cid=\"1\" src=\"..\\Music\\a.mp3\"/></seq></body></smil>"},
                      {"Music\\a.mp3", ""}, {"Music\\Rock & Roll.mp3", ""}, {"Music\\z.mp3", ""}}, 3) ==
           "Music\\Rock & Roll.mp3|Music\\a.mp3|Music\\Rock & Roll.mp3|");
    // a playlist of MIDI files alone: none of its own (as Heroes 2's); with MP3s beside them, those
    assert(play("D", {{"l.m3u", "Music\\a.mid\n"}, {"Music\\a.mid", ""}}, 1) == "");
    assert(play("E", {{"l.m3u", "Music\\a.mid\n"}, {"Music\\a.mid", ""}, {"Music\\a.mp3", ""}}, 1) == "Music\\a.mp3|");
    // 1EXTRA_FILES
    assert(play("F", {{"1EXTRA_FILES\\Music\\a.mp3", ""}}, 1) == "1EXTRA_FILES\\Music\\a.mp3|");
    assert(play("G", {{"EXTRA_FILES\\Music\\a.mp3", ""}}, 1) == "EXTRA_FILES\\Music\\a.mp3|");
    scenario.clear();
    assert(!plat_scenario_tune(host, sizeof host) && !tunes.count); // (no longer played)
    printf("a scenario's own music: passed\n");
    return 0;
}
