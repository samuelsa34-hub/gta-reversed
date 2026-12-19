#include "DebugStateFileIO.h"

#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

namespace livingworld::debugstate {
namespace {

bool ReplaceAtomically(const std::filesystem::path& destination,
                       std::string_view bytes, std::string& error) {
    auto temporary = destination;
    temporary += L".tmp";
    {
        std::ofstream out{temporary, std::ios::binary | std::ios::trunc};
        if (!out) {
            error = "Unable to open temporary debug-state file";
            return false;
        }
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        out.flush();
        if (!out) {
            error = "Unable to flush temporary debug-state file";
        }
        out.close();
        if (!out) {
            error = "Unable to close temporary debug-state file";
        }
        if (!error.empty()) {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return false;
        }
    }

#ifdef _WIN32
    // Both names are in the same folder/volume. Do NOT remove the old file
    // first: MOVEFILE_REPLACE_EXISTING retains it if the rename fails.
    if (!MoveFileExW(temporary.c_str(), destination.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        error = "Windows atomic replace failed, code " + std::to_string(GetLastError());
    }
#else
    std::error_code ec;
    std::filesystem::rename(temporary, destination, ec);
    if (ec) {
        error = "Atomic rename failed: " + ec.message();
    }
#endif
    if (!error.empty()) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return false;
    }
    return true;
}

bool ReadOriginal(const std::filesystem::path& filename,
                  std::string& contents, std::string& error) {
    std::ifstream in{filename, std::ios::binary};
    if (!in) {
        error = "Unable to read existing debug-state file";
        return false;
    }
    // Avoid unbounded allocation if a corrupted file is extremely large.
    std::error_code ec;
    const auto length = std::filesystem::file_size(filename, ec);
    if (ec || length > 16u * 1024u * 1024u) {
        error = "Debug-state file is unreadable or larger than 16 MiB";
        return false;
    }
    contents.assign(std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{});
    if (in.bad() || contents.size() != length) {
        error = "Error reading existing debug-state file";
        return false;
    }
    return true;
}

} // namespace

bool AtomicWriteWithBackup(const std::filesystem::path& filename,
                           std::string_view contents, std::string& error) {
    error.clear();
    std::error_code ec;
    const bool exists = std::filesystem::exists(filename, ec);
    if (ec) {
        error = "Unable to inspect debug-state file: " + ec.message();
        return false;
    }
    if (exists) {
        std::string previous;
        if (!ReadOriginal(filename, previous, error)) {
            return false;
        }
        auto backup = filename;
        backup += L".bak";
        // If a backup cannot be safely written, refuse to change the source.
        if (!ReplaceAtomically(backup, previous, error)) {
            return false;
        }
    }
    return ReplaceAtomically(filename, contents, error);
}

} // namespace livingworld::debugstate
