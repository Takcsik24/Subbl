#include "page_renderer.h"

extern "C" {
#include <ass/ass.h>
}

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <map>

namespace subbl {

namespace {

bool iequals(std::string const& a, const char *b) {
	size_t n = std::strlen(b);
	if (a.size() != n) return false;
	for (size_t i = 0; i < n; ++i)
		if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i])) return false;
	return true;
}

bool KeyIs(std::string const& line, const char *key) {
	size_t n = std::strlen(key);
	return line.size() > n && line[n] == ':' && iequals(line.substr(0, n), key);
}

int ValueOf(std::string const& line) {
	size_t colon = line.find(':');
	size_t i = colon + 1;
	while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
	return std::atoi(line.c_str() + i);
}

}

std::string MakePageScript(std::string const& script, Page page) {
	const std::string nl = script.find("\r\n") != std::string::npos ? "\r\n" : "\n";

	std::vector<std::string> lines;
	size_t pos = script.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
	while (pos <= script.size()) {
		size_t end = script.find('\n', pos);
		bool last = end == std::string::npos;
		if (last) end = script.size();
		std::string line = script.substr(pos, end - pos);
		if (!line.empty() && line.back() == '\r') line.pop_back();
		if (!(last && line.empty())) lines.push_back(std::move(line));
		pos = end + 1;
	}

	// Find [Script Info] and read PlayResX
	int play_res_x = 0;
	size_t info_start = std::string::npos, info_end = lines.size();
	for (size_t i = 0; i < lines.size(); ++i) {
		if (iequals(lines[i], "[Script Info]")) { info_start = i; continue; }
		if (info_start != std::string::npos && i > info_start && !lines[i].empty() && lines[i][0] == '[') { info_end = i; break; }
		if (info_start != std::string::npos && KeyIs(lines[i], "PlayResX")) play_res_x = ValueOf(lines[i]);
	}
	if (play_res_x <= 0) play_res_x = 384;
	int play_res_y = page.width > 0 ? int(std::lround((double)play_res_x * page.height / page.width)) : 288;

	std::vector<std::string> out;
	bool wrote = false;
	auto write_res = [&] {
		out.push_back("PlayResX: " + std::to_string(play_res_x));
		out.push_back("PlayResY: " + std::to_string(play_res_y));
		wrote = true;
	};
	for (size_t i = 0; i < lines.size(); ++i) {
		const bool in_info = info_start != std::string::npos && i > info_start && i < info_end;
		if (in_info && (KeyIs(lines[i], "PlayResY") || KeyIs(lines[i], "LayoutResX") || KeyIs(lines[i], "LayoutResY"))) continue;
		if (in_info && KeyIs(lines[i], "PlayResX")) { write_res(); continue; }
		out.push_back(lines[i]);
	}
	if (!wrote) {
		// The script had no PlayResX: add both lines right after [Script Info], or a new section at the top
		std::vector<std::string> fixed;
		bool done = false;
		for (auto const& l : out) {
			fixed.push_back(l);
			if (!done && iequals(l, "[Script Info]")) {
				fixed.push_back("PlayResX: " + std::to_string(play_res_x));
				fixed.push_back("PlayResY: " + std::to_string(play_res_y));
				done = true;
			}
		}
		if (!done) {
			fixed.insert(fixed.begin(), {"[Script Info]", "PlayResX: " + std::to_string(play_res_x), "PlayResY: " + std::to_string(play_res_y), ""});
		}
		out = std::move(fixed);
	}

	std::string result;
	for (auto const& l : out) { result += l; result += nl; }
	return result;
}

struct PageRenderer::Impl {
	ASS_Library *library = nullptr;
	ASS_Renderer *renderer = nullptr;
	std::string script;
	std::map<std::pair<int, int>, ASS_Track *> tracks;   // per page size

	Impl() {
		library = ass_library_init();
		ass_set_message_cb(library, [](int, const char *, va_list, void *) { }, nullptr);
		renderer = ass_renderer_init(library);
		ass_set_fonts(renderer, nullptr, "Sans", 1, nullptr, 1);
	}
	~Impl() {
		ClearTracks();
		if (renderer) ass_renderer_done(renderer);
		if (library) ass_library_done(library);
	}
	void ClearTracks() {
		for (auto &entry : tracks) ass_free_track(entry.second);
		tracks.clear();
	}
	ASS_Track *TrackFor(Page page) {
		auto key = std::make_pair(page.width, page.height);
		auto it = tracks.find(key);
		if (it != tracks.end()) return it->second;
		std::string text = MakePageScript(script, page);
		ASS_Track *track = ass_read_memory(library, text.data(), text.size(), nullptr);
		tracks[key] = track;   // may be null on failure; remembered so it is not retried
		return track;
	}
};

PageRenderer::PageRenderer() : impl_(std::make_unique<Impl>()) { }
PageRenderer::~PageRenderer() = default;

void PageRenderer::SetScript(std::string script) {
	impl_->script = std::move(script);
	impl_->ClearTracks();
}

Overlay PageRenderer::Render(Page page, size_t page_index) {
	Overlay overlay;
	overlay.size = page;
	if (page.width <= 0 || page.height <= 0) return overlay;
	ASS_Track *track = impl_->TrackFor(page);
	if (!track) return overlay;

	ass_set_frame_size(impl_->renderer, page.width, page.height);
	ass_set_storage_size(impl_->renderer, page.width, page.height);
	Slot slot = PageLayout::SlotOf(page_index);
	long long now = (slot.start_ms + slot.end_ms) / 2;
	for (ASS_Image *img = ass_render_frame(impl_->renderer, track, now, nullptr); img; img = img->next) {
		MaskImage m;
		m.x = img->dst_x; m.y = img->dst_y; m.w = img->w; m.h = img->h;
		m.color = img->color;
		m.alpha.resize((size_t)img->w * img->h);
		for (int row = 0; row < img->h; ++row)
			std::copy_n(img->bitmap + (size_t)row * img->stride, img->w, m.alpha.begin() + (size_t)row * img->w);
		overlay.images.push_back(std::move(m));
	}
	return overlay;
}

std::vector<uint8_t> PageRenderer::Composite(Overlay const& overlay) {
	const int W = overlay.size.width, H = overlay.size.height;
	std::vector<uint8_t> out((size_t)std::max(0, W) * std::max(0, H) * 4, 0);
	for (auto const& img : overlay.images) {
		const unsigned opacity = 255 - (img.color & 0xFF);
		const unsigned r = (img.color >> 24) & 0xFF, g = (img.color >> 16) & 0xFF, b = (img.color >> 8) & 0xFF;
		for (int y = 0; y < img.h; ++y) {
			int py = img.y + y;
			if (py < 0 || py >= H) continue;
			for (int x = 0; x < img.w; ++x) {
				int px = img.x + x;
				if (px < 0 || px >= W) continue;
				unsigned a = img.alpha[(size_t)y * img.w + x] * opacity / 255;
				if (!a) continue;
				uint8_t *d = &out[((size_t)py * W + px) * 4];
				unsigned inv = 255 - a;
				d[0] = uint8_t(b * a / 255 + d[0] * inv / 255);
				d[1] = uint8_t(g * a / 255 + d[1] * inv / 255);
				d[2] = uint8_t(r * a / 255 + d[2] * inv / 255);
				d[3] = uint8_t(a + d[3] * inv / 255);
			}
		}
	}
	return out;
}

}
