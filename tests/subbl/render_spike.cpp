// Subbl phase 3.0: libass rendering spike. Standalone, no wx, no Aegisub code.
// Measures how libass places drawings and text for page-sized frames, so the Qt screen can be designed
// on facts. Prints "RESULT" lines; exits non-zero only when a hard expectation fails.
#include <ass/ass.h>

#include <algorithm>
#include <cstdarg>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

int hard_failures = 0;
void Check(bool ok, std::string const& what) {
	if (!ok) { std::printf("HARD FAIL: %s\n", what.c_str()); ++hard_failures; }
}

struct Box {
	int x0 = 0, y0 = 0, x1 = -1, y1 = -1;   // inclusive-exclusive pixel box, empty when x1 < x0
	bool empty() const { return x1 <= x0 || y1 <= y0; }
	int w() const { return empty() ? 0 : x1 - x0; }
	int h() const { return empty() ? 0 : y1 - y0; }
};

struct Result {
	Box box;
	int images = 0;
	long long area = 0;    // sum of image rectangle areas (memory cost proxy)
	double ms = 0;
};

std::string Describe(Box const& b) {
	if (b.empty()) return "empty";
	char buf[96];
	std::snprintf(buf, sizeof buf, "x=%d y=%d w=%d h=%d", b.x0, b.y0, b.w(), b.h());
	return buf;
}

class Renderer {
	ASS_Library *lib = nullptr;
	ASS_Renderer *ren = nullptr;
public:
	Renderer() {
		lib = ass_library_init();
		ass_set_message_cb(lib, [](int, const char *, va_list, void *) { }, nullptr);
		ren = ass_renderer_init(lib);
		ass_set_fonts(ren, nullptr, "Sans", 1, nullptr, 1);
	}
	~Renderer() { ass_renderer_done(ren); ass_library_done(lib); }

	Result Render(std::string script, int fw, int fh, int storage_w = 0, int storage_h = 0) {
		Result r;
		ASS_Track *track = ass_read_memory(lib, script.data(), script.size(), nullptr);
		if (!track) { std::printf("HARD FAIL: libass could not read the script\n"); ++hard_failures; return r; }
		ass_set_frame_size(ren, fw, fh);
		ass_set_storage_size(ren, storage_w ? storage_w : fw, storage_h ? storage_h : fh);

		auto t0 = std::chrono::steady_clock::now();
		ASS_Image *img = ass_render_frame(ren, track, 1000, nullptr);
		auto t1 = std::chrono::steady_clock::now();
		r.ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

		bool first = true;
		for (; img; img = img->next) {
			++r.images;
			r.area += (long long)img->w * img->h;
			for (int y = 0; y < img->h; ++y) {
				const unsigned char *row = img->bitmap + (size_t)y * img->stride;
				for (int x = 0; x < img->w; ++x) {
					if (!row[x]) continue;
					int px = img->dst_x + x, py = img->dst_y + y;
					if (first) { r.box = {px, py, px + 1, py + 1}; first = false; }
					else {
						r.box.x0 = std::min(r.box.x0, px); r.box.y0 = std::min(r.box.y0, py);
						r.box.x1 = std::max(r.box.x1, px + 1); r.box.y1 = std::max(r.box.y1, py + 1);
					}
				}
			}
		}
		ass_free_track(track);
		return r;
	}
};

std::string Script(int rx, int ry, std::string const& extra_header, std::string const& events, bool scaled = true) {
	return "[Script Info]\nScriptType: v4.00+\nPlayResX: " + std::to_string(rx) + "\nPlayResY: " + std::to_string(ry) +
		"\nWrapStyle: 0\nScaledBorderAndShadow: " + std::string(scaled ? "yes" : "no") + "\n" + extra_header +
		"\n[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
		"Style: Default,Sans,40,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,0,0,5,0,0,0,1\n"
		"\n[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n" + events;
}

std::string Line(std::string const& text) { return "Dialogue: 0,0:00:00.00,0:00:10.00,Default,,0,0,0,," + text + "\n"; }
std::string LineM(std::string const& text, int l, int r) { return "Dialogue: 0,0:00:00.00,0:00:10.00,Default,," + std::to_string(l) + "," + std::to_string(r) + ",0,," + text + "\n"; }
std::string Rect(int w, int h) { return "m 0 0 l " + std::to_string(w) + " 0 " + std::to_string(w) + " " + std::to_string(h) + " 0 " + std::to_string(h); }

