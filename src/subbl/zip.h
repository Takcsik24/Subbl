// Subbl core: minimal ZIP container reader/writer on zlib (wx-free)
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace subbl {

struct ZipEntry {
	std::string name;   ///< UTF-8, forward slashes
	std::string data;
};

/// Build a ZIP archive in memory. Entries are deflated (stored when that does not help),
/// with a fixed timestamp so equal input gives equal output. Names must be unique and non-empty.
/// Returns nullopt and sets `error` on bad input.
std::optional<std::string> WriteZip(std::vector<ZipEntry> const& entries, std::string &error);

/// Read a ZIP archive from memory (stored and deflate entries, no ZIP64, no encryption).
/// Verifies sizes and CRC-32. Rejects names with ".." or absolute paths.
std::optional<std::vector<ZipEntry>> ReadZip(std::string const& bytes, std::string &error);

}
