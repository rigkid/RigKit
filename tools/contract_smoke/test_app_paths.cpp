#include <doctest.h>

#include "core/util/AppPaths.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

TEST_CASE("appPaths toPath and fromPath round-trip UTF-8") {
	// Hex escapes avoid MSVC source-codepage dependence without /utf-8.
	// "Jérôme/Études/日本語/data"
	const std::string utf8 =
		"J\xC3\xA9r\xC3\xB4me/\xC3\x89tudes/\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E/data";
	const std::filesystem::path p = rigkit::appPaths::toPath(utf8);
	REQUIRE(!p.empty());
	CHECK(rigkit::appPaths::fromPath(p) == utf8);
	CHECK(rigkit::appPaths::fromPathGeneric(p) == utf8);
	CHECK(rigkit::appPaths::fromPathGeneric(rigkit::appPaths::toPath("covers") /
											rigkit::appPaths::toPath("\xC3\xA9t\xC3\xA9.jpg")) ==
		  "covers/\xC3\xA9t\xC3\xA9.jpg");
	CHECK(rigkit::appPaths::toPath("").empty());
	CHECK(rigkit::appPaths::fromPath({}).empty());
}

#if defined(__APPLE__)
TEST_CASE("appPaths fromPath normalizes macOS NFD to NFC") {
	// NFD "Cafe\u0301" (e + combining acute accent) -> NFC "Caf\xC3\xA9"
	const std::string nfd = "/tmp/Cafe\xCC\x81/file.rig";
	const std::string nfc = "/tmp/Caf\xC3\xA9/file.rig";
	CHECK(rigkit::appPaths::fromPath(std::filesystem::path(nfd)) == nfc);
}
#endif

TEST_CASE("appPaths normalizePath strips short Windows extended prefixes") {
	const std::string unc =
		rigkit::appPaths::normalizePath("\\\\?\\UNC\\192.168.1.10\\Documents\\App\\bin\\");
	CHECK(unc.rfind("\\\\?\\", 0) == std::string::npos);
	CHECK(unc.find("192.168.1.10") != std::string::npos);
	CHECK(unc.find("192.168.1.10\\Documents\\192.168.1.10") == std::string::npos);
	CHECK(!unc.empty());
	CHECK(unc.back() != '\\');
	CHECK(unc.back() != '/');

#if defined(_WIN32)
	CHECK(unc == "\\\\192.168.1.10\\Documents\\App\\bin");
	CHECK(rigkit::appPaths::normalizePath("\\\\?\\C:\\Users\\Rig\\App\\") == "C:\\Users\\Rig\\App");
	CHECK(rigkit::appPaths::normalizePath("C:\\") == "C:\\");
#else
	CHECK(rigkit::appPaths::normalizePath("/") == "/");
	CHECK(rigkit::appPaths::normalizePath("/mnt/nas/App/bin/") == "/mnt/nas/App/bin");
#endif
}

