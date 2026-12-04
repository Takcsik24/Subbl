// Subbl core: pages, hidden time slots and strip stacking (wx-free, no ASS dependency)
#pragma once

#include <optional>
#include <vector>

namespace subbl {

struct Page {
	int width = 0;   ///< real pixel size of the image
	int height = 0;
};

/// Length of the hidden time slot of one page, in milliseconds. Times are never shown in the UI.
constexpr int kSlotMs = 1000;

struct Slot {
	int start_ms;
	int end_ms;   ///< exclusive; lines on a page share [start, end)
};

class PageLayout {
	std::vector<Page> pages;

public:
	explicit PageLayout(std::vector<Page> pages = {}) : pages(std::move(pages)) { }

	size_t Size() const { return pages.size(); }
	Page const& At(size_t index) const { return pages.at(index); }
	void Add(Page page) { pages.push_back(page); }

	/// Hidden time slot of page `index` (0-based): page N covers [N s, N+1 s).
	static Slot SlotOf(size_t index) { return {int(index) * kSlotMs, (int(index) + 1) * kSlotMs}; }

	/// The page whose slot contains `ms`, if any.
	std::optional<size_t> PageAtTime(int ms) const;

	/// Y offset of the top of each page when all pages are stacked with no gaps (webtoon scrolling).
	std::vector<long long> StackOffsets() const;
	long long TotalHeight() const;

	/// Which page contains the stacked y coordinate, and the y inside that page.
	struct Hit { size_t page; long long y; };
	std::optional<Hit> PageAtStackY(long long y) const;

	/// True if every page has the same width (then one shared PlayResX works for all pages).
	bool SharedWidth() const;
};

}
