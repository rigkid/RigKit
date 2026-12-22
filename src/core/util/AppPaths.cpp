#include "AppPaths.h"

#include <cctype>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <TargetConditionals.h>
#include <mach-o/dyld.h>
#include <pwd.h>
#include <unistd.h>
#else
#include <pwd.h>
#include <unistd.h>
#endif

namespace rigkit {
namespace appPaths {
namespace {

std::filesystem::path g_exeDir;
std::filesystem::path g_exePath; // full path to the running binary (for app id)
std::filesystem::path g_dataDir; // `<exeDir>/data` (or macOS `.app/Contents/Resources/data`)
std::filesystem::path
	g_manifestPath; // `<exeDir>/app.json` (or macOS `Contents/Resources/app.json`)
std::filesystem::path g_userDataOverride; // empty = use getDataDir()
bool g_ready = false;

#if defined(__ANDROID__)
std::filesystem::path g_androidInternalRoot;

std::filesystem::path androidInternalRoot() {
	if (!g_androidInternalRoot.empty()) {
		return g_androidInternalRoot;
	}
	if (const char* env = std::getenv("RIGKIT_ANDROID_INTERNAL_DATA"); env && *env) {
		return toPath(env);
	}
	return {};
}
#endif

#if defined(__APPLE__) && defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
// iOS sandbox: HOME points at the app container (device and Simulator). Same layout
// as NSApplicationSupportDirectory without pulling in Foundation/ObjC.
std::filesystem::path iosApplicationSupportRoot() {
	const char* home = std::getenv("HOME");
	if (home && *home) {
		return std::filesystem::path(home) / "Library" / "Application Support" / "RigKit";
	}
	return {};
}
#endif

bool isSep(char c) {
	return c == '/' || c == '\\';
}

bool asciiIEqual(std::string_view a, std::string_view b) {
	if (a.size() != b.size()) {
		return false;
	}
	for (size_t i = 0; i < a.size(); ++i) {
		const unsigned char ca = static_cast<unsigned char>(a[i]);
		const unsigned char cb = static_cast<unsigned char>(b[i]);
		if (std::tolower(ca) != std::tolower(cb)) {
			return false;
		}
	}
	return true;
}

// Strip Win32 extended-length prefix when the shorter form stays below MAX_PATH
// (260), keeping logs/UI/JSON readable while preserving `\\?\` when required
// for >MAX_PATH Win32 wide API calls.
std::string stripExtendedPrefix(std::string_view s) {
	constexpr size_t kMaxLegacyPath = 260;
	if (s.size() >= 8 && s.substr(0, 4) == "\\\\?\\" && asciiIEqual(s.substr(4, 4), "UNC\\")) {
		const std::string_view tail = s.substr(8);
		if (!tail.empty() && 2 + tail.size() < kMaxLegacyPath) {
			std::string out;
			out.reserve(2 + tail.size());
			out.append("\\\\");
			out.append(tail);
			return out;
		}
	}
	if (s.size() >= 7 && s.substr(0, 4) == "\\\\?\\" &&
		std::isalpha(static_cast<unsigned char>(s[4])) && s[5] == ':' && isSep(s[6])) {
		const std::string_view tail = s.substr(4);
		if (tail.size() < kMaxLegacyPath) {
			return std::string(tail);
		}
	}
	return std::string(s);
}

// Minimum length that must never be trimmed when stripping trailing separators.
size_t rootPrefixLength(std::string_view s) {
	if (s.empty()) {
		return 0;
	}
	// Windows drive root: `C:\` or `C:/` must keep its trailing separator so it
	// does not turn into drive-relative `C:`.
	if (s.size() >= 3 && std::isalpha(static_cast<unsigned char>(s[0])) && s[1] == ':' &&
		isSep(s[2])) {
		return 3;
	}
	// UNC prefix: `\\server\share` or `//server/share` (keep at least `\\server`).
	if (s.size() >= 2 && isSep(s[0]) && isSep(s[1])) {
		size_t pos = 2;
		while (pos < s.size() && !isSep(s[pos])) {
			++pos;
		}
		if (pos == s.size()) {
			return s.size();
		}
		++pos; // separator after host
		while (pos < s.size() && !isSep(s[pos])) {
			++pos;
		}
		return pos;
	}
	// POSIX root `/`.
	if (isSep(s[0])) {
		return 1;
	}
	return 0;
}

std::string stripTrailingSeparators(std::string s) {
	const size_t minLen = rootPrefixLength(s);
	while (s.size() > minLen && isSep(s.back())) {
		s.pop_back();
	}
	return s;
}

#if defined(__APPLE__)
std::string normalizeNfcApple(const std::string& utf8) {
	bool asciiOnly = true;
	for (unsigned char c : utf8) {
		if (c >= 0x80u) {
			asciiOnly = false;
			break;
		}
	}
	if (asciiOnly) {
		return utf8;
	}
	CFStringRef src =
		CFStringCreateWithBytes(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(utf8.data()),
								static_cast<CFIndex>(utf8.size()), kCFStringEncodingUTF8, false);
	if (!src) {
		return utf8;
	}
	CFMutableStringRef mut = CFStringCreateMutableCopy(kCFAllocatorDefault, 0, src);
	CFRelease(src);
	if (!mut) {
		return utf8;
	}
	CFStringNormalize(mut, kCFStringNormalizationFormC);
	const CFIndex maxBytes =
		CFStringGetMaximumSizeForEncoding(CFStringGetLength(mut), kCFStringEncodingUTF8) + 1;
	std::string out(static_cast<size_t>(maxBytes), '\0');
	const Boolean ok = CFStringGetCString(mut, out.data(), maxBytes, kCFStringEncodingUTF8);
	CFRelease(mut);
	if (!ok) {
		return utf8;
	}
	out.resize(std::strlen(out.c_str()));
	return out;
}
#endif

std::filesystem::path safeCurrentPath() {
	std::error_code ec;
	auto cwd = std::filesystem::current_path(ec);
	if (ec) {
		return {};
	}
	return cwd;
}

std::filesystem::path join(const std::filesystem::path& a, std::string_view b) {
	if (b.empty()) {
		return a;
	}
	return a / toPath(b);
}

std::string normalizeUtf8Path(std::string_view utf8) {
	if (utf8.empty()) {
		return {};
	}
	const std::string stripped = stripExtendedPrefix(utf8);
#if defined(_WIN32)
	// MinGW/libstdc++ lexically_normal() collapses leading `\\` to `\`, breaking
	// Windows UNC (`\\host\share`) and extended-length (`\\?\...`) roots. Keep the
	// root prefix intact and normalize only the tail below it.
	auto normalizeTail = [](std::string_view tail) -> std::string {
		while (!tail.empty() && isSep(tail.front())) {
			tail.remove_prefix(1);
		}
		if (tail.empty()) {
			return {};
		}
		std::string norm = stripTrailingSeparators(fromPath(toPath(tail).lexically_normal()));
		// Clamp `..` at the share/drive root, matching `C:\..\foo` -> `C:\foo`.
		while (norm == ".." || norm.rfind("..\\", 0) == 0 || norm.rfind("../", 0) == 0) {
			if (norm.size() <= 2) {
				norm.clear();
				break;
			}
			norm.erase(0, 3);
		}
		if (norm == ".") {
			norm.clear();
		}
		return norm;
	};

	if (stripped.size() >= 8 && stripped.substr(0, 4) == "\\\\?\\" &&
		asciiIEqual(stripped.substr(4, 4), "UNC\\")) {
		size_t pos = 8;
		while (pos < stripped.size() && !isSep(stripped[pos])) {
			++pos;
		}
		const std::string_view host = std::string_view(stripped).substr(8, pos - 8);
		if (pos < stripped.size()) {
			++pos;
		}
		const size_t shareStart = pos;
		while (pos < stripped.size() && !isSep(stripped[pos])) {
			++pos;
		}
		const std::string_view share =
			std::string_view(stripped).substr(shareStart, pos - shareStart);
		std::string out = "\\\\?\\UNC\\";
		out.append(host);
		if (!share.empty()) {
			out.push_back('\\');
			out.append(share);
		}
		const std::string tail = normalizeTail(std::string_view(stripped).substr(pos));
		if (!tail.empty()) {
			out.push_back('\\');
			out.append(tail);
		}
		return out;
	}

	if (stripped.size() >= 7 && stripped.substr(0, 4) == "\\\\?\\" &&
		std::isalpha(static_cast<unsigned char>(stripped[4])) && stripped[5] == ':' &&
		isSep(stripped[6])) {
		std::string out = stripped.substr(0, 6);
		out.push_back('\\');
		const std::string tail = normalizeTail(std::string_view(stripped).substr(7));
		if (!tail.empty()) {
			out.append(tail);
		}
		return out;
	}

	if (stripped.size() >= 2 && isSep(stripped[0]) && isSep(stripped[1]) &&
		!(stripped.size() >= 3 && stripped[2] == '?')) {
		size_t pos = 2;
		while (pos < stripped.size() && isSep(stripped[pos])) {
			++pos;
		}
		const size_t hostStart = pos;
		while (pos < stripped.size() && !isSep(stripped[pos])) {
			++pos;
		}
		const std::string_view host = std::string_view(stripped).substr(hostStart, pos - hostStart);
		if (!host.empty()) {
			if (pos < stripped.size()) {
				++pos;
			}
			const size_t shareStart = pos;
			while (pos < stripped.size() && !isSep(stripped[pos])) {
				++pos;
			}
			const std::string_view share =
				std::string_view(stripped).substr(shareStart, pos - shareStart);
			std::string out = "\\\\";
			out.append(host);
			if (!share.empty()) {
				out.push_back('\\');
				out.append(share);
			}
			const std::string tail = normalizeTail(std::string_view(stripped).substr(pos));
			if (!tail.empty()) {
				out.push_back('\\');
				out.append(tail);
			}
			return out;
		}
	}
#endif
	return stripTrailingSeparators(
		stripExtendedPrefix(fromPath(toPath(stripped).lexically_normal())));
}

std::string pathStr(const std::filesystem::path& p) {
	if (p.empty()) {
		return {};
	}
	return normalizeUtf8Path(fromPath(p));
}

std::filesystem::path resolveExeDirFromArgv0(const char* argv0) {
	namespace fs = std::filesystem;
	if (!argv0 || !*argv0) {
		return safeCurrentPath();
	}
	std::error_code ec;
	fs::path p = toPath(argv0);
	if (p.is_relative()) {
		p = fs::absolute(p, ec);
	}
	if (!ec && fs::exists(p, ec)) {
		return p.parent_path();
	}
	return safeCurrentPath();
}

std::filesystem::path resolveExePathPlatform(const char* argv0) {
	namespace fs = std::filesystem;
#if defined(_WIN32)
	std::wstring wide(512, L'\0');
	for (;;) {
		const DWORD n = GetModuleFileNameW(nullptr, wide.data(), static_cast<DWORD>(wide.size()));
		if (n == 0) {
			wide.clear();
			break;
		}
		if (n < wide.size()) {
			wide.resize(n);
			break;
		}
		if (wide.size() >= 32768) {
			wide.clear();
			break;
		}
		wide.resize(wide.size() * 2);
	}
	if (!wide.empty()) {
		return toPath(stripExtendedPrefix(fromPath(fs::path(std::move(wide)))));
	}
#elif defined(__APPLE__)
	uint32_t size = 0;
	_NSGetExecutablePath(nullptr, &size);
	if (size > 0) {
		std::vector<char> buf(size);
		if (_NSGetExecutablePath(buf.data(), &size) == 0) {
			std::error_code ec;
			fs::path p = fs::weakly_canonical(fs::path(buf.data()), ec);
			if (!ec) {
				return p;
			}
			return fs::path(buf.data());
		}
	}
#else
	std::string buf(4096, '\0');
	for (;;) {
		const ssize_t n = readlink("/proc/self/exe", buf.data(), buf.size());
		if (n < 0) {
			buf.clear();
			break;
		}
		if (static_cast<size_t>(n) < buf.size()) {
			buf.resize(static_cast<size_t>(n));
			break;
		}
		if (buf.size() >= 65536) {
			buf.clear();
			break;
		}
		buf.resize(buf.size() * 2);
	}
	if (!buf.empty()) {
		// Linux appends " (deleted)" when the running binary is unlinked/replaced.
		constexpr std::string_view kDeleted = " (deleted)";
		if (buf.size() > kDeleted.size() &&
			buf.compare(buf.size() - kDeleted.size(), kDeleted.size(), kDeleted) == 0) {
			std::error_code ec;
			if (!fs::exists(fs::path(buf), ec)) {
				buf.resize(buf.size() - kDeleted.size());
			}
		}
		return fs::path(std::move(buf));
	}
#endif
	(void)argv0;
	return {};
}

void resolveDerivedDirs() {
	namespace fs = std::filesystem;
	g_dataDir = g_exeDir / "data";
	g_manifestPath = g_exeDir / "app.json";
#if defined(__ANDROID__)
	// Shipped assets are usually extracted under `<internal>/data`; config/user data
	// also live on internal storage (see osConfigRoot / sharedDataRoot).
	if (const fs::path internal = androidInternalRoot(); !internal.empty()) {
		g_dataDir = internal / "data";
		const fs::path internalManifest = internal / "app.json";
		std::error_code ec;
		if (fs::is_regular_file(internalManifest, ec)) {
			g_manifestPath = internalManifest;
		}
	}
#elif defined(__APPLE__) && defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
	// iOS `.app` bundles keep deploy-time `data/` next to the executable.
	(void)0;
#elif defined(__APPLE__)
	// Packaged macOS `.app` bundles place read-only resources in `Contents/Resources`.
	// Dev builds (`<exeDir>/data`) win whenever `<exeDir>/data` exists.
	if (g_exeDir.filename() == "MacOS" && g_exeDir.parent_path().filename() == "Contents") {
		const fs::path resources = g_exeDir.parent_path() / "Resources";
		std::error_code ec;
		if (fs::is_directory(resources, ec)) {
			const fs::path resData = resources / "data";
			if (!fs::is_directory(g_dataDir, ec) && fs::is_directory(resData, ec)) {
				g_dataDir = resData;
			}
			const fs::path resManifest = resources / "app.json";
			if (!fs::is_regular_file(g_manifestPath, ec) && fs::is_regular_file(resManifest, ec)) {
				g_manifestPath = resManifest;
			}
		}
	}
#endif
}

void ensureInit() {
	if (!g_ready) {
		// Fallback if main forgot init - cwd-based, last resort only.
		g_exeDir = safeCurrentPath();
		resolveDerivedDirs();
		g_ready = true;
	}
}

std::string appId() {
	ensureInit();
	if (!g_exePath.empty()) {
		const std::string stem = fromPath(g_exePath.stem());
		if (!stem.empty()) {
			return stem;
		}
	}
	return "rigkit";
}

#if defined(_WIN32)
std::filesystem::path envPathWin(const wchar_t* name) {
	if (const wchar_t* val = _wgetenv(name); val && *val) {
		return std::filesystem::path(val);
	}
	return {};
}
#endif

std::filesystem::path osConfigRoot() {
	namespace fs = std::filesystem;
#if defined(_WIN32)
	if (auto appData = envPathWin(L"APPDATA"); !appData.empty()) {
		return appData / "RigKit";
	}
	if (auto profile = envPathWin(L"USERPROFILE"); !profile.empty()) {
		return profile / "AppData" / "Roaming" / "RigKit";
	}
#elif defined(__ANDROID__)
	if (const fs::path internal = androidInternalRoot(); !internal.empty()) {
		return internal / "RigKit";
	}
#elif defined(__APPLE__) && defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
	if (const fs::path root = iosApplicationSupportRoot(); !root.empty()) {
		return root;
	}
#elif defined(__APPLE__)
	const char* home = std::getenv("HOME");
	if (!home || !*home) {
		if (const passwd* pw = getpwuid(getuid())) {
			home = pw->pw_dir;
		}
	}
	if (home && *home) {
		return fs::path(home) / "Library" / "Application Support" / "RigKit";
	}
#else
	const char* xdg = std::getenv("XDG_CONFIG_HOME");
	if (xdg && *xdg) {
		return fs::path(xdg) / "rigkit";
	}
	const char* home = std::getenv("HOME");
	if (!home || !*home) {
		if (const passwd* pw = getpwuid(getuid())) {
			home = pw->pw_dir;
		}
	}
	if (home && *home) {
		return fs::path(home) / ".config" / "rigkit";
	}
#endif
	return fs::path{};
}

std::filesystem::path sharedDataRoot() {
	namespace fs = std::filesystem;
#if defined(_WIN32)
	if (auto local = envPathWin(L"LOCALAPPDATA"); !local.empty()) {
		return local / "RigKit";
	}
	if (auto profile = envPathWin(L"USERPROFILE"); !profile.empty()) {
		return profile / "AppData" / "Local" / "RigKit";
	}
#elif defined(__ANDROID__)
	if (const fs::path internal = androidInternalRoot(); !internal.empty()) {
		return internal / "RigKit";
	}
#elif defined(__APPLE__) && defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
	if (const fs::path root = iosApplicationSupportRoot(); !root.empty()) {
		return root;
	}
#elif defined(__APPLE__)
	const char* home = std::getenv("HOME");
	if (!home || !*home) {
		if (const passwd* pw = getpwuid(getuid())) {
			home = pw->pw_dir;
		}
	}
	if (home && *home) {
		return fs::path(home) / "Library" / "Application Support" / "RigKit";
	}
#else
	const char* xdg = std::getenv("XDG_DATA_HOME");
	if (xdg && *xdg) {
		return fs::path(xdg) / "RigKit";
	}
	const char* home = std::getenv("HOME");
	if (!home || !*home) {
		if (const passwd* pw = getpwuid(getuid())) {
			home = pw->pw_dir;
		}
	}
	if (home && *home) {
		return fs::path(home) / ".local" / "share" / "RigKit";
	}
#endif
	return fs::path{};
}

std::filesystem::path datapathPointerFile() {
	const auto root = osConfigRoot();
	if (root.empty()) {
		return {};
	}
	return root / toPath(appId()) / "datapath";
}

std::filesystem::path resolveUserDataPath(const std::string& path) {
	namespace fs = std::filesystem;
	if (path.empty()) {
		return {};
	}
	fs::path p = toPath(stripExtendedPrefix(path));
	if (p.is_relative()) {
		p = g_exeDir / p;
	}
	return toPath(normalizeUtf8Path(fromPath(p)));
}

} // namespace

std::filesystem::path toPath(std::string_view utf8) {
	if (utf8.empty()) {
		return {};
	}
#if defined(_WIN32)
	if (utf8.size() > static_cast<size_t>(INT_MAX)) {
		return {};
	}
	const int len = static_cast<int>(utf8.size());
	const int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), len, nullptr, 0);
	if (needed <= 0) {
		return {};
	}
	std::wstring wide(static_cast<size_t>(needed), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, utf8.data(), len, wide.data(), needed);
	return std::filesystem::path(std::move(wide));
#else
	return std::filesystem::path(utf8);
#endif
}

