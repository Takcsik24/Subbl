#include "txt_export.h"

#include "bubble.h"

#include "ass_dialogue.h"
#include "ass_file.h"

#include <algorithm>
#include <vector>

namespace subbl {

namespace {
std::string FlattenBreaks(std::string text) {
	std::string out;
	out.reserve(text.size());
	for (size_t i = 0; i < text.size(); ++i) {
		if (text[i] == '\\' && i + 1 < text.size() && (text[i + 1] == 'N' || text[i + 1] == 'n')) {
			out += ' ';
			++i;
		}
		else
			out += text[i];
	}
	return out;
}
}

std::vector<std::string> ExportTextEntries(AssFile const& ass) {
	struct Entry { int number; std::string text; };
	std::vector<Entry> entries;

	for (auto const& line : ass.Events) {
		if (line.Comment || line.Layer != 1) continue;
		auto serial = ParseSerial(line.Effect.get());
		if (!serial || serial->kind != SerialKind::Text) continue;
		entries.push_back({serial->number, FlattenBreaks(line.GetStrippedText())});
	}

	std::stable_sort(entries.begin(), entries.end(), [](Entry const& a, Entry const& b) { return a.number < b.number; });

	std::vector<std::string> out;
	out.reserve(entries.size());
	for (auto& entry : entries) out.push_back(std::move(entry.text));
	return out;
}

std::string ExportText(AssFile const& ass) {
	std::string out;
	auto entries = ExportTextEntries(ass);
	for (size_t i = 0; i < entries.size(); ++i) {
		if (i) out += "\n\n";
		out += entries[i];
	}
	if (!entries.empty()) out += "\n";
	return out;
}

}
