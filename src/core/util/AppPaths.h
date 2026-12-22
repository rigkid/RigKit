#pragma once
#include <filesystem>
#include <string>
#include <string_view>

namespace rigkit {
namespace appPaths {

/// Convert a UTF-8 path string to std::filesystem::path without touching the
/// process ANSI codepage on Windows. Direct passthrough on POSIX.
std::filesystem::path toPath(std::string_view utf8);

/// Convert std::filesystem::path to a UTF-8 string without touching the process
/// ANSI codepage on Windows. Normalizes NFD to NFC on macOS when non-ASCII.
std::string fromPath(const std::filesystem::path& p);

/// Convert std::filesystem::path to a UTF-8 string with `/` separators
/// (portable `.rig` / `.rigz` paths without Windows ANSI codepage conversion).
std::string fromPathGeneric(const std::filesystem::path& p);

/**
 * @brief Lexically normalize a UTF-8 path string.
 * @details Strips short Windows extended-length prefixes (verbatim UNC and drive
 * prefixes), preserves root slashes, and strips trailing separators on non-root paths.
 */
std::string normalizePath(std::string_view utf8);

/// Call once at process start (from main argv) so all paths are exe-relative.
/// On Windows also sets the console to UTF-8 so log lines keep their punctuation.
/// Safe to call again; later calls are ignored once initialized.
void init(int argc, char* argv[]);

#if defined(__ANDROID__)
/// Writable app-internal root from JNI (`Context.getFilesDir()`). Overrides
/// `RIGKIT_ANDROID_INTERNAL_DATA` when non-empty. Call before init() when possible.
void setAndroidInternalDataPath(const std::string& path);
#endif

/// Directory containing the running executable (never depends on cwd).
std::string getExecutableDir();

/// Join @p base and @p relative with native separators (lexically normal string).
/// Prefer this over string concat with "/" so Windows logs stay consistent.
std::string joinPath(const std::string& base, const std::string& relative);

/// Shipped runtime data next to the app: `<exeDir>/data` (fonts, samples).
/// Never cwd-relative. Not affected by Data Path override.
std::string getDataDir();

/// User data root for settings / workspaces / themes.
/// Override via setUserDataDir / Preferences Data Path; empty override = getDataDir().
std::string getUserDataDir();

/// OS user-config dir for this executable (`%APPDATA%/RigKit/<exe>`, etc.).
/// Survives wiping `<exeDir>/data` on a clean rebuild.
std::string getOsConfigDir();

/// Per-user model weights shared by every RigKit app on this machine (never per-app).
/// Root: `RIGKIT_MODELS_DIR` when set (relative resolves against getExecutableDir()),
/// else `%LOCALAPPDATA%/RigKit/models`, `~/Library/Application Support/RigKit/models`, or
/// `$XDG_DATA_HOME|~/.local/share/RigKit/models`. Lane folders: `llm`, `diffusion`, `vision`.
/// Pure path math - does not create the directory. Empty @p lane returns the root.
std::string getSharedModelsDir(const std::string& lane = {});

/// Set user-data override (empty clears). Relative paths resolve against getExecutableDir().
void setUserDataDir(const std::string& path);
/// Current override string as stored (empty = using default getDataDir()).
std::string getUserDataDirOverride();

/// Load override from OS user config (survives clean builds of `<exeDir>/data`).
void loadUserDataDirOverride();
/// Persist current override to OS user config (or remove the pointer when cleared).
bool saveUserDataDirOverride();

/// UI / content fonts: `<data>/fonts` (shipped tree).
std::string getFontsDir();

std::string getUserSettingsFile();
std::string getWorkspacesDir();
/// User color-scheme JSON: `<userData>/user/themes` (shipped catalog is `data/themes`).
std::string getThemesDir();
/// UI layout persistence path (rigImGui may write imgui.ini here).
std::string getUiIniPath();
std::string getManifestPath();

} // namespace appPaths
} // namespace rigkit
