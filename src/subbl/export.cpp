#include "export.h"

#include "ass_io.h"
#include "document.h"
#include "txt_export.h"

#include "../ass_dialogue.h"
#include "../ass_file.h"

#include <libaegisub/charset_conv.h>

#include <algorithm>
#include <boost/algorithm/string/case_conv.hpp>

namespace subbl {

std::vector<ExportFilterInfo> ExportFilters() {
	// Same names, descriptions and priorities as Aegisub (export_fixstyle.cpp, cleantags-autoload.lua).
	return {
		{"Clean Tags", "Cleans subtitle lines by merging duplicate tags and removing unnecessary ones.", 0, false},
		{"Fix Styles", "Fixes styles by replacing any style that isn't available on file with Default.", -5000, true},
	};
}

std::vector<std::string> ExportEncodings() {
	return agi::charset::GetEncodingsList<std::vector<std::string>>();
}

namespace {
void FixStyles(AssFile &ass) {
	auto styles = ass.GetStyles();
	for (auto &s : styles) boost::to_lower(s);
	std::sort(styles.begin(), styles.end());
	for (auto &line : ass.Events) {
		if (!std::binary_search(styles.begin(), styles.end(), boost::to_lower_copy(line.Style.get())))
			line.Style = "Default";
	}
}

std::string Normalise(std::string const& text, std::string const& newline) {
	std::string out;
	out.reserve(text.size() + text.size() / 16);
	for (size_t i = 0; i < text.size(); ++i) {
		if (text[i] == '\r') {
			if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
			out += newline;
		}
		else if (text[i] == '\n') out += newline;
		else out += text[i];
	}
	return out;
}
}

bool ExportBytes(Document const& doc, ExportFormat format, std::vector<std::string> const& filters,
                 std::string const& encoding, std::string &out, std::string &error, bool ui_state) {
	std::string text;
	if (format == ExportFormat::Txt) {
		text = ExportText(doc.Ass());
	}
	else {
		AssFile copy(doc.Ass());
		for (auto const& name : filters) {
			if (name == "Fix Styles") FixStyles(copy);
			// "Clean Tags" is not available without the Lua host; it is skipped.
		}
		text = WriteScript(copy, doc.Keep(), ui_state);
	}

#ifdef _WIN32
	std::string newline = "\r\n";
#else
	std::string newline = "\n";
#endif
	const bool utf8 = encoding.empty() || encoding == "utf-8" || encoding == "UTF-8" || encoding == kDefaultExportEncoding;
	try {
		std::string bom = "\xEF\xBB\xBF";
		if (utf8) {
			text = Normalise(text, newline);
		}
		else {
			// Like TextFileWriter: every line and the line break are converted separately.
			agi::charset::IconvWrapper conv("utf-8", encoding.c_str(), true);
			const std::string nl = conv.Convert(newline);
			std::string plain = Normalise(text, "\n");
			std::string converted;
			size_t start = 0;
			while (start < plain.size()) {
				size_t end = plain.find('\n', start);
				if (end == std::string::npos) end = plain.size();
				converted += conv.Convert(std::string_view(plain).substr(start, end - start));
				if (end < plain.size()) converted += nl;
				start = end + 1;
			}
			text = std::move(converted);
			try { bom = conv.Convert(bom); }
			catch (agi::charset::ConversionFailure &) { bom.clear(); }
		}
		out = bom + text;
		return true;
	}
	catch (agi::Exception &e) {
		error = e.GetMessage();
		return false;
	}
}

}