std::string fromPath(const std::filesystem::path& p) {
#if defined(_WIN32)
	const std::wstring& wide = p.native();
	if (wide.empty() || wide.size() > static_cast<size_t>(INT_MAX)) {
		return {};
	}
	const int len = static_cast<int>(wide.size());
	const int needed =
		WideCharToMultiByte(CP_UTF8, 0, wide.data(), len, nullptr, 0, nullptr, nullptr);
	if (needed <= 0) {
		return {};
	}
	std::string utf8(static_cast<size_t>(needed), '\0');
	WideCharToMultiByte(CP_UTF8, 0, wide.data(), len, utf8.data(), needed, nullptr, nullptr);
	return utf8;
#elif defined(__APPLE__)
	return normalizeNfcApple(p.native());
#else
	return p.native();
#endif
}

std::string fromPathGeneric(const std::filesystem::path& p) {
	std::string s = fromPath(p);
#if defined(_WIN32)
	for (char& c : s) {
		if (c == '\\') {
			c = '/';
		}
	}
#endif
	return s;
}

std::string normalizePath(std::string_view utf8) {
	return normalizeUtf8Path(utf8);
}

#if defined(__ANDROID__)
void setAndroidInternalDataPath(const std::string& path) {
	if (path.empty()) {
		g_androidInternalRoot.clear();
		return;
	}
	g_androidInternalRoot = toPath(normalizePath(path));
}
#endif

