#include "text_measure.h"

#include "tag_scan.h"

extern "C" {
#include <ass/ass.h>
}

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>

namespace subbl {

namespace {

// The canvas the measuring is done on. Its own resolution replaces the script's, so a measurement is
// in script units whatever the page is: libass scales a script unit to kScale pixels in both
// directions, and the canvas is wide enough that no sensible line reaches its edge.
const int kCanvasX = 4096;
const int kCanvasY = 2048;
const int kScale = 4;
const double kOrigin = 100;   // where the line is put, in script units, clear of the left edge

/// The tags Measure() cannot leave in: they would move the line out of the canvas, cut it off or
/// make it invisible. Longest name first, so "\alpha" is not read as "\a".
const char *const kDropped[] = {
	"fade", "fad", "iclip", "clip", "alpha", "move", "org", "pos", "an", "1a", "2a", "3a", "4a", "a", "q",
};

bool IsDropped(std::string const& text, size_t at) {
	for (const char *name : kDropped)
		if (TagIs(text, at, name)) return true;
	return false;
}

}

std::string StripPositionTags(std::string const& text) {
	std::string out;
	out.reserve(text.size());
	size_t i = 0;
	while (i < text.size()) {
		if (text[i] != '{') { out += text[i++]; continue; }
		const size_t close = text.find('}', i);
		if (close == std::string::npos) { out.append(text, i, std::string::npos); break; }

		std::string block;
		size_t j = i + 1;
		while (j < close) {
			if (text[j] != '\\') { block += text[j++]; continue; }
			const size_t end = TagEnd(text, j + 1, close);
			if (!IsDropped(text, j + 1)) block.append(text, j, end - j);
			j = end;
		}
		if (!block.empty()) { out += '{'; out += block; out += '}'; }
		i = close + 1;
	}
	return out;
}

struct TextMeasure::Impl {
	ASS_Library *library = nullptr;
	ASS_Renderer *renderer = nullptr;
	ASS_Track *track = nullptr;
	double pad_x = 0, pad_y = 0;   ///< what libass's rasterizer adds around the ink, in script units

	Impl() {
		library = ass_library_init();
		ass_set_message_cb(library, [](int, const char *, va_list, void *) { }, nullptr);
		renderer = ass_renderer_init(library);
		ass_set_fonts(renderer, nullptr, "Sans", 1, nullptr, 1);
		ass_set_frame_size(renderer, kCanvasX * kScale, kCanvasY * kScale);
		ass_set_storage_size(renderer, kCanvasX * kScale, kCanvasY * kScale);
	}
	~Impl() {
		if (track) ass_free_track(track);
		if (renderer) ass_renderer_done(renderer);
		if (library) ass_library_done(library);
	}

	/// The ink of one measuring event, in canvas pixels. Empty when nothing was drawn.
	TextExtent Raw(int style_index, std::string const& text) {
		TextExtent extent;
		const int eid = ass_alloc_event(track);
		ASS_Event &event = track->events[eid];
		event.Start = 0;
		event.Duration = 10000;
		event.Style = style_index;
		// libass frees the text itself, so it has to come from malloc
		event.Text = (char *)std::malloc(text.size() + 1);
		if (!event.Text) { ass_free_event(track, eid); --track->n_events; return extent; }
		std::memcpy(event.Text, text.c_str(), text.size() + 1);

		int x0 = INT32_MAX, y0 = INT32_MAX, x1 = INT32_MIN, y1 = INT32_MIN;
		for (ASS_Image *img = ass_render_frame(renderer, track, 5000, nullptr); img; img = img->next) {
			if (img->w <= 0 || img->h <= 0) continue;
			x0 = std::min(x0, img->dst_x);
			y0 = std::min(y0, img->dst_y);
			x1 = std::max(x1, img->dst_x + img->w);
			y1 = std::max(y1, img->dst_y + img->h);
		}
		ass_free_event(track, eid);
		--track->n_events;

		if (x1 <= x0 || y1 <= y0) return extent;
		extent.ok = true;
		extent.width = double(x1 - x0) / kScale;
		extent.height = double(y1 - y0) / kScale;
		extent.clipped = x1 >= kCanvasX * kScale - 1 || y1 >= kCanvasY * kScale - 1;
		return extent;
	}

	/// libass's rasterizer leaves a few pixels of room around every outline it draws, the same number
	/// whatever is drawn, so a rectangle of a known size says how much to take back off.
	void Calibrate() {
		const double side = 1000;
		const auto box = Raw(track->default_style,
			"{\\an7\\q2\\pos(100,100)\\bord0\\shad0\\blur0\\be0\\fscx100\\fscy100\\frz0\\p1}"
			"m 0 0 l 1000 0 1000 1000 0 1000");
		if (!box.ok || box.clipped) return;
		pad_x = std::max(0.0, box.width - side);
		pad_y = std::max(0.0, box.height - side);
	}

	/// libass puts a style of its own at the front and keeps the last match, so the search runs
	/// backwards just as its own lookup_style() does.
	int StyleIndex(std::string const& name) const {
		if (!track) return 0;
		for (int i = track->n_styles - 1; i >= 0; --i)
			if (track->styles[i].Name && name == track->styles[i].Name) return i;
		return track->default_style;
	}
};

/// The script without its events: the measured line is to be the only one on the canvas.
static std::string HeaderOf(std::string const& script) {
	std::string out;
	out.reserve(script.size());
	size_t pos = 0;
	while (pos < script.size()) {
		size_t end = script.find('\n', pos);
		if (end == std::string::npos) end = script.size();
		std::string_view line(script.data() + pos, end - pos);
		const bool event = line.compare(0, 9, "Dialogue:") == 0 || line.compare(0, 8, "Comment:") == 0;
		if (!event) { out.append(line); out += '\n'; }
		pos = end + 1;
	}
	return out;
}

TextMeasure::TextMeasure(std::string const& script) : impl_(std::make_unique<Impl>()) {
	std::string header = HeaderOf(script);
	impl_->track = ass_read_memory(impl_->library, header.data(), header.size(), nullptr);
	if (impl_->track) {
		// the canvas resolution, so that one script unit is kScale pixels across and down alike
		impl_->track->PlayResX = kCanvasX;
		impl_->track->PlayResY = kCanvasY;
		impl_->Calibrate();
	}
}

TextMeasure::~TextMeasure() = default;

double TextMeasure::FontSize(std::string const& style) const {
	ASS_Track *track = impl_->track;
	if (!track) return 0;
	for (int i = track->n_styles - 1; i >= 0; --i)
		if (track->styles[i].Name && style == track->styles[i].Name) return track->styles[i].FontSize;
	return 0;
}

TextExtent TextMeasure::Measure(std::string const& style, std::string const& text) const {
	TextExtent extent;
	ASS_Track *track = impl_->track;
	if (!track) return extent;

	const std::string full = "{\\an7\\q2\\pos(" + std::to_string((int)kOrigin) + "," +
	                         std::to_string((int)kOrigin) + ")}" + StripPositionTags(text);
	extent = impl_->Raw(impl_->StyleIndex(style), full);
	if (!extent.ok) return extent;
	extent.width = std::max(0.0, extent.width - impl_->pad_x);
	extent.height = std::max(0.0, extent.height - impl_->pad_y);
	return extent;
}

}
