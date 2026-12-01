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

// A name as kept in the journal (UTF-8), as a path again.
fs::path from_utf8(const std::string& text) {
    return fs::path(std::u8string(text.begin(), text.end()));
}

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
            if (!name.empty() && name != kMarker && from_utf8(name).filename() == from_utf8(name))
                fs::remove_all(to / from_utf8(name), ec);
    }
    for (const auto& e : fs::directory_iterator(to, ec))
        if (ends_with(utf8(e.path().filename()), kPart)) {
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
            error = "cannot read " + utf8(from) + ": " + ec.message();
            return false;
        }
        for (; it != fs::directory_iterator(); it.increment(ec)) {
            if (ec) {
                error = "cannot read " + utf8(from) + ": " + ec.message();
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
        const std::string name = utf8(src.filename());
        const fs::path dst = to / src.filename();
        const bool replace = name == "settings.ini";
        if (!replace && (fs::exists(dst, ec) || fs::is_symlink(dst, ec))) continue;
        const fs::path part = to / from_utf8(name + kPart);
        fs::remove_all(part, ec);
        ec.clear();
        fs::copy(src, part, fs::copy_options::recursive | fs::copy_options::copy_symlinks, ec);
        if (ec) return stop("cannot copy " + utf8(src) + ": " + ec.message());
        {
            std::ofstream journal(to / kJournal, std::ios::binary | std::ios::app);
            journal << name << "\n";
            journal.flush();
            if (!journal) return stop("cannot write " + utf8(to / kJournal));
        }
        fs::rename(part, dst, ec);
        if (ec && replace) {
            std::error_code ignored;
            fs::remove(dst, ignored);
            ec.clear();
            fs::rename(part, dst, ec);
        }
        if (ec) return stop("cannot put " + utf8(dst) + " in place: " + ec.message());
    }

    std::ofstream marker(to / kMarker, std::ios::binary);
    marker << "Your data from " << utf8(from) << " was copied here. That folder was left as it was.\n";
    marker.close();
    if (!marker) {
        std::error_code ignored;
        fs::remove(to / kMarker, ignored);
        return stop("cannot write " + utf8(to / kMarker));
    }
    fs::remove(to / kJournal, ec);
    return true;
}

std::string utf8(const fs::path& path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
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