void init(int argc, char* argv[]) {
#if defined(_WIN32)
	// spdlog writes UTF-8; the Windows console defaults to an OEM page (CP437),
	// which turns em dashes into mojibake. Safe to call more than once.
	SetConsoleOutputCP(CP_UTF8);
	SetConsoleCP(CP_UTF8);
#endif
	if (g_ready) {
		return;
	}
	const char* argv0 = (argc > 0 && argv && argv[0]) ? argv[0] : nullptr;
	g_exePath = resolveExePathPlatform(argv0);
	if (!g_exePath.empty()) {
		g_exeDir = g_exePath.parent_path();
	} else {
		g_exeDir = resolveExeDirFromArgv0(argv0);
	}
	resolveDerivedDirs();
	g_ready = true;
}

std::string getExecutableDir() {
	ensureInit();
	return pathStr(g_exeDir);
}

std::string joinPath(const std::string& base, const std::string& relative) {
	const std::string cleanBase = stripExtendedPrefix(base);
	if (cleanBase.empty()) {
		return normalizePath(relative);
	}
	return pathStr(join(toPath(cleanBase), relative));
}

std::string getDataDir() {
	ensureInit();
	return pathStr(g_dataDir);
}

std::string getUserDataDir() {
	ensureInit();
	if (!g_userDataOverride.empty()) {
		return pathStr(g_userDataOverride);
	}
	return getDataDir();
}

