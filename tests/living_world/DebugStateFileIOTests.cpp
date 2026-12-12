#include "../../source/toolsmenu/DebugModules/DebugStateFileIO.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

std::string ReadFile(const std::filesystem::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

int main() {
    namespace fs = std::filesystem;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto base = fs::temp_directory_path() / ("living_world_io_test_" + std::to_string(stamp));
    CHECK(fs::create_directories(base));
    const auto file = base / "DebugModules.json";
    const auto backup = base / "DebugModules.json.bak";
    std::string error;
    CHECK(livingworld::debugstate::AtomicWriteWithBackup(file, R"({"version":1})", error));
    CHECK(!fs::exists(backup));
    CHECK(ReadFile(file) == R"({"version":1})");
    CHECK(livingworld::debugstate::AtomicWriteWithBackup(file, R"({"version":2})", error));
    CHECK(ReadFile(file) == R"({"version":2})");
    CHECK(ReadFile(backup) == R"({"version":1})");
    CHECK(livingworld::debugstate::AtomicWriteWithBackup(file, R"({"version":3})", error));
    CHECK(ReadFile(file) == R"({"version":3})");
    CHECK(ReadFile(backup) == R"({"version":2})");
    const auto missingFolder = base / "not-created" / "file.json";
    CHECK(!livingworld::debugstate::AtomicWriteWithBackup(missingFolder, "test", error));
    CHECK(!error.empty());
    CHECK(ReadFile(file) == R"({"version":3})");
    fs::remove_all(base);
    return 0;
}
