// Subbl core: Export Subtitles (wx-free). Mirrors Aegisub's export dialog: filters, text encoding, output file.
#pragma once

#include <string>
#include <vector>

namespace subbl {

class Document;

enum class ExportFormat { Ass = 0, Txt = 1 };

struct ExportFilterInfo {
	std::string name;
	std::string description;
	int priority;       ///< Aegisub's order: higher runs first (the list is sorted by it)
	bool available;     ///< false when the filter needs something this build does not have yet
};

/// The export filters in Aegisub's default order. "Clean Tags" needs the Lua automation host and is
/// listed as unavailable until the Qt application has one.
std::vector<ExportFilterInfo> ExportFilters();

/// Text encodings Aegisub offers (pretty names, for example "Unicode (UTF-8)").
std::vector<std::string> ExportEncodings();

constexpr const char *kDefaultExportEncoding = "Unicode (UTF-8)";

/// The bytes of an export. ASS: copy of the script, selected filters (names, in the given order)
/// applied, written as ASS. TXT: the bubble text; filters are skipped. Newlines are the platform's
/// (TextFileWriter), the text is converted to `encoding`, and a BOM is written unless the encoding
/// cannot hold one. Returns false and sets `error` if the encoding is unknown.
/// Note: like Aegisub's AssExporter the script is copied first, and AssFile's copy constructor does not
/// carry ProjectProperties, so an exported script has no [Aegisub Project Garbage] section.
bool ExportBytes(Document const& doc, ExportFormat format, std::vector<std::string> const& filters,
                 std::string const& encoding, std::string &out, std::string &error);

}