std::string getOsConfigDir() {
	ensureInit();
	const auto root = osConfigRoot();
	if (root.empty()) {
		return joinPath(getUserDataDir(), "user");
	}
	return pathStr(root / toPath(appId()));
}

std::string getSharedModelsDir(const std::string& lane) {
	namespace fs = std::filesystem;
	ensureInit();
	fs::path root;
#if defined(_WIN32)
	if (auto env = envPathWin(L"RIGKIT_MODELS_DIR"); !env.empty()) {
		root = std::move(env);
		if (root.is_relative()) {
			root = g_exeDir / root;
		}
	} else
#else
	if (const char* env = std::getenv("RIGKIT_MODELS_DIR"); env && *env) {
		root = toPath(env);
		if (root.is_relative()) {
			root = g_exeDir / root;
		}
	} else
#endif
		if (const auto shared = sharedDataRoot(); !shared.empty()) {
		root = shared / "models";
	} else {
		root = toPath(getUserDataDir()) / "models";
	}
	if (!lane.empty()) {
		root /= toPath(lane);
	}
	return pathStr(root);
}

void setUserDataDir(const std::string& path) {
	ensureInit();
	g_userDataOverride = resolveUserDataPath(path);
}

std::string getUserDataDirOverride() {
	if (g_userDataOverride.empty()) {
		return {};
	}
	return pathStr(g_userDataOverride);
}

