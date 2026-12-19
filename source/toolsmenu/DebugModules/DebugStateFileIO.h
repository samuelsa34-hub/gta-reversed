#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace livingworld::debugstate {

// Single-writer debug-state storage. Writes to a sibling temporary file and
// replaces the destination only after the new bytes are fully written.
// If the destination exists, a byte-for-byte .bak snapshot is written first.
// The caller MUST validate the old JSON before calling this function.
[[nodiscard]] bool AtomicWriteWithBackup(const std::filesystem::path& filename,
                                         std::string_view contents,
                                         std::string& error);

} // namespace livingworld::debugstate
