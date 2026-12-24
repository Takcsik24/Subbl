#include "tag_scan.h"

#include <cctype>
#include <cstdlib>

namespace suble {

size_t TagEnd(std::string const& text, size_t at, size_t block_end) {
	size_t i = at;
	while (i < block_end && text[i] != '\\' && text[i] != '(') ++i;
	if (i < block_end && text[i] == '(') {
		int depth = 0;
		for (; i < block_end; ++i) {
			if (text[i] == '(') ++depth;
			else if (text[i] == ')') { if (--depth <= 0) { ++i; break; } }
		}
		// stray text may still follow the brackets before the next tag starts
		while (i < block_end && text[i] != '\\') ++i;
	}
	return i;
}

bool TagIs(std::string const& text, size_t at, std::string_view name) {
	if (text.size() < at + name.size()) return false;
	if (text.compare(at, name.size(), name) != 0) return false;
	const size_t after = at + name.size();
	return after >= text.size() || !std::isalpha((unsigned char)text[after]);
}

double TagNumber(std::string const& text, size_t at, size_t block_end, double fallback, size_t *after) {
	size_t i = at;
	while (i < block_end && std::isalpha((unsigned char)text[i])) ++i;   // skip the name
	const size_t start = i;
	if (i < block_end && (text[i] == '+' || text[i] == '-')) ++i;
	bool digits = false;
	while (i < block_end && (std::isdigit((unsigned char)text[i]) || text[i] == '.')) { digits = true; ++i; }
	if (after) *after = i;
	if (!digits) return fallback;
	return std::strtod(text.substr(start, i - start).c_str(), nullptr);
}

}