void loadUserDataDirOverride() {
	ensureInit();
	const auto ptr = datapathPointerFile();
	if (ptr.empty()) {
		return;
	}
	std::ifstream in(ptr);
	if (!in.is_open()) {
		return;
	}
	std::string line;
	std::getline(in, line);
	// Trim trailing whitespace / CR.
	while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ' ||
							 line.back() == '\t')) {
		line.pop_back();
	}
	if (line.empty()) {
		g_userDataOverride.clear();
		return;
	}
	g_userDataOverride = resolveUserDataPath(line);
}

bool saveUserDataDirOverride() {
	ensureInit();
	const auto ptr = datapathPointerFile();
	if (ptr.empty()) {
		return false;
	}
	std::error_code ec;
	if (g_userDataOverride.empty()) {
		std::filesystem::remove(ptr, ec);
		return true;
	}
	std::filesystem::create_directories(ptr.parent_path(), ec);
	std::ofstream out(ptr);
	if (!out.is_open()) {
		return false;
	}
	out << pathStr(g_userDataOverride);
	return true;
}

std::string getFontsDir() {
	return joinPath(getDataDir(), "fonts");
}

std::string getWorkspacesDir() {
	return joinPath(getUserDataDir(), "user/workspaces");
}

std::string getThemesDir() {
	return joinPath(getUserDataDir(), "user/themes");
}

std::string getUserSettingsFile() {
	return joinPath(getUserDataDir(), "user/rigkit_settings.json");
}

std::string getUiIniPath() {
	return joinPath(getWorkspacesDir(), "imgui.ini");
}

std::string getManifestPath() {
	ensureInit();
	return pathStr(g_manifestPath);
}

} // namespace appPaths
} // namespace rigkit