#if defined(_WIN32)
TEST_CASE("appPaths joinPath preserves Windows UNC roots without doubling") {
	const std::string base = "\\\\192.168.1.10\\Documents\\fontShapesExample\\bin";
	CHECK(rigkit::appPaths::joinPath(base, "data") ==
		  "\\\\192.168.1.10\\Documents\\fontShapesExample\\bin\\data");
	CHECK(rigkit::appPaths::joinPath(base + "\\", "data/") ==
		  "\\\\192.168.1.10\\Documents\\fontShapesExample\\bin\\data");
	CHECK(rigkit::appPaths::joinPath(base, "../data") ==
		  "\\\\192.168.1.10\\Documents\\fontShapesExample\\data");
	CHECK(rigkit::appPaths::joinPath(base, "../../../../data") ==
		  "\\\\192.168.1.10\\Documents\\data");
	CHECK(rigkit::appPaths::joinPath(base, "") == base);

	// Long extended-length prefixes (>= MAX_PATH) keep `\\?\` intact instead of collapsing `\\`.
	std::string longExt = "\\\\?\\UNC\\192.168.1.10\\Documents";
	for (int i = 0; i < 16; ++i) {
		longExt += "\\segment_0123456789abcdef";
	}
	const std::string normLong = rigkit::appPaths::normalizePath(longExt + "\\");
	CHECK(normLong.rfind("\\\\?\\UNC\\192.168.1.10\\Documents\\", 0) == 0);
	CHECK(normLong.back() != '\\');
}
#else
TEST_CASE("appPaths joinPath normalizes POSIX network mount paths") {
	const std::string base = "/mnt/nas/Documents/fontShapesExample/bin";
	CHECK(rigkit::appPaths::joinPath(base, "data") ==
		  "/mnt/nas/Documents/fontShapesExample/bin/data");
	CHECK(rigkit::appPaths::joinPath(base + "/", "data/") ==
		  "/mnt/nas/Documents/fontShapesExample/bin/data");
	CHECK(rigkit::appPaths::joinPath(base, "../data") ==
		  "/mnt/nas/Documents/fontShapesExample/data");
	CHECK(rigkit::appPaths::joinPath(base, "") == base);
}
#endif

TEST_CASE("appPaths handles deep paths longer than MAX_PATH") {
	std::string deep =
#if defined(_WIN32)
		"\\\\192.168.1.10\\Documents";
#else
		"/mnt/nas/Documents";
#endif
	for (int i = 0; i < 16; ++i) {
		deep = rigkit::appPaths::joinPath(deep, "segment_0123456789abcdef");
	}
	CHECK(deep.size() > 300);
	const std::filesystem::path p = rigkit::appPaths::toPath(deep);
	CHECK(rigkit::appPaths::fromPath(p) == deep);
}

TEST_CASE("appPaths toPath streams read and write under non-ASCII UTF-8 directory") {
	namespace fs = std::filesystem;
	std::error_code ec;
	const fs::path tmpRoot = fs::temp_directory_path(ec);
	REQUIRE(!ec);
	REQUIRE(!tmpRoot.empty());

	const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
	// "rigkit_utf8_Jérôme_日本語_<stamp>"
	const std::string folderName =
		"rigkit_utf8_J\xC3\xA9r\xC3\xB4me_\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E_" +
		std::to_string(stamp);
	const std::string dirStr =
		rigkit::appPaths::joinPath(rigkit::appPaths::fromPath(tmpRoot), folderName);
	const std::string fileStr = rigkit::appPaths::joinPath(dirStr, "\xC3\x89tude.txt");

	const fs::path dirPath = rigkit::appPaths::toPath(dirStr);
	const fs::path filePath = rigkit::appPaths::toPath(fileStr);

	REQUIRE(fs::create_directories(dirPath, ec));
	REQUIRE(!ec);
	{
		std::ofstream out(filePath, std::ios::binary);
		REQUIRE(out.is_open());
		out << "rigkit-ok";
	}
	{
		std::ifstream in(filePath, std::ios::binary);
		REQUIRE(in.is_open());
		std::string got;
		in >> got;
		CHECK(got == "rigkit-ok");
	}
	fs::remove_all(dirPath, ec);
}

TEST_CASE("appPaths executable and data dirs do not mutate cwd") {
	namespace fs = std::filesystem;
	std::error_code ec;
	const fs::path cwdBefore = fs::current_path(ec);
	REQUIRE(!ec);

	const std::string exeDir = rigkit::appPaths::getExecutableDir();
	const std::string dataDir = rigkit::appPaths::getDataDir();
	CHECK(!exeDir.empty());
	CHECK(!dataDir.empty());
	CHECK(rigkit::appPaths::toPath(dataDir).filename() == "data");

	const fs::path cwdAfter = fs::current_path(ec);
	REQUIRE(!ec);
	CHECK(cwdAfter == cwdBefore);
}
