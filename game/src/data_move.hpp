// A player's data taken from the folder the game used before (portable.txt's data folder, or the system's usual place)
// into the one RecompLauncher gives it (--data-dir, the same folder as RECOMPLAUNCHER_DATA), once. No SDL here, so the
// tests can run it.
#pragma once

#include <filesystem>
#include <string>

namespace data_move {

// Written in the new folder after everything was copied: the only sign the data was taken over.
inline constexpr const char* kMarker = ".copied-from-old-data-folder";

// Copies every item of `from` into `to`: each to "<name>.part" first, renamed into place once it was copied whole. An
// item already in `to` is kept, except settings.ini, which `from`'s replaces. The originals are never moved or removed.
// The marker is written last. What a copy that was cut short left (its ".part" items and the items it had already put
// in place, which the old folder may have changed since) is removed first, and it starts again.
// True when the game is to use `to`: the marker is there (from this start or an earlier one), or there is nothing to
// take over (`from` is empty or not there). False when the copy did not finish: the game keeps using `from` this start,
// and `error` says why.
bool adopt(const std::filesystem::path& from, const std::filesystem::path& to, std::string& error);

// The path as UTF-8, for messages and the files written here (on Windows, path::string() throws when the path has
// characters the system's code page cannot hold, like a Greek user name).
std::string utf8(const std::filesystem::path& path);

// The folder SDL_GetPrefPath(org, app) gives, without making it.
std::filesystem::path pref_path(const char* org, const char* app);

}  // namespace data_move
