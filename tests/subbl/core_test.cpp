// Subbl core tests: bubble numbering, page layout, TXT export. No wx, no gtest.
#include "subbl/bubble.h"
#include "subbl/page_layout.h"
#include "subbl/txt_export.h"

#include "ass_dialogue.h"
#include "ass_file.h"
#include "ass_parser.h"
#include "options.h"

#include <libaegisub/dispatch.h>
#include <libaegisub/log.h>

#include <cstdio>
#include <sstream>

// Application globals declared in options.h; nothing in the core reads options.
namespace config {
	agi::Options *opt = nullptr;
	agi::MRUManager *mru = nullptr;
	agi::Path *path = nullptr;
	Automation4::AutoloadScriptManager *global_scripts = nullptr;
}

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)
#define CHECK_EQ(a, b) do { auto va = (a); auto vb = (b); if (!(va == vb)) { std::ostringstream os; os << "FAIL " << __FILE__ << ":" << __LINE__ << ": " #a " == " #b "\n  got: [" << va << "]\n  want: [" << vb << "]\n"; std::fputs(os.str().c_str(), stderr); ++failures; } } while (0)

static void Load(AssFile &ass, std::string const& text) {
	AssParser parser(&ass, 1);
	std::istringstream in(text);
	std::string line;
	while (std::getline(in, line)) parser.AddLine(line);
}

static const char *kHeader =
	"[Script Info]\nScriptType: v4.00+\nPlayResX: 800\nPlayResY: 1200\nWrapStyle: 0\n\n"
	"[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
	"Style: Default,Arial,40,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,0,5,0,0,0,1\n\n"
	"[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n";

static void TestSerial() {
	using namespace subbl;
	auto b = ParseSerial("bubble 12");
	CHECK(b && b->kind == SerialKind::Bubble && b->number == 12);
	auto t = ParseSerial("text 3");
	CHECK(t && t->kind == SerialKind::Text && t->number == 3);
	CHECK(!ParseSerial(""));
	CHECK(!ParseSerial("bubble"));
	CHECK(!ParseSerial("bubble 0"));
	CHECK(!ParseSerial("bubble 1x"));
	CHECK(!ParseSerial("karaoke 4"));
	CHECK_EQ(FormatSerial({SerialKind::Text, 7}), std::string("text 7"));
}

static void TestNumbering() {
	using namespace subbl;
	AssFile ass;
	Load(ass, std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 5,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 5,{\\an5}Five\n"
		"Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,bubble 9,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 1,0:00:01.00,0:00:02.00,Default,,0,0,0,text 9,{\\an5}Nine\n"
		"Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,plain line\n");
	CHECK_EQ(NextSerial(ass), 10);
	CHECK_EQ(Renumber(ass), 2);
	std::vector<std::string> effects;
	for (auto const& l : ass.Events) effects.push_back(l.Effect.get());
	CHECK_EQ(effects[0], std::string("bubble 1"));
	CHECK_EQ(effects[1], std::string("text 1"));
	CHECK_EQ(effects[2], std::string("bubble 2"));
	CHECK_EQ(effects[3], std::string("text 2"));
	CHECK_EQ(effects[4], std::string(""));
	CHECK_EQ(NextSerial(ass), 3);

	AssFile empty;
	Load(empty, kHeader);
	CHECK_EQ(NextSerial(empty), 1);
}

static void TestLayout() {
	using namespace subbl;
	PageLayout layout({{800, 1200}, {800, 3000}, {800, 600}});
	CHECK(layout.SharedWidth());
	CHECK_EQ(layout.TotalHeight(), 4800LL);
	auto off = layout.StackOffsets();
	CHECK_EQ(off[0], 0LL); CHECK_EQ(off[1], 1200LL); CHECK_EQ(off[2], 4200LL);
	CHECK_EQ(PageLayout::SlotOf(2).start_ms, 2000);
	CHECK_EQ(PageLayout::SlotOf(2).end_ms, 3000);
	CHECK(layout.PageAtTime(0) && *layout.PageAtTime(0) == 0);
	CHECK(layout.PageAtTime(1999) && *layout.PageAtTime(1999) == 1);
	CHECK(!layout.PageAtTime(3000));
	CHECK(!layout.PageAtTime(-1));
	auto hit = layout.PageAtStackY(1200);
	CHECK(hit && hit->page == 1 && hit->y == 0);
	hit = layout.PageAtStackY(4799);
	CHECK(hit && hit->page == 2 && hit->y == 599);
	CHECK(!layout.PageAtStackY(4800));
	layout.Add({900, 100});
	CHECK(!layout.SharedWidth());
}

static void TestTxt() {
	using namespace subbl;
	AssFile ass;
	Load(ass, std::string(kHeader) +
		"Dialogue: 1,0:00:01.00,0:00:02.00,Default,,0,0,0,text 2,{\\an5}Second {\\i1}bubble{\\i0}\n"
		"Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,bubble 2,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 1,{\\an5}First\\Nline two\\nthree\n"
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,plain subtitle\n"
		"Comment: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 3,{\\an5}commented out\n"
		"Dialogue: 2,0:00:00.00,0:00:01.00,Default,,0,0,0,text 4,wrong layer\n");
	CHECK_EQ(ExportText(ass), std::string("First line two three\n\nSecond bubble\n"));

	AssFile none;
	Load(none, kHeader);
	CHECK_EQ(ExportText(none), std::string(""));
}

int main() {
	agi::dispatch::Init([](agi::dispatch::Thunk) { });
	agi::log::log = new agi::log::LogSink;
	TestSerial();
	TestNumbering();
	TestLayout();
	TestTxt();
	if (failures) { std::fprintf(stderr, "%d check(s) failed\n", failures); return 1; }
	std::puts("subbl-core-test: all checks passed");
	return 0;
}
