// Taking a player's data from the folder the game used before into RecompLauncher's, once: a fresh start, a start with
// old data, a copy cut short (the old folder stays in use, the next start finishes), a finished copy not done again,
// the old settings.ini over the one already in the new folder, and an old folder with a Greek name.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "data_move.hpp"

namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                   \
        }                                                                                 \
    } while (0)

static void put(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}

static std::string get(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::ostringstream s;
    s << f.rdbuf();
    return s.str();
}

int main() {
    const fs::path root = fs::temp_directory_path() / "ffcc_test_data_move";
    std::error_code ec;
    fs::remove_all(root, ec);
    const fs::path old_dir = root / "old", data = root / "recompdata";
    const fs::path marker = data / data_move::kMarker;
    std::string error;

    // A fresh start: no old folder. The new one is used and the marker written.
    fs::create_directories(data);
    CHECK(data_move::adopt(old_dir, data, error));
    CHECK(fs::exists(marker));
    fs::remove_all(root);

    // Old data: everything copied, the originals left, the old settings.ini over the one the launcher wrote; another
    // item already in the new folder is kept.
    put(old_dir / "settings.ini", "scale = 4\n");
    put(old_dir / "saves" / "cfie.sav", "save");
    put(old_dir / "game" / "manifest.ini", "format = 1\n");
    put(old_dir / "game" / "cfie.nds", "rom");
    put(old_dir / "logs" / "ffcc.log", "old log");
    put(data / "settings.ini", "scale = 2\n");
    put(data / "logs" / "ffcc.log", "new log");
    error.clear();
    CHECK(data_move::adopt(old_dir, data, error));
    CHECK(error.empty());
    CHECK(fs::exists(marker));
    CHECK(get(data / "settings.ini") == "scale = 4\n");
    CHECK(get(data / "saves" / "cfie.sav") == "save");
    CHECK(get(data / "game" / "manifest.ini") == "format = 1\n");
    CHECK(get(data / "game" / "cfie.nds") == "rom");
    CHECK(get(data / "logs" / "ffcc.log") == "new log");
    CHECK(get(old_dir / "saves" / "cfie.sav") == "save");
    CHECK(get(old_dir / "settings.ini") == "scale = 4\n");
    CHECK(!fs::exists(data / "saves.part") && !fs::exists(data / "settings.ini.part"));

    // Done once: a later start copies nothing again, even over what changed since.
    put(data / "saves" / "cfie.sav", "newer save");
    put(old_dir / "settings.ini", "scale = 8\n");
    CHECK(data_move::adopt(old_dir, data, error));
    CHECK(get(data / "saves" / "cfie.sav") == "newer save");
    CHECK(get(data / "settings.ini") == "scale = 4\n");
    fs::remove_all(root);

    // A copy that was stopped (the game killed) after putting some items in place, and the game played on from the old
    // folder since: those items are taken away and copied again, never kept out of date.
    put(old_dir / "saves" / "cfie.sav", "played on");
    put(old_dir / "logs" / "ffcc.log", "old log");
    put(data / "saves" / "cfie.sav", "from the stopped copy");
    put(data / "logs.part" / "ffcc.log", "half");
    put(data / ".copying-items", "saves\n");
    put(data / "mine.txt", "made in the new folder");
    error.clear();
    CHECK(data_move::adopt(old_dir, data, error));
    CHECK(fs::exists(marker));
    CHECK(get(data / "saves" / "cfie.sav") == "played on");
    CHECK(get(data / "logs" / "ffcc.log") == "old log");
    CHECK(get(data / "mine.txt") == "made in the new folder");
    CHECK(!fs::exists(data / "logs.part") && !fs::exists(data / ".copying-items"));
    fs::remove_all(root);

#ifndef _WIN32
    // Cut short: a file that cannot be read stops the copy. No marker, no half item in place, the old folder is to be
    // used. Once it can be read, the next start cleans up and finishes.
    put(old_dir / "settings.ini", "scale = 4\n");
    put(old_dir / "saves" / "cfie.sav", "save");
    put(old_dir / "saves" / "cfip.sav", "eu save");
    fs::permissions(old_dir / "saves" / "cfip.sav", fs::perms::none);
    put(data / "settings.ini", "scale = 2\n");
    put(data / "game.part" / "junk", "left from before");
    const bool readable_anyway = static_cast<bool>(std::ifstream(old_dir / "saves" / "cfip.sav"));  // (root reads it)
    if (!readable_anyway) {
        error.clear();
        CHECK(!data_move::adopt(old_dir, data, error));
        CHECK(!error.empty());
        CHECK(!fs::exists(marker));
        CHECK(!fs::exists(data / "saves"));
        CHECK(!fs::exists(data / "saves.part"));
        CHECK(!fs::exists(data / "game.part"));
        CHECK(!fs::exists(data / ".copying-items"));
        fs::permissions(old_dir / "saves" / "cfip.sav", fs::perms::owner_read | fs::perms::owner_write);
        error.clear();
        CHECK(data_move::adopt(old_dir, data, error));
        CHECK(fs::exists(marker));
        CHECK(get(data / "saves" / "cfie.sav") == "save");
        CHECK(get(data / "saves" / "cfip.sav") == "eu save");
        CHECK(get(data / "settings.ini") == "scale = 4\n");
    } else {
        std::fprintf(stderr, "skipped the cut-short copy (unreadable files can be read here)\n");
    }
    fs::permissions(old_dir / "saves" / "cfip.sav", fs::perms::owner_all, ec);
    fs::remove_all(root, ec);
#endif

    // An old folder and an item with letters outside the system's code page (a Greek user name): copied, the marker
    // names the folder in UTF-8, and a stopped copy's journal names the item in UTF-8 too.
    const std::string item = "\xce\xb1\xcf\x81\xcf\x87\xce\xb5\xce\xaf\xce\xbf.txt";  // (UTF-8)
    auto u8 = [](const std::string& text) { return fs::path(std::u8string(text.begin(), text.end())); };
    const fs::path greek_old = root / u8("\xce\x93\xce\xb9\xcf\x8e\xcf\x81\xce\xb3\xce\xbf\xcf\x82") / "old";
    put(greek_old / "saves" / "cfie.sav", "save");
    put(greek_old / u8(item), "item");
    put(data / u8(item), "from the stopped copy");
    put(data / u8(item + ".part"), "half");
    put(data / ".copying-items", item + "\n");
    error.clear();
    CHECK(data_move::adopt(greek_old, data, error));
    CHECK(error.empty());
    CHECK(get(data / "saves" / "cfie.sav") == "save");
    CHECK(get(data / u8(item)) == "item");
    CHECK(!fs::exists(data / u8(item + ".part")));
    CHECK(get(marker).find(data_move::utf8(greek_old)) != std::string::npos);
    CHECK(!fs::exists(data / ".copying-items"));
    fs::remove_all(root, ec);

    // Where SDL_GetPrefPath would be, without making it.
    const fs::path pref = data_move::pref_path("FFCCEOT-Recomp", "EchoesOfTime");
    CHECK(pref.filename() == "EchoesOfTime");

    if (failures) std::fprintf(stderr, "%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
