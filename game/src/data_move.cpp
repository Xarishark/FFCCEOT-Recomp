#include "data_move.hpp"

#include <cstdlib>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;

namespace data_move {

namespace {

const std::string kPart = ".part";
// The items an unfinished copy put in place, one name a line: written before each is renamed into place.
const char* const kJournal = ".copying-items";

bool ends_with(const std::string& s, const std::string& end) {
    return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}

// Takes away what an unfinished copy left: its "<name>.part" items, and the items it put in place (the game kept
// using the old folder after it, so they may be out of date). Only ever what the copy itself made.
void undo(const fs::path& to) {
    std::error_code ec;
    {
        std::ifstream journal(to / kJournal, std::ios::binary);
        std::string name;
        while (std::getline(journal, name))
            if (!name.empty() && name != kMarker && fs::path(name).filename() == fs::path(name)) fs::remove_all(to / name, ec);
    }
    for (const auto& e : fs::directory_iterator(to, ec))
        if (ends_with(e.path().filename().string(), kPart)) {
            std::error_code ignored;
            fs::remove_all(e.path(), ignored);
        }
    fs::remove(to / kJournal, ec);
}

}  // namespace

bool adopt(const fs::path& from, const fs::path& to, std::string& error) {
    std::error_code ec;
    if (fs::exists(to / kMarker, ec)) return true;
    undo(to);

    std::vector<fs::path> items;
    if (fs::is_directory(from, ec)) {
        fs::directory_iterator it(from, ec);
        if (ec) {
            error = "cannot read " + from.string() + ": " + ec.message();
            return false;
        }
        for (; it != fs::directory_iterator(); it.increment(ec)) {
            if (ec) {
                error = "cannot read " + from.string() + ": " + ec.message();
                return false;
            }
            std::error_code same;
            if (!fs::equivalent(it->path(), to, same)) items.push_back(it->path());
        }
    }
    if (items.empty()) {
        // Nothing to take over: the new folder is used either way.
        std::ofstream(to / kMarker, std::ios::binary).close();
        return true;
    }

    auto stop = [&](const std::string& why) {
        error = why;
        undo(to);
        return false;
    };
    for (const fs::path& src : items) {
        const std::string name = src.filename().string();
        const fs::path dst = to / src.filename();
        const bool replace = name == "settings.ini";
        if (!replace && (fs::exists(dst, ec) || fs::is_symlink(dst, ec))) continue;
        const fs::path part = to / (name + kPart);
        fs::remove_all(part, ec);
        ec.clear();
        fs::copy(src, part, fs::copy_options::recursive | fs::copy_options::copy_symlinks, ec);
        if (ec) return stop("cannot copy " + src.string() + ": " + ec.message());
        {
            std::ofstream journal(to / kJournal, std::ios::binary | std::ios::app);
            journal << name << "\n";
            journal.flush();
            if (!journal) return stop("cannot write " + (to / kJournal).string());
        }
        fs::rename(part, dst, ec);
        if (ec && replace) {
            std::error_code ignored;
            fs::remove(dst, ignored);
            ec.clear();
            fs::rename(part, dst, ec);
        }
        if (ec) return stop("cannot put " + dst.string() + " in place: " + ec.message());
    }

    std::ofstream marker(to / kMarker, std::ios::binary);
    marker << "Your data from " << from.string() << " was copied here. That folder was left as it was.\n";
    marker.close();
    if (!marker) {
        std::error_code ignored;
        fs::remove(to / kMarker, ignored);
        return stop("cannot write " + (to / kMarker).string());
    }
    fs::remove(to / kJournal, ec);
    return true;
}

fs::path pref_path(const char* org, const char* app) {
    fs::path base;
#if defined(_WIN32)
    if (const wchar_t* appdata = _wgetenv(L"APPDATA")) base = appdata;
#elif defined(__APPLE__)
    if (const char* home = std::getenv("HOME")) base = fs::path(home) / "Library" / "Application Support";
#else
    if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg)
        base = xdg;
    else if (const char* home = std::getenv("HOME"))
        base = fs::path(home) / ".local" / "share";
#endif
    if (base.empty()) return {};
    return base / org / app;
}

}  // namespace data_move