bool Near(int a, int b, int tol) { return std::abs(a - b) <= tol; }
bool BoxIs(Box const& b, int x, int y, int w, int h, int tol) {
	return !b.empty() && Near(b.x0, x, tol) && Near(b.y0, y, tol) && Near(b.w(), w, tol) && Near(b.h(), h, tol);
}

}

int main() {
	std::printf("libass version: 0x%x\n", ass_library_version());
	Renderer r;

	// ---- A. Page size versus script resolution ------------------------------------------------
	// Rectangle 200x100 at \pos(100,100), \an7. Script PlayRes 800x1200.
	const std::string rect = Line("{\\an7\\pos(100,100)\\bord0\\shad0\\p1}" + Rect(200, 100));
	{
		auto a1 = r.Render(Script(800, 1200, "", rect), 800, 1200);
		std::printf("RESULT A1  frame=800x1200  playres=800x1200  -> %s\n", Describe(a1.box).c_str());
		Check(BoxIs(a1.box, 100, 100, 200, 100, 2), "A1 same size: expected x=100 y=100 200x100");

		auto a1b = r.Render(Script(800, 1200, "", rect), 1600, 2400);
		std::printf("RESULT A1b frame=1600x2400 playres=800x1200  -> %s\n", Describe(a1b.box).c_str());
		Check(BoxIs(a1b.box, 200, 200, 400, 200, 2), "A1b uniform 2x: expected x=200 y=200 400x200");

		// Naive: a page taller than PlayResY, script untouched.
		auto a2 = r.Render(Script(800, 1200, "", rect), 800, 3000);
		std::printf("RESULT A2  frame=800x3000  playres=800x1200  -> %s   (naive, script unchanged)\n", Describe(a2.box).c_str());
		std::printf("RESULT A2  verdict: %s\n", a2.box.h() > 150 ? "STRETCHED vertically (non-uniform scale)" : "not stretched");

		// Per-render copy of the script with PlayResY changed to match the page aspect (PlayResX kept).
		// Script x units stay; y range is extended to the page height in those units.
		auto a3 = r.Render(Script(800, 3000, "", rect), 800, 3000);
		std::printf("RESULT A3  frame=800x3000  playres=800x3000  -> %s   (PlayResY rewritten per page)\n", Describe(a3.box).c_str());
		Check(BoxIs(a3.box, 100, 100, 200, 100, 2), "A3 rewritten PlayResY: expected x=100 y=100 200x100");

		// Same idea at a different page width: PlayResX stays 800, page 1200 wide, 2000 tall -> PlayResY = 2000*800/1200
		auto a4 = r.Render(Script(800, 1333, "", rect), 1200, 2000);
		std::printf("RESULT A4  frame=1200x2000 playres=800x1333  -> %s   (page wider than PlayResX, PlayResY by aspect)\n", Describe(a4.box).c_str());
		Check(BoxIs(a4.box, 150, 150, 300, 150, 3), "A4 aspect-matched PlayRes: expected x=150 y=150 300x150");
	}

	// ---- B. \an7 drawings that do not start at the origin ---------------------------------------
	{
		std::string off = Line("{\\an7\\pos(50,50)\\bord0\\shad0\\p1}m 100 100 l 300 100 300 200 100 200");
		auto b1 = r.Render(Script(800, 1200, "", off), 800, 1200);
		std::printf("RESULT B1  drawing at 100..300 x 100..200, \\an7\\pos(50,50) -> %s\n", Describe(b1.box).c_str());
		if (b1.box.empty()) std::printf("RESULT B1  verdict: nothing rendered\n");
		else if (Near(b1.box.x0, 150, 1) && Near(b1.box.y0, 150, 1)) std::printf("RESULT B1  verdict: drawing coordinates are offset from \\pos (box at pos + min)\n");
		else if (Near(b1.box.x0, 50, 1) && Near(b1.box.y0, 50, 1)) std::printf("RESULT B1  verdict: drawing box is anchored AT \\pos (min coordinates trimmed)\n");
		else std::printf("RESULT B1  verdict: other placement\n");

		std::string off5 = Line("{\\an5\\pos(400,600)\\bord0\\shad0\\p1}m 100 100 l 300 100 300 200 100 200");
		auto b2 = r.Render(Script(800, 1200, "", off5), 800, 1200);
		std::printf("RESULT B2  same drawing with \\an5\\pos(400,600) -> %s\n", Describe(b2.box).c_str());

		// Normalised drawing (min coordinates 0,0) 200x100 with \an5\pos(400,600): should be centred on pos
		std::string norm5 = Line("{\\an5\\pos(400,600)\\bord0\\shad0\\p1}" + Rect(200, 100));
		auto b3 = r.Render(Script(800, 1200, "", norm5), 800, 1200);
		std::printf("RESULT B3  normalised 200x100 drawing with \\an5\\pos(400,600) -> %s (centred on pos would be x=300 y=550)\n", Describe(b3.box).c_str());
		Check(BoxIs(b3.box, 300, 550, 200, 100, 2), "B3 a drawing starting at 0,0 is centred on \\pos by \\an5");
	}

	// ---- C. Wrapping of positioned text under WrapStyle 0 ------------------------------------
	{
		std::string words;
		for (int i = 0; i < 40; ++i) words += "word" + std::to_string(i) + " ";
		auto c1 = r.Render(Script(800, 1200, "", Line("{\\an5\\pos(400,600)}" + words)), 800, 1200);
		std::printf("RESULT C1  40 words, \\an5\\pos(400,600), 800 wide -> %s images=%d\n", Describe(c1.box).c_str(), c1.images);
		auto c2 = r.Render(Script(800, 1200, "", Line("{\\an5\\pos(700,600)}" + words)), 800, 1200);
		std::printf("RESULT C2  40 words, \\an5\\pos(700,600), near the right edge -> %s images=%d\n", Describe(c2.box).c_str(), c2.images);
		if (c1.box.empty())
			std::printf("RESULT C   no text rendered (no usable font on this machine); text results are void\n");
		else {
			Check(c1.box.x0 >= 0 && c1.box.x1 <= 800, "C1 centered text must stay inside the page width");
			std::printf("RESULT C2  verdict: %s\n", c2.box.x1 > 800 ? "overflows the page" : (c2.box.x0 < 400 ? "wraps within the full page width (pos does not narrow it)" : "wraps narrowly around pos"));
		}
	}

	// ---- C (cont). What controls the wrap width of a positioned line? ------------------------------
	{
		std::string words;
		for (int i = 0; i < 40; ++i) words += "word" + std::to_string(i) + " ";
		auto c3 = r.Render(Script(800, 1200, "", LineM("{\\an5\\pos(400,600)}" + words, 250, 250)), 800, 1200);
		std::printf("RESULT C3  \\an5\\pos(400,600) with MarginL=MarginR=250 (a 300 px column) -> %s images=%d\n", Describe(c3.box).c_str(), c3.images);
		auto c4 = r.Render(Script(800, 1200, "", Line("{\\an5\\pos(400,600)\\q2}" + words)), 800, 1200);
		std::printf("RESULT C4  \\q2 (no wrapping) -> %s images=%d\n", Describe(c4.box).c_str(), c4.images);
		auto c5 = r.Render(Script(800, 1200, "", Line("{\\an5\\pos(400,600)}word0 word1 word2\\Nword3 word4\\Nword5")), 800, 1200);
		std::printf("RESULT C5  explicit \\N line breaks, 3 lines -> %s images=%d\n", Describe(c5.box).c_str(), c5.images);
		if (!c3.box.empty())
			std::printf("RESULT C3  verdict: margins %s the wrap width of a \\pos line (box width %d, expected <= 300 if they do)\n", c3.box.w() <= 305 ? "DO control" : "do NOT control", c3.box.w());
	}

	// ---- D. LayoutRes and scaled borders ------------------------------------------------------------
	{
		std::string bord = Line("{\\an7\\pos(100,100)\\bord10\\shad0\\p1}" + Rect(200, 100));
		auto d0 = r.Render(Script(800, 1200, "", bord), 800, 1200);
		auto d1 = r.Render(Script(800, 1200, "", bord), 1600, 2400);
		auto d2 = r.Render(Script(800, 1200, "LayoutResX: 1600\nLayoutResY: 2400\n", bord), 1600, 2400);
		auto d3 = r.Render(Script(800, 1200, "LayoutResX: 1600\nLayoutResY: 2400\n", bord), 1600, 2400, 1600, 2400);
		std::printf("RESULT D0  border 10, frame=playres 800x1200            -> %s\n", Describe(d0.box).c_str());
		std::printf("RESULT D1  border 10, frame 2x, no LayoutRes             -> %s\n", Describe(d1.box).c_str());
		std::printf("RESULT D2  border 10, frame 2x, LayoutRes 1600x2400      -> %s\n", Describe(d2.box).c_str());
		std::printf("RESULT D3  same, storage size set to 1600x2400            -> %s\n", Describe(d3.box).c_str());
		auto d4 = r.Render(Script(800, 1200, "", bord, false), 1600, 2400);
		auto d5 = r.Render(Script(800, 1200, "LayoutResX: 1600\nLayoutResY: 2400\n", bord, false), 1600, 2400, 1600, 2400);
		auto d6 = r.Render(Script(800, 1200, "", bord, false), 1600, 2400, 800, 1200);
		std::printf("RESULT D4  ScaledBorderAndShadow no, frame 2x                -> %s\n", Describe(d4.box).c_str());
		std::printf("RESULT D5  no, frame 2x, LayoutRes 1600x2400 and storage 2x    -> %s\n", Describe(d5.box).c_str());
		std::printf("RESULT D6  no, frame 2x, storage size = PlayRes (800x1200)     -> %s\n", Describe(d6.box).c_str());
		auto grow = [](Box const& b, int base_w) { return b.empty() ? 0.0 : (b.w() - base_w) / 2.0; };   // border per side
		double g0 = grow(d0.box, 200), g1 = grow(d1.box, 400), g2 = grow(d2.box, 400);
		std::printf("RESULT D   border per side: 1x=%.1f px, 2x frame=%.1f px, 2x with LayoutRes=%.1f px (a page-scaled border would be 2.0x the 1x value)\n", g0, g1, g2);
	}

	// ---- E. Tall strip speed -------------------------------------------------------------------------
	{
		const int W = 800, H = 20000;
		std::string events;
		for (int i = 0; i < 300; ++i) {
			int y = 60 + i * 66;
			events += Line("{\\an5\\pos(400," + std::to_string(y) + ")\\bord2\\blur3\\clip(0," + std::to_string(y - 40) + ",800," + std::to_string(y + 40) + ")}Line " + std::to_string(i) + " with some words in a bubble");
			if (i % 3 == 0)
				events += Line("{\\an7\\pos(" + std::to_string(40 + (i % 5) * 120) + "," + std::to_string(y - 20) + ")\\bord3\\blur2\\1c&HFFFFFF&\\p1}" + Rect(100, 40));
		}
		auto e0 = r.Render(Script(W, H, "", events), W, H);   // first frame includes font setup
		auto e1 = r.Render(Script(W, H, "", events), W, H);
		auto e2 = r.Render(Script(W, H, "", events), W, H);
		std::printf("RESULT E1  strip 800x20000, 300 text lines + 100 drawings, blur and clip: first %.0f ms, then %.0f ms and %.0f ms; images=%d, image area=%.1f Mpx (frame=%.1f Mpx)\n",
			e0.ms, e1.ms, e2.ms, e1.images, e1.area / 1e6, (double)W * H / 1e6);
		Check(e1.ms < 10000 && e2.ms < 10000, "E1 whole-strip render must take under 10 s per frame");

		// Chunk alternative: only the lines whose y falls into one 2000 px window, PlayRes/frame 800x2000.
		std::string chunk;
		for (int i = 0; i < 300; ++i) {
			int y = 60 + i * 66;
			if (y >= 2000) break;
			chunk += Line("{\\an5\\pos(400," + std::to_string(y) + ")\\bord2\\blur3\\clip(0," + std::to_string(y - 40) + ",800," + std::to_string(y + 40) + ")}Line " + std::to_string(i) + " with some words in a bubble");
		}
		auto e3 = r.Render(Script(W, 2000, "", chunk), W, 2000);
		auto e4 = r.Render(Script(W, 2000, "", chunk), W, 2000);
		std::printf("RESULT E2  one 800x2000 chunk (about 30 lines): %.0f ms then %.0f ms; images=%d\n", e3.ms, e4.ms, e4.images);
	}

	std::printf("%s\n", hard_failures ? "render spike: HARD FAILURES" : "render spike: expectations met (see RESULT lines for the measurements)");
	return hard_failures ? 1 : 0;
}
