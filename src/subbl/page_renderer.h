// Subbl core: render the subtitles of one page with libass (wx-free, no GUI toolkit)
//
// Rules from the render spike (docs/subbl/spike-render/RESULTS.md): each page is rendered from a copy of
// the script header with PlayResY set from the page's aspect ratio (PlayResX unchanged) and the page's
// real size as the frame size. Pages of different sizes are then not stretched.
#pragma once

#include "page_layout.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace subbl {

/// Copy of `script` for rendering one page: PlayResY = round(PlayResX * page.height / page.width),
/// LayoutResX/LayoutResY removed. PlayResX defaults to 384 when the script has none (libass default).
/// Line endings of the input are kept. Everything else is untouched.
std::string MakePageScript(std::string const& script, Page page);

/// One monochrome libass image: an 8-bit coverage mask drawn in one colour.
struct MaskImage {
	int x = 0, y = 0, w = 0, h = 0;
	uint32_t color = 0;             ///< libass colour 0xRRGGBBAA, where AA is transparency (0 = opaque)
	std::vector<uint8_t> alpha;     ///< w * h bytes, row after row
};

struct Overlay {
	Page size;
	std::vector<MaskImage> images;  ///< in drawing order, bottom to top
};

class PageRenderer {
public:
	PageRenderer();
	~PageRenderer();
	PageRenderer(PageRenderer const&) = delete;
	PageRenderer &operator=(PageRenderer const&) = delete;

	/// Set the script text to render (ASS text, for example Document::ScriptText()). Clears the caches.
	void SetScript(std::string script);

	/// Subtitles of page `page_index` drawn at the page's real size, at the middle of the page's hidden slot.
	/// Lines are shown on this page when their start and end cover that moment.
	Overlay Render(Page page, size_t page_index);

	/// The overlay as premultiplied BGRA, size.width * size.height * 4 bytes, for tests and thumbnails.
	static std::vector<uint8_t> Composite(Overlay const& overlay);

private:
	struct Impl;
	std::unique_ptr<Impl> impl_;
};

}
