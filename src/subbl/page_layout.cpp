#include "page_layout.h"

#include <algorithm>

namespace subbl {

std::optional<size_t> PageLayout::PageAtTime(int ms) const {
	if (ms < 0) return std::nullopt;
	size_t index = size_t(ms / kSlotMs);
	if (index >= pages.size()) return std::nullopt;
	return index;
}

std::vector<long long> PageLayout::StackOffsets() const {
	std::vector<long long> offsets;
	offsets.reserve(pages.size());
	long long y = 0;
	for (auto const& page : pages) {
		offsets.push_back(y);
		y += page.height;
	}
	return offsets;
}

long long PageLayout::TotalHeight() const {
	long long total = 0;
	for (auto const& page : pages) total += page.height;
	return total;
}

std::optional<PageLayout::Hit> PageLayout::PageAtStackY(long long y) const {
	if (y < 0) return std::nullopt;
	long long top = 0;
	for (size_t i = 0; i < pages.size(); ++i) {
		if (y < top + pages[i].height) return Hit{i, y - top};
		top += pages[i].height;
	}
	return std::nullopt;
}

bool PageLayout::SharedWidth() const {
	return std::all_of(pages.begin(), pages.end(), [&](Page const& p) { return p.width == pages.front().width; });
}

}
