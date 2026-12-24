// Suble core tests: bubble numbering, page layout, TXT export. No wx, no gtest.
#include "suble/bubble.h"
#include "suble/bubble_lines.h"
#include "suble/ass_io.h"
#include "suble/document.h"
#include "suble/export.h"
#include "suble/json.h"
#include "suble/line_ops.h"
#include "suble/page_layout.h"
#include "suble/page_renderer.h"
#include "suble/perspective.h"
#include "suble/search_replace.h"
#include "suble/project.h"
#include "suble/attachments.h"
#include <libaegisub/fs.h>
#include "suble/charset.h"
#include "suble/font_collect.h"
#include "suble/shapes.h"
#include "suble/styles.h"
#include "suble/tag_edit.h"
#include "suble/fit_text.h"
#include "suble/text_measure.h"
#include "suble/txt_export.h"
#include "suble/warnings.h"
#include "suble/zip.h"

#include "ass_attachment.h"
#include "ass_dialogue.h"
#include "ass_file.h"
#include "ass_parser.h"
#include "ass_style.h"
#include "options.h"

#include <libaegisub/dispatch.h>
#include <libaegisub/log.h>
#include <libaegisub/util.h>

#include <filesystem>
#include <fstream>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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
	while (std::getline(in, line)) {
		if (!line.empty() && line.back() == '\r') line.pop_back();   // same as the real reader
		parser.AddLine(line);
	}
}

static const char *kHeader =
	"[Script Info]\nScriptType: v4.00+\nPlayResX: 800\nPlayResY: 1200\nWrapStyle: 0\n\n"
	"[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
	"Style: Default,Arial,40,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,0,5,0,0,0,1\n\n"
	"[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n";

static void TestSerial() {
	using namespace suble;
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
	using namespace suble;
	AssFile ass;
	Load(ass, std::string(kHeader) +
		// out of order on purpose: 9 comes before 5, so renumbering has something to put right
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 9,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 9,{\\an5}Nine\n"
		"Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,bubble 5,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 1,0:00:01.00,0:00:02.00,Default,,0,0,0,text 5,{\\an5}Five\n"
		"Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,plain line\n");
	CHECK_EQ(NextSerial(ass), 10);
	// the file's own order decides: the bubble at the top becomes 1, whatever number it carried
	CHECK_EQ(Renumber(ass), 2);
	std::vector<std::string> effects;
	for (auto const& l : ass.Events) effects.push_back(l.Effect.get());
	CHECK_EQ(effects[0], std::string("bubble 1"));
	CHECK_EQ(effects[1], std::string("text 1"));
	CHECK_EQ(effects[2], std::string("bubble 2"));
	CHECK_EQ(effects[3], std::string("text 2"));
	CHECK_EQ(effects[4], std::string(""));
	CHECK_EQ(NextSerial(ass), 3);

	// bubbles out of order are counted the way the file reads: 1, 3, 2, 4 comes out 1, 2, 3, 4
	AssFile jumbled;
	Load(jumbled, std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 1,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 3,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 3,{\\an5}Three\n"
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 2,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 4,{\\an7\\p1}m 0 0 l 10 10\n");
	CHECK_EQ(Renumber(jumbled), 4);
	std::vector<std::string> order;
	for (auto const& l : jumbled.Events) order.push_back(l.Effect.get());
	CHECK_EQ(order[0], std::string("bubble 1"));
	CHECK_EQ(order[1], std::string("bubble 2"));
	CHECK_EQ(order[2], std::string("text 2"));     // the text line keeps up with its own bubble
	CHECK_EQ(order[3], std::string("bubble 3"));
	CHECK_EQ(order[4], std::string("bubble 4"));
	// and running it again changes nothing
	CHECK_EQ(Renumber(jumbled), 4);
	CHECK_EQ(jumbled.Events.front().Effect.get(), std::string("bubble 1"));

	// A copied bubble carries its number with it, so a file can hold two bubbles called 5. Renumber
	// gives each bubble a number of its own, with the text line that follows it.
	AssFile copied;
	Load(copied, std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 5,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 5,{\\an5}Five\n"
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 5,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 5,{\\an5}Five\n"
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 8,{\\an7\\p1}m 0 0 l 10 10\n");
	CHECK_EQ(Renumber(copied), 3);
	std::vector<std::string> twins;
	for (auto const& l : copied.Events) twins.push_back(l.Effect.get());
	CHECK_EQ(twins[0], std::string("bubble 1"));
	CHECK_EQ(twins[1], std::string("text 1"));
	CHECK_EQ(twins[2], std::string("bubble 2"));
	CHECK_EQ(twins[3], std::string("text 2"));
	CHECK_EQ(twins[4], std::string("bubble 3"));

	// a text line that somehow comes before its own bubble still goes with it
	AssFile backwards;
	Load(backwards, std::string(kHeader) +
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 4,{\\an5}Four\n"
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 4,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 7,{\\an7\\p1}m 0 0 l 10 10\n");
	CHECK_EQ(Renumber(backwards), 2);
	std::vector<std::string> order2;
	for (auto const& l : backwards.Events) order2.push_back(l.Effect.get());
	CHECK_EQ(order2[0], std::string("text 1"));
	CHECK_EQ(order2[1], std::string("bubble 1"));
	CHECK_EQ(order2[2], std::string("bubble 2"));

	// Lines added to a file take numbers of their own: a copied bubble and the text with it become a
	// new bubble, while a text line copied on its own stays with the bubble it belongs to.
	AssFile added_to;
	Load(added_to, std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 1,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 1,{\\an5}One\n"
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 1,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 1,{\\an5}One\n");
	std::vector<AssDialogue *> fresh;
	int at = 0;
	for (auto &l : added_to.Events)
		if (at++ >= 2) fresh.push_back(&l);
	RenumberAdded(added_to, fresh);
	std::vector<std::string> pasted;
	for (auto const& l : added_to.Events) pasted.push_back(l.Effect.get());
	CHECK_EQ(pasted[0], std::string("bubble 1"));
	CHECK_EQ(pasted[1], std::string("text 1"));
	CHECK_EQ(pasted[2], std::string("bubble 2"));   // the copy is a bubble of its own
	CHECK_EQ(pasted[3], std::string("text 2"));

	AssFile text_alone;
	Load(text_alone, std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 1,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 1,{\\an5}One\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 1,{\\an5}One again\n");
	std::vector<AssDialogue *> last;
	at = 0;
	for (auto &l : text_alone.Events)
		if (at++ == 2) last.push_back(&l);
	RenumberAdded(text_alone, last);
	CHECK_EQ(text_alone.Events.back().Effect.get(), std::string("text 1"));

	AssFile empty;
	Load(empty, kHeader);
	CHECK_EQ(NextSerial(empty), 1);
}

static void TestLayout() {
	using namespace suble;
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
	using namespace suble;
	AssFile ass;
	Load(ass, std::string(kHeader) +
		"Dialogue: 1,0:00:01.00,0:00:02.00,Default,,0,0,0,text 2,{\\an5}Second {\\i1}bubble{\\i0}\n"
		"Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,bubble 2,{\\an7\\p1}m 0 0 l 10 10\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 1,{\\an5}First\\Nline two\\nthree\n"
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,plain subtitle\n"
		"Comment: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 3,{\\an5}commented out\n"
		"Dialogue: 2,0:00:00.00,0:00:01.00,Default,,0,0,0,text 4,wrong layer\n");
	CHECK_EQ(ExportText(ass), std::string("First line two three\n\nSecond bubble\n"));

	auto entries = ExportTextEntries(ass);
	CHECK_EQ(entries.size(), size_t(2));
	CHECK(entries.size() == 2 && entries[0] == "First line two three" && entries[1] == "Second bubble");

	AssFile none;
	Load(none, kHeader);
	CHECK_EQ(ExportText(none), std::string(""));
	CHECK(ExportTextEntries(none).empty());
}

static void TestJson() {
	using namespace suble::json;
	std::string err;
	auto v = Parse("{\"a\": [1, 2.5, -3e2, true, null, \"x\\u00e9\\ud83d\\ude00\\n\"], \"b\": {}}", err);
	CHECK(v.has_value());
	if (v) {
		auto const* a = v->Find("a");
		CHECK(a && a->AsArray().size() == 6);
		CHECK_EQ(a->AsArray()[0].AsInt(), int64_t(1));
		CHECK(a->AsArray()[1].AsDouble() == 2.5);
		CHECK(a->AsArray()[2].AsDouble() == -300.0);
		CHECK(a->AsArray()[3].AsBool());
		CHECK(a->AsArray()[4].IsNull());
		CHECK_EQ(a->AsArray()[5].AsString(), std::string("x\xC3\xA9\xF0\x9F\x98\x80\n"));
		auto again = Parse(Dump(*v, 2), err);
		CHECK(again && *again == *v);
		auto compact = Parse(Dump(*v, -1), err);
		CHECK(compact && *compact == *v);
	}
	CHECK(!Parse("{\"a\": 1} x", err));
	CHECK(!Parse("[1, 2", err));
	CHECK(!Parse("\"abc", err));
	CHECK(!Parse("{\"a\" 1}", err));
	CHECK(!Parse("\"\\ud83d\"", err));
	CHECK(!Parse("01", err));
	CHECK(!Parse(std::string(500, '['), err));
	CHECK(Parse("\xEF\xBB\xBF[1]", err).has_value());
	Value o;
	o.Set("k", 1); o.Set("k", 2);
	CHECK_EQ(o.AsObject().size(), size_t(1));
	CHECK_EQ(o.Find("k")->AsInt(), int64_t(2));
	CHECK_EQ(Dump(Value(Value::Object{}), -1), std::string("{}"));
}

static bool Has(std::string const& hay, std::string const& needle) { return hay.find(needle) != std::string::npos; }

static void TestAssIo() {
	using namespace suble;
	const std::string fat(80, '!');
	const std::string rich =
		"\xEF\xBB\xBF[Script Info]\r\n; Script generated by Aegisub 3.2.2\r\n; keep me\r\n;second comment\r\nScriptType: v4.00+\r\nPlayResX: 800\r\nPlayResY: 1200\r\n"
		"YCbCr Matrix: TV.709\r\nCustom Header: \xC3\xA9\r\nCollisions: Normal\r\n\r\n"
		"[Aegisub Project Garbage]\r\nLast Style Storage: Comic\r\nExport Encoding: UTF-8\r\nUnknown Garbage Key: dropped\r\n\r\n"
		"[V4+ Styles]\r\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\r\n"
		"Style: Default,Arial,40,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,0,5,0,0,0,1\r\n\r\n"
		"[Fonts]\r\nfontname: test_0.ttf\r\n" + fat + "\r\n!!!!\r\n\r\n"
		"[Custom Data]\r\nFoo: bar\r\n[not a header\r\n\r\nlast line\r\n\r\n"
		"[Events]\r\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\r\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 1,{\\an5}Hello\r\n"
		"Comment: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,a note\r\n\r\n"
		"[Aegisub Extradata]\r\nData: 1,k,eplain\r\n\r\n"
		"[Another Unknown]\r\nX=1\r\n";

	AssFile ass;
	Preserved keep;
	std::string err;
	CHECK(ParseScript(rich, ass, keep, err));
	CHECK(keep.line_ending == "\r\n");
	CHECK_EQ(keep.info_comments.size(), size_t(2));   // the Aegisub-generated comment is not kept, it is regenerated
	CHECK_EQ(keep.unknown_sections.size(), size_t(2));
	CHECK(keep.unknown_sections.size() == 2 && keep.unknown_sections[0].header == "[Custom Data]");
	CHECK(keep.unknown_sections.size() == 2 && keep.unknown_sections[0].lines.size() == 4);   // incl. the bracket-less line and the blank line inside
	CHECK_EQ(ass.Events.size(), size_t(2));
	CHECK_EQ(ass.Attachments.size(), size_t(1));
	CHECK_EQ(ass.Extradata.size(), size_t(1));
	CHECK(ass.Properties.style_storage == "Comic");

	std::string out1 = WriteScript(ass, keep);
	CHECK(Has(out1, "[Script Info]\r\n; Script generated by Suble\r\n; keep me\r\n;second comment\r\nScriptType: v4.00+"));
	CHECK(Has(out1, "YCbCr Matrix: TV.709\r\n"));
	CHECK(Has(out1, "Custom Header: \xC3\xA9\r\n"));
	CHECK(!Has(out1, "Collisions"));
	CHECK(!Has(out1, "Unknown Garbage Key"));
	CHECK(!Has(out1, "\xEF\xBB\xBF"));
	CHECK(Has(out1, "Last Style Storage: Comic\r\n"));
	CHECK(Has(out1, "[Custom Data]\r\nFoo: bar\r\n[not a header\r\n\r\nlast line\r\n"));
	CHECK(Has(out1, "[Another Unknown]\r\nX=1\r\n"));
	CHECK(Has(out1, "Comment: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,a note\r\n"));
	CHECK(Has(out1, "[Fonts]\r\nfontname: test_0.ttf\r\n" + fat + "\r\n!!!!\r\n\r\n"));
	CHECK(Has(out1, "[Aegisub Extradata]\r\nData: 1,k,eplain\r\n"));
	CHECK(out1.find("\n") != std::string::npos && out1.find("\r\n") != std::string::npos);
	{
		// no bare LF anywhere: every LF is part of CRLF
		bool bare = false;
		for (size_t i = 0; i < out1.size(); ++i) if (out1[i] == '\n' && (i == 0 || out1[i - 1] != '\r')) bare = true;
		CHECK(!bare);
	}

	// Idempotent: reading our own output and writing it again changes nothing
	AssFile ass2;
	Preserved keep2;
	CHECK(ParseScript(out1, ass2, keep2, err));
	CHECK(WriteScript(ass2, keep2) == out1);
	CHECK_EQ(ass2.Attachments.size(), size_t(1));
	CHECK(ass2.Attachments.size() == 1 && ass2.Attachments[0].GetEntryData() == ass.Attachments[0].GetEntryData());

	// LF input stays LF
	std::string lf;
	for (char c : out1) if (c != '\r') lf += c;
	AssFile ass3;
	Preserved keep3;
	CHECK(ParseScript(lf, ass3, keep3, err));
	CHECK(keep3.line_ending == "\n");
	std::string out3 = WriteScript(ass3, keep3);
	CHECK(out3 == lf);

	// Errors
	AssFile bad;
	Preserved kb;
	CHECK(!ParseScript("[Script Info]\nScriptType: v9.9\n", bad, kb, err));
	CHECK(!err.empty());

	// Empty and minimal scripts
	AssFile empty;
	Preserved ke;
	CHECK(ParseScript("", empty, ke, err));
	CHECK_EQ(WriteScript(empty, ke), std::string("[Script Info]\n; Script generated by Suble\n"));
}

static std::string Noise(size_t n) {
	std::string s;
	uint32_t x = 12345;
	for (size_t i = 0; i < n; ++i) { x = x * 1664525u + 1013904223u; s += char(x >> 24); }
	return s;
}

static void TestZip() {
	using namespace suble;
	std::string err;
	std::vector<ZipEntry> in = {
		{"a.txt", std::string(100000, 'a')},
		{"dir/empty", ""},
		{"noise.bin", Noise(5000)},
		{"na\xC3\xAFve.txt", "utf8 name"},
	};
	auto zip = WriteZip(in, err);
	CHECK(zip.has_value());
	if (!zip) return;
	CHECK(zip->size() < 20000);   // the compressible entry really is deflated
	auto zip2 = WriteZip(in, err);
	CHECK(zip2 && *zip2 == *zip); // deterministic
	auto out = ReadZip(*zip, err);
	CHECK(out.has_value());
	if (out) {
		CHECK_EQ(out->size(), in.size());
		for (size_t i = 0; i < in.size() && i < out->size(); ++i) {
			CHECK((*out)[i].name == in[i].name);
			CHECK((*out)[i].data == in[i].data);
		}
	}

	CHECK(!WriteZip({{"../evil", "x"}}, err));
	CHECK(!WriteZip({{"/abs", "x"}}, err));
	CHECK(!WriteZip({{"", "x"}}, err));
	CHECK(!WriteZip({{"d", "1"}, {"d", "2"}}, err));

	CHECK(!ReadZip("", err));
	CHECK(!ReadZip("this is not a zip file at all, just text", err));
	CHECK(!ReadZip(zip->substr(0, zip->size() - 30), err));

	// Flip a byte inside the stored noise entry: the CRC check must catch it
	std::string bad = *zip;
	size_t at = bad.find(in[2].data.substr(100, 40));
	CHECK(at != std::string::npos);
	if (at != std::string::npos) {
		bad[at + 5] ^= 0x55;
		CHECK(!ReadZip(bad, err));
		CHECK(err.find("checksum") != std::string::npos);
	}
}

static const char *kScriptWithExtras =
	"[Script Info]\r\n; keep me\r\nScriptType: v4.00+\r\nPlayResX: 800\r\nPlayResY: 1200\r\nYCbCr Matrix: TV.709\r\nCustom Header: \xC3\xA9\r\n\r\n"
	"[V4+ Styles]\r\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\r\n"
	"Style: Default,Arial,40,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,0,5,0,0,0,1\r\n\r\n"
	"[Aegisub Extradata]\r\nData: 1,k,v\r\n\r\n"
	"[Events]\r\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\r\n"
	"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 1,{\\an5}Hello\r\n";

static void TestProject() {
	using namespace suble;
	std::string err;

	Project p;
	p.script = kScriptWithExtras;
	p.pages = {{"001.png", "pages/001.png", true, 800, 1200, 0},
	           {"002.png", "C:/comic/002.png", false, 800, 3000, 1},
	           {"003.png", "C:/comic/003.png", false, 800, 2000, 1}};
	p.chapters = {{0, "Intro"}, {2, "Chapter \"2\""}};
	p.editor = {1.75, false, true, 4};
	p.files = {{"pages/001.png", Noise(3000)}, {"thumbs/001.png", Noise(200)}};
	p.extra.Set("future_key", suble::json::Value("kept"));

	auto bytes = SaveProject(p, err);
	CHECK(bytes.has_value());
	if (!bytes) { std::fprintf(stderr, "save error: %s\n", err.c_str()); return; }
	auto q = LoadProject(*bytes, err);
	CHECK(q.has_value());
	if (!q) { std::fprintf(stderr, "load error: %s\n", err.c_str()); return; }

	CHECK(q->script == kScriptWithExtras);   // byte for byte: CRLF, unknown header, extradata, YCbCr Matrix
	CHECK_EQ(q->pages.size(), size_t(3));
	CHECK(q->pages[1].source == "C:/comic/002.png" && !q->pages[1].embedded && q->pages[1].strip == 1);
	CHECK_EQ(q->pages[2].height, 2000);
	CHECK_EQ(q->chapters.size(), size_t(2));
	CHECK(q->chapters[1].title == "Chapter \"2\"" && q->chapters[1].page == 2);
	CHECK(q->editor.zoom == 1.75 && !q->editor.number_boxes && q->editor.linked_move && q->editor.selected_line == 4);
	CHECK(q->files.size() == 2 && q->FindFile("pages/001.png") && q->FindFile("pages/001.png")->data == p.files[0].data);
	CHECK(q->extra.Find("future_key") && q->extra.Find("future_key")->AsString() == "kept");
	CHECK_EQ(q->Layout().TotalHeight(), 6200LL);
	CHECK(!q->Layout().SharedWidth() == false);

	// A second save of the loaded project gives the same bytes
	auto again = SaveProject(*q, err);
	CHECK(again && *again == *bytes);

	// The stored script feeds the core directly
	AssFile ass;
	Load(ass, q->script);
	CHECK_EQ(suble::ExportText(ass), std::string("Hello\n"));

	// Save-time validation
	Project bad = p;
	bad.files.clear();
	CHECK(!SaveProject(bad, err) && err.find("missing") != std::string::npos);
	bad = p; bad.pages[0].width = 0;
	CHECK(!SaveProject(bad, err));
	bad = p; bad.chapters.push_back({9, "far"});
	CHECK(!SaveProject(bad, err));
	bad = p; bad.files.push_back({"script.ass", "x"});
	CHECK(!SaveProject(bad, err));

	// Load-time validation
	auto no_script = WriteZip({{"project.json", "{\"version\":1}"}}, err);
	CHECK(no_script && !LoadProject(*no_script, err) && err.find("script.ass") != std::string::npos);
	auto no_json = WriteZip({{"script.ass", "x"}}, err);
	CHECK(no_json && !LoadProject(*no_json, err) && err.find("project.json") != std::string::npos);
	auto bad_json = WriteZip({{"script.ass", "x"}, {"project.json", "{oops"}}, err);
	CHECK(bad_json && !LoadProject(*bad_json, err));
	auto future = WriteZip({{"script.ass", "x"}, {"project.json", "{\"version\":2}"}}, err);
	CHECK(future && !LoadProject(*future, err) && err.find("version") != std::string::npos);
	auto minimal = WriteZip({{"script.ass", "x"}, {"project.json", "{\"version\":1}"}}, err);
	auto m = minimal ? LoadProject(*minimal, err) : std::nullopt;
	CHECK(m && m->pages.empty() && m->editor.number_boxes && m->editor.zoom == 1.0);
	CHECK(!LoadProject("garbage", err));
}

static std::string DocScript() {
	return std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,text 1,One\n"
		"Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,text 2,Two\n"
		"Dialogue: 0,0:00:02.00,0:00:03.00,Default,,0,0,0,text 3,Three\n";
}

static std::string TextOf(suble::Document const& d, int row) {
	auto *line = d.Line(row);
	return line ? line->Text.get() : std::string("<none>");
}

static void ThreePages(suble::Document &d) {
	d.Proj().pages = {{"a.png", "a.png", false, 800, 1200, 0}, {"b.png", "b.png", false, 800, 1200, 0}, {"c.png", "c.png", false, 800, 1200, 0}};
}

static void TestDocumentPages() {
	using namespace suble;
	std::string err;
	Document d;
	CHECK(d.OpenScript(DocScript(), err));
	CHECK(!d.IsModified());

	PageInfo a{"a.png", "pages/001-a.png", true, 800, 1200, 0};
	PageInfo b{"b.png", "pages/002-b.png", true, 800, 900, 0};
	d.AddPages({a, b}, {{"pages/001-a.png", "AAA"}, {"pages/002-b.png", "BBB"}});
	CHECK_EQ(d.Proj().pages.size(), size_t(2));
	CHECK(d.IsModified() && d.CanUndo());
	CHECK_EQ(d.UndoDescription(), std::string("add pages"));
	CHECK(d.FindPageFile(1) && d.FindPageFile(1)->data == "BBB");

	// A line inserted with a page goes onto that page's slot.
	int row = d.InsertLine(0, size_t(1));
	CHECK(d.PageOfLine(row).has_value() && *d.PageOfLine(row) == 1);

	// Save and reopen keeps pages and image bytes.
	auto bytes = d.SaveProject(err);
	CHECK(bytes.has_value());
	Document e;
	CHECK(e.OpenProject(*bytes, err));
	CHECK_EQ(e.Proj().pages.size(), size_t(2));
	CHECK(e.FindPageFile(0) && e.FindPageFile(0)->data == "AAA");

	// Spacing is saved and undoable
	d.SetPageSpacing(40);
	CHECK_EQ(d.PageSpacing(), 40);
	d.Undo();
	CHECK_EQ(d.PageSpacing(), 20);   // the default
	d.Redo();
	auto with_spacing = d.SaveProject(err);
	Document sp;
	CHECK(with_spacing && sp.OpenProject(*with_spacing, err));
	CHECK_EQ(sp.PageSpacing(), 40);

	// Embedded <-> linked
	{
		Document m;
		CHECK(m.OpenScript(DocScript(), err));
		CHECK(!m.LinkImages());
		m.AddPages({a}, {{"pages/001-a.png", "AAA"}});
		auto embedded_bytes = m.SaveProject(err);
		PageInfo linked{"a.png", "/some/dir/a.png", false, 800, 1200, 0};
		m.ReplacePages({linked}, {}, true, "image mode");
		CHECK(m.LinkImages());
		CHECK(m.FindPageFile(0) == nullptr);
		auto linked_bytes = m.SaveProject(err);
		CHECK(embedded_bytes && linked_bytes && linked_bytes->size() < embedded_bytes->size());
		Document m2;
		CHECK(linked_bytes && m2.OpenProject(*linked_bytes, err));
		CHECK(m2.LinkImages());
		CHECK(!m2.Proj().pages[0].embedded && m2.Proj().pages[0].source == "/some/dir/a.png");
		CHECK(m2.Proj().files.empty());
		m.Undo();
		CHECK(!m.LinkImages() && m.FindPageFile(0) && m.FindPageFile(0)->data == "AAA");
		m.ReplacePages({a}, {{"pages/001-a.png", "NEW"}}, false, "image mode");
		CHECK(m.FindPageFile(0)->data == "NEW");
	}

	// Remove pages: lines follow their pages
	{
		Document r;
		CHECK(r.OpenScript(DocScript(), err));
		std::vector<PageInfo> infos;
		std::vector<ZipEntry> files;
		for (int i = 0; i < 4; ++i) {
			std::string n = "pages/00" + std::to_string(i + 1) + ".png";
			infos.push_back({n, n, true, 800, 1000, 0});
			files.push_back({n, std::string(1, char('A' + i))});
		}
		r.AddPages(infos, files);
		CHECK_EQ(r.LineCount(), 3);
		r.SetLinePage(0, 0);
		r.SetLinePage(1, 2);   // will be removed
		r.SetLinePage(2, 3);
		r.Commit("place lines");
		r.RemovePages({2, 0, 99});
		CHECK_EQ(r.Proj().pages.size(), size_t(2));
		CHECK_EQ(r.Proj().pages[0].name, std::string("pages/002.png"));
		// line 0 was on removed page 0: it takes page 0's place (now "002")
		CHECK(r.PageOfLine(0) && *r.PageOfLine(0) == 0);
		// line 1 was on removed page 2: the next kept page (old 3) is new index 1
		CHECK(r.PageOfLine(1) && *r.PageOfLine(1) == 1);
		// line 2 was on old page 3, now index 1
		CHECK(r.PageOfLine(2) && *r.PageOfLine(2) == 1);
		r.Undo();
		CHECK_EQ(r.Proj().pages.size(), size_t(4));
		CHECK(r.PageOfLine(1) && *r.PageOfLine(1) == 2);
		r.Redo();
		// Saving writes only the images that pages still use
		auto saved = r.SaveProject(err);
		CHECK(saved.has_value());
		Document r2;
		CHECK(saved && r2.OpenProject(*saved, err));
		CHECK_EQ(r2.Proj().files.size(), size_t(2));
		// Removing everything leaves lines where they are
		r.RemovePages({0, 1});
		CHECK(r.Proj().pages.empty());
		r.SetLinesPage({0, 1}, 0);
	}

	// SetLinesPage
	{
		Document r;
		CHECK(r.OpenScript(DocScript(), err));
		r.AddPages({a, b}, {{"pages/001-a.png", "AAA"}, {"pages/002-b.png", "BBB"}});
		r.SetLinesPage({0, 2}, 1);
		CHECK(r.PageOfLine(0) && *r.PageOfLine(0) == 1);
		CHECK(r.PageOfLine(2) && *r.PageOfLine(2) == 1);
		CHECK_EQ(r.UndoDescription(), std::string("set page"));
		r.Undo();
		CHECK(r.PageOfLine(0) && *r.PageOfLine(0) == 0);
	}

	// Undo of adding pages
	e.ClearPages();
	CHECK(e.Proj().pages.empty());
	e.Undo();
	CHECK_EQ(e.Proj().pages.size(), size_t(2));
}

static void TestUndoSelection() {
	using namespace suble;
	std::string err;
	Document d;
	CHECK(d.OpenScript(DocScript(), err));
	d.SetLineText(0, "A");
	d.SetSelection({2}, 2);   // moved after the edit: the newest undo entry follows the selection
	d.SetLineText(2, "B");
	d.Undo();
	CHECK_EQ(d.ActiveRow(), 2);   // Aegisub restores the selection that was current in the earlier state
	d.Redo();
	CHECK_EQ(d.ActiveRow(), 2);
}

static void TestDocument() {
	using namespace suble;
	std::string err;

	Document d;
	CHECK(d.OpenScript(DocScript(), err));
	CHECK_EQ(d.LineCount(), 3);
	CHECK_EQ(d.ActiveRow(), 0);
	CHECK(!d.CanUndo() && !d.CanRedo() && !d.IsModified());

	// Observers and basic undo / redo
	std::vector<DocumentChange> seen;
	int sub = d.Subscribe([&](DocumentChange const& c) { seen.push_back(c); });
	d.SetLineText(1, "Zwei");
	CHECK_EQ(TextOf(d, 1), std::string("Zwei"));
	CHECK(d.CanUndo() && d.IsModified());
	CHECK_EQ(d.UndoDescription(), std::string("edit text"));
	CHECK(!seen.empty() && seen[0].kind == DocumentChange::Kind::LineText && seen[0].rows == std::vector<int>{1});
	d.Undo();
	CHECK_EQ(TextOf(d, 1), std::string("Two"));
	CHECK(!d.IsModified() && d.CanRedo());
	CHECK_EQ(d.RedoDescription(), std::string("edit text"));
	d.Redo();
	CHECK_EQ(TextOf(d, 1), std::string("Zwei"));
	CHECK(d.IsModified());
	size_t before = seen.size();
	d.Unsubscribe(sub);
	d.Undo();
	CHECK_EQ(seen.size(), before);   // no more notifications after unsubscribing

	// Branch: a new edit after undo drops the redo steps
	d.SetLineText(1, "Deux");
	CHECK(!d.CanRedo());
	CHECK_EQ(TextOf(d, 1), std::string("Deux"));

	// Coalescing: typing is one undo step
	Document t;
	CHECK(t.OpenScript(DocScript(), err));
	t.SetLineText(0, "A", "typing");
	t.SetLineText(0, "AB", "typing");
	t.SetLineText(0, "ABC", "typing");
	CHECK_EQ(TextOf(t, 0), std::string("ABC"));
	t.Undo();
	CHECK_EQ(TextOf(t, 0), std::string("One"));
	CHECK(!t.CanUndo());
	t.Redo();
	CHECK_EQ(TextOf(t, 0), std::string("ABC"));
	t.SetLineText(0, "ABCD", "other");   // a different id starts a new step
	t.Undo();
	CHECK_EQ(TextOf(t, 0), std::string("ABC"));

	// Coalescing does not merge across a save
	Document sv;
	CHECK(sv.OpenScript(DocScript(), err));
	ThreePages(sv);
	sv.SetLineText(0, "x", "typing");
	CHECK(sv.SaveProject(err).has_value());
	CHECK(!sv.IsModified());
	sv.SetLineText(0, "xy", "typing");
	CHECK(sv.IsModified());
	sv.Undo();
	CHECK_EQ(TextOf(sv, 0), std::string("x"));
	CHECK(!sv.IsModified());

	// Insert and delete lines
	Document e;
	CHECK(e.OpenScript(DocScript(), err));
	int row = e.InsertLine(1);
	CHECK_EQ(row, 1);
	CHECK_EQ(e.LineCount(), 4);
	CHECK_EQ(TextOf(e, 1), std::string(""));
	CHECK(e.Line(1)->Style.get() == "Default" && int(e.Line(1)->Start) == 0 && int(e.Line(1)->End) == 1000);
	CHECK_EQ(e.ActiveRow(), 1);
	CHECK(e.Selection() == std::vector<int>{1});
	e.Undo();
	CHECK_EQ(e.LineCount(), 3);
	CHECK(e.Selection() == std::vector<int>{0} && e.ActiveRow() == 0);
	e.DeleteLines({0, 2, 2, 9});
	CHECK_EQ(e.LineCount(), 1);
	CHECK_EQ(TextOf(e, 0), std::string("Two"));
	CHECK_EQ(e.ActiveRow(), 0);
	e.Undo();
	CHECK_EQ(e.LineCount(), 3);
	CHECK_EQ(TextOf(e, 2), std::string("Three"));
	CHECK_EQ(e.RowOf(e.Line(2)), 2);
	CHECK_EQ(e.Line(7) == nullptr, true);

	// Selection clamping
	e.SetSelection({2, 7, -1, 2}, 9);
	CHECK(e.Selection() == std::vector<int>{2} && e.ActiveRow() == 2);

	// Pages and hidden slots
	Document pg;
	CHECK(pg.OpenScript(DocScript(), err));
	ThreePages(pg);
	CHECK(pg.PageOfLine(2) && *pg.PageOfLine(2) == 2);
	pg.SetLinePage(0, 2);
	CHECK_EQ(int(pg.Line(0)->Start), 2000);
	CHECK_EQ(int(pg.Line(0)->End), 3000);
	CHECK(pg.PageOfLine(0) && *pg.PageOfLine(0) == 2);
	CHECK(!pg.PageOfLine(5));

	// Empty document
	Document n;
	n.NewEmpty();
	CHECK_EQ(n.LineCount(), 0);
	CHECK_EQ(n.ActiveRow(), -1);
	CHECK_EQ(n.InsertLine(0), 0);
	CHECK(n.Line(0)->Style.get() == "Default" && int(n.Line(0)->Start) == 0 && int(n.Line(0)->End) == 1000);
	n.DeleteLines({0});
	CHECK_EQ(n.LineCount(), 0);
	CHECK_EQ(n.ActiveRow(), -1);

	// Project round trip through the document
	Document p;
	CHECK(p.OpenScript(DocScript(), err));
	ThreePages(p);
	p.SetLineText(1, "Zwei");
	p.SetSelection({2}, 2);
	auto bytes = p.SaveProject(err);
	CHECK(bytes.has_value());
	CHECK(!p.IsModified());
	if (bytes) {
		Document q;
		CHECK(q.OpenProject(*bytes, err));
		CHECK_EQ(TextOf(q, 1), std::string("Zwei"));
		CHECK_EQ(q.Proj().pages.size(), size_t(3));
		CHECK_EQ(q.ActiveRow(), 2);
		CHECK(!q.IsModified() && !q.CanUndo());
		CHECK(q.ScriptText() == p.ScriptText());
		Document bad;
		CHECK(!bad.OpenProject("not a project", err));
		CHECK(!err.empty());
	}
}

static void TestPageScript() {
	using namespace suble;
	CHECK(MakePageScript("[Script Info]\nScriptType: v4.00+\nPlayResX: 800\nPlayResY: 1200\nLayoutResX: 1600\nLayoutResY: 2400\nWrapStyle: 0\n\n[Events]\nDialogue: x\n", {800, 3000})
		== "[Script Info]\nScriptType: v4.00+\nPlayResX: 800\nPlayResY: 3000\nWrapStyle: 0\n\n[Events]\nDialogue: x\n");
	CHECK(MakePageScript("[Script Info]\r\nPlayResX: 800\r\nPlayResY: 1200\r\n", {1200, 2000}) == "[Script Info]\r\nPlayResX: 800\r\nPlayResY: 1333\r\n");
	CHECK(MakePageScript("[Script Info]\nTitle: x\n\n[Events]\n", {600, 900}) == "[Script Info]\nPlayResX: 384\nPlayResY: 576\nTitle: x\n\n[Events]\n");
	CHECK(MakePageScript("[Script Info]\nPlayResY: 1200\nPlayResX: 800\n", {800, 1000}) == "[Script Info]\nPlayResX: 800\nPlayResY: 1000\n");
	CHECK(MakePageScript("[Script Info]\nplayresx: 640\n[V4+ Styles]\nPlayResY: not in the info section\n", {640, 480})
		== "[Script Info]\nPlayResX: 640\nPlayResY: 480\n[V4+ Styles]\nPlayResY: not in the info section\n");
}

struct PixBox { int x0 = 0, y0 = 0, x1 = -1, y1 = -1; bool empty() const { return x1 <= x0; } };

static PixBox BoxOfAlpha(std::vector<uint8_t> const& bgra, int w, int h) {
	PixBox b;
	bool first = true;
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x) {
			if (!bgra[((size_t)y * w + x) * 4 + 3]) continue;
			if (first) { b = {x, y, x + 1, y + 1}; first = false; }
			else { b.x0 = std::min(b.x0, x); b.y0 = std::min(b.y0, y); b.x1 = std::max(b.x1, x + 1); b.y1 = std::max(b.y1, y + 1); }
		}
	return b;
}

static bool BoxNear(PixBox const& b, int x, int y, int w, int h, int tol) {
	return !b.empty() && std::abs(b.x0 - x) <= tol && std::abs(b.y0 - y) <= tol && std::abs((b.x1 - b.x0) - w) <= tol && std::abs((b.y1 - b.y0) - h) <= tol;
}

static void TestWarnings() {
	using namespace suble;

	// The tags a page has no time for, each found once however often it appears
	CHECK_EQ(AnimatedTagsIn("{\\pos(1,2)\\b1}plain").size(), size_t(0));
	{
		auto found = AnimatedTagsIn("{\\move(1,2,3,4)\\t(0,500,\\frz30)}spin{\\fad(100,200)}");
		CHECK_EQ(found.size(), size_t(3));
		CHECK_EQ(found[0], "\\move");
		CHECK_EQ(found[1], "\\t");
		CHECK_EQ(found[2], "\\fad");
	}
	CHECK_EQ(AnimatedTagsIn("{\\fade(255,0,255,0,1,2,3)}x").front(), "\\fade");
	CHECK_EQ(AnimatedTagsIn("{\\k50}ka{\\kf20}ra{\\K10}o{\\ko5}ke{\\kt100}!").size(), size_t(5));
	// tags that only look like them are left alone
	CHECK(AnimatedTagsIn("{\\fscx50\\fn Movie\\be1}x").empty());

	// Taking them off: the line stays where the movement began, the rest simply goes
	CHECK_EQ(WithoutAnimatedTags("{\\move(10,20,300,400)}hi"), "{\\pos(10,20)}hi");
	CHECK_EQ(WithoutAnimatedTags("{\\move(10.5,20,300,400,0,500)\\b1}hi"), "{\\pos(10.5,20)\\b1}hi");
	CHECK_EQ(WithoutAnimatedTags("{\\an5\\fad(100,200)\\pos(1,2)}hi"), "{\\an5\\pos(1,2)}hi");
	CHECK_EQ(WithoutAnimatedTags("{\\t(0,500,\\frz30\\fscx120)\\c&HFF&}hi"), "{\\c&HFF&}hi");
	CHECK_EQ(WithoutAnimatedTags("{\\k50}ka{\\kf20}ra"), "kara");       // the empty blocks go too
	CHECK_EQ(WithoutAnimatedTags("{\\b1}plain"), "{\\b1}plain");
	CHECK_EQ(WithoutAnimatedTags("no tags at all"), "no tags at all");

	// What is wrong with a whole project
	Document doc;
	std::string err;
	CHECK(doc.OpenScript(std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 1,{\\pos(10,10)\\p1}m 0 0 l 9 9\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 1,{\\an5\\move(1,2,3,4)}moving\n"
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 2,{\\pos(20,20)\\p1}m 0 0 l 9 9\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 3,{\\an5}orphan\n"
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 3,{\\an5\\k20}twin\n"
		"Comment: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,{\\fad(1,2)}commented out\n", err));

	auto found = CheckLines(doc);
	CHECK_EQ(found.size(), size_t(4));
	// row 1: the text line that moves
	CHECK_EQ(found[0].row, 1);
	CHECK_EQ(found[0].kinds.size(), size_t(1));
	CHECK(found[0].kinds.front() == WarningKind::AnimatedTags);
	CHECK_EQ(found[0].tags.front(), "\\move");
	// row 2: a bubble whose text line never arrived
	CHECK_EQ(found[1].row, 2);
	CHECK(found[1].kinds.front() == WarningKind::BubbleWithoutText);
	// rows 3 and 4: two text lines with the same number and no bubble 3 at all
	CHECK_EQ(found[2].row, 3);
	CHECK_EQ(found[2].kinds.size(), size_t(2));
	CHECK(found[2].kinds[0] == WarningKind::TextWithoutBubble);
	CHECK(found[2].kinds[1] == WarningKind::DuplicateSerial);
	CHECK_EQ(found[3].row, 4);
	CHECK(found[3].kinds[0] == WarningKind::KaraokeTags);
	// the commented line is not drawn, so it is not warned about
	CHECK(std::none_of(found.begin(), found.end(), [](LineWarning const& w) { return w.row == 5; }));

	// with a fit check the text lines are measured against their own bubbles as well
	{
		Document bubbled;
		CHECK(bubbled.OpenScript(std::string(kHeader), err));
		Shape const *shape = FindShape("rectangle");
		const int bubble = AddBubble(bubbled, *shape, 0, {100, 100, 200, 120, shape});
		const int text = AddTextForBubble(bubbled, bubble);
		bubbled.SetLineText(text, "{\\an5\\pos(200,160)}Hi");

		FitCheck check{bubbled.ScriptText()};
		CHECK(CheckLines(bubbled, &check).empty());          // it fits, and both halves are there
		// the same words at four times the size no longer do
		bubbled.SetLineText(text, "{\\an5\\pos(200,160)\\fs160}Hi there, everyone");
		auto over = CheckLines(bubbled, &check);
		CHECK_EQ(over.size(), size_t(1));
		CHECK_EQ(over.front().row, text);
		CHECK(over.front().kinds.front() == WarningKind::DoesNotFit);
		// and without a fit check nothing is measured at all
		CHECK(CheckLines(bubbled).empty());
	}

	// Removing the tags is one undo step and leaves everything else alone
	CHECK_EQ(RemoveAnimatedTags(doc, {0, 1, 2, 3, 4, 5}, "remove animated tags"), 2);
	CHECK_EQ(doc.Line(1)->Text.get(), "{\\an5\\pos(1,2)}moving");
	CHECK_EQ(doc.Line(4)->Text.get(), "{\\an5}twin");
	CHECK_EQ(doc.UndoDescription(), "remove animated tags");
	CHECK_EQ(RemoveAnimatedTags(doc, {0, 1, 2, 3, 4, 5}, "remove animated tags"), 0);
	doc.Undo();
	CHECK_EQ(doc.Line(1)->Text.get(), "{\\an5\\move(1,2,3,4)}moving");

	// every kind has something to say for itself
	for (auto kind : {WarningKind::AnimatedTags, WarningKind::KaraokeTags, WarningKind::DoesNotFit,
	                  WarningKind::BubbleWithoutText, WarningKind::TextWithoutBubble,
	                  WarningKind::DuplicateSerial})
		CHECK(std::string(WarningText(kind)).size() > 10);
}

static void TestFitText() {
	using namespace suble;
	TextMeasure measure{std::string(kHeader)};   // Default is Arial 40 in an 800 x 1200 script
	const std::string sentence = "The quick brown fox jumps over the lazy dog";
	FitOptions options;

	// Room enough: the line is left exactly as it is
	{
		auto fit = FitTextToArea(measure, "Default", sentence, {0, 0, 2000, 600}, options);
		CHECK(fit.outcome == FitOutcome::AlreadyFits);
		CHECK_EQ(fit.text, sentence);
		CHECK_EQ(fit.ratio, 1.0);
	}

	// Too wide but tall enough: breaks only, the font size untouched
	{
		auto fit = FitTextToArea(measure, "Default", sentence, {0, 0, 400, 600}, options);
		CHECK(fit.outcome == FitOutcome::Fitted);
		CHECK_EQ(fit.ratio, 1.0);
		CHECK(fit.text.find("\\N") != std::string::npos);
		CHECK(fit.text.find("\\fs") == std::string::npos);
		// the words are all still there, in order, and nothing else was added
		std::string plain = fit.text;
		for (size_t at = plain.find("\\N"); at != std::string::npos; at = plain.find("\\N", at + 1))
			plain.replace(at, 2, " ");
		CHECK_EQ(plain, sentence);
		// and it really does fit now
		auto box = measure.Measure("Default", fit.text);
		CHECK(box.width <= 400 && box.height <= 600);
	}

	// One line's worth of height: it has to shrink instead
	{
		auto fit = FitTextToArea(measure, "Default", sentence, {0, 0, 400, 60}, options);
		CHECK(fit.outcome == FitOutcome::Fitted);
		CHECK(fit.ratio < 1 && fit.ratio > 0.3);
		CHECK(fit.font_size >= options.min_font_size);
		CHECK(fit.text.compare(0, 4, "{\\fs") == 0);
		auto box = measure.Measure("Default", fit.text);
		CHECK(box.width <= 400 && box.height <= 60);
		// as little as the room allows: one step bigger no longer fits
		FitResult bigger = fit;
		bigger.text = "{\\fs" + std::to_string((int)(fit.font_size + 4)) + "}" + sentence;
		CHECK(measure.Measure("Default", bigger.text).width > 400);
	}

	// Once some of the text is gone, fitting gives the size back: it grows again, but never past the
	// size the style itself gives the line.
	{
		auto shrunk = FitTextToArea(measure, "Default", sentence, {0, 0, 400, 60}, options);
		CHECK(shrunk.outcome == FitOutcome::Fitted);
		const double style_size = measure.FontSize("Default");
		CHECK(shrunk.font_size < style_size);

		// the same line with most of its words deleted, still carrying the size the fit wrote
		const std::string start = shrunk.text.substr(0, shrunk.text.find('}') + 1);
		auto grown = FitTextToArea(measure, "Default", start + "Short", {0, 0, 400, 60}, options);
		CHECK(grown.outcome == FitOutcome::Fitted);
		CHECK(grown.ratio > 1);
		CHECK(grown.font_size > shrunk.font_size);
		CHECK(grown.font_size <= style_size + 0.01);
		auto box = measure.Measure("Default", grown.text);
		CHECK(box.width <= 400 && box.height <= 60);

		// a line already at the style's size is left alone, however much room it has
		auto plenty = FitTextToArea(measure, "Default", "Short", {0, 0, 4000, 4000}, options);
		CHECK(plenty.outcome == FitOutcome::AlreadyFits);
		CHECK_EQ(plenty.text, std::string("Short"));
		CHECK_EQ(plenty.ratio, 1.0);

		// and one the person made bigger than the style is not cut back to it
		auto bigger = FitTextToArea(measure, "Default", "{\\fs" + std::to_string(int(style_size * 2)) + "}Short",
		                            {0, 0, 4000, 4000}, options);
		CHECK(bigger.outcome == FitOutcome::AlreadyFits);
		CHECK_EQ(bigger.ratio, 1.0);
	}

	// No room at all for it: nothing is changed and the caller is told
	{
		auto fit = FitTextToArea(measure, "Default", sentence, {0, 0, 40, 20}, options);
		CHECK(fit.outcome == FitOutcome::TooSmall);
		CHECK_EQ(fit.text, sentence);
	}
	{
		auto fit = FitTextToArea(measure, "Default", sentence, {0, 0, 0, 0}, options);
		CHECK(fit.outcome == FitOutcome::NothingToFit);
		CHECK_EQ(fit.text, sentence);
	}
	// nothing to measure
	CHECK(FitTextToArea(measure, "Default", "", {0, 0, 400, 400}, options).outcome == FitOutcome::NothingToFit);
	CHECK(FitTextToArea(measure, "Default", "{\\b1}", {0, 0, 400, 400}, options).outcome == FitOutcome::NothingToFit);

	// The user's own breaks are kept where they are
	{
		const std::string typed = "The quick brown fox\\Njumps over the lazy dog";
		auto fit = FitTextToArea(measure, "Default", typed, {0, 0, 400, 600}, options);
		CHECK(fit.outcome == FitOutcome::AlreadyFits);
		CHECK_EQ(fit.text, typed);
	}

	// Tags are kept as they were written, and only the sizes are rewritten
	{
		auto fit = FitTextToArea(measure, "Default", "{\\b1\\c&H00FF00&}" + sentence, {0, 0, 400, 600}, options);
		CHECK(fit.outcome == FitOutcome::Fitted);
		CHECK(fit.text.find("{\\b1\\c&H00FF00&}") != std::string::npos);
	}
	{
		auto fit = FitTextToArea(measure, "Default", "{\\fs60}" + sentence, {0, 0, 400, 60}, options);
		CHECK(fit.outcome == FitOutcome::Fitted);
		CHECK(fit.text.find("{\\fs60}") == std::string::npos);
		CHECK(fit.text.compare(0, 4, "{\\fs") == 0);
	}
	// a reset would bring the style's own size back, so the scaled size follows it
	{
		auto fit = FitTextToArea(measure, "Default", "{\\fs20}small {\\r}" + sentence, {0, 0, 400, 60}, options);
		CHECK(fit.outcome == FitOutcome::Fitted);
		CHECK(fit.text.find("{\\r\\fs") != std::string::npos);
	}

	// Japanese has no spaces: it breaks between characters
	{
		const std::string japanese = "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x81\xAE\xE3\x83\x86\xE3\x82\xAD"
		                             "\xE3\x82\xB9\xE3\x83\x88\xE3\x81\xA7\xE3\x81\x99";
		auto fit = FitTextToArea(measure, "Default", japanese, {0, 0, 130, 600}, options);
		CHECK(fit.outcome == FitOutcome::Fitted);
		CHECK(fit.text.find("\\N") != std::string::npos);
		// every character is still there, in order, and no space crept in between them
		std::string plain = fit.text;
		for (size_t at = plain.find('{'); at != std::string::npos; at = plain.find('{', at))
			plain.erase(at, plain.find('}', at) - at + 1);
		for (size_t at = plain.find("\\N"); at != std::string::npos; at = plain.find("\\N", at))
			plain.erase(at, 2);
		CHECK_EQ(plain, japanese);
		CHECK(measure.Measure("Default", fit.text).width <= 130);
	}

	// \h holds words together: the break goes somewhere else
	{
		auto fit = FitTextToArea(measure, "Default", "aaa bbb Mr.\\hSmith ccc", {0, 0, 170, 600}, options);
		CHECK(fit.outcome == FitOutcome::Fitted);
		CHECK(fit.text.find("Mr.\\hSmith") != std::string::npos);
		CHECK(fit.text.find("Mr.\\N") == std::string::npos);
	}

	// A drawing shrinks with the text around it, through its own block
	{
		auto fit = FitTextToArea(measure, "Default", "word {\\p1}m 0 0 l 300 0 300 60 0 60{\\p0} word",
		                         {0, 0, 200, 90}, options);
		CHECK(fit.outcome == FitOutcome::Fitted);
		CHECK(fit.text.find("\\fscx") != std::string::npos);
		CHECK(fit.text.find("\\fscy") != std::string::npos);
		// the drawing itself is untouched, and the scale that follows it is put back
		CHECK(fit.text.find("m 0 0 l 300 0 300 60 0 60") != std::string::npos);
		CHECK(fit.text.find("\\fscx100\\fscy100") != std::string::npos);
		CHECK(measure.Measure("Default", fit.text).width <= 200);
	}
	// an existing scale is multiplied, not replaced
	{
		auto fit = FitTextToArea(measure, "Default", "{\\fscx50\\fscy50\\p1}m 0 0 l 600 0 600 600 0 600",
		                         {0, 0, 150, 150}, options);
		CHECK(fit.outcome == FitOutcome::Fitted);
		CHECK(fit.text.find("\\fscx50\\fscy50") == std::string::npos);
		CHECK(measure.Measure("Default", fit.text).width <= 150);
	}
}

static void TestFitDocument() {
	using namespace suble;
	Document doc;
	std::string err;
	CHECK(doc.OpenScript(std::string(kHeader), err));
	doc.AddPages({PageInfo{"p1.png", "pages/001.png", true, 800, 1200, 0}}, {{"pages/001.png", "X"}});

	Shape const *rect = FindShape("rectangle");
	CHECK(rect != nullptr);
	BubbleBox box{100, 100, 300, 200, rect};
	const int bubble = AddBubble(doc, *rect, 0, box);
	const int text = AddTextForBubble(doc, bubble);
	CHECK(bubble >= 0 && text > bubble);

	const std::string typed = "{\\an5\\pos(250,200)}The quick brown fox jumps over the lazy dog";
	doc.SetLineText(text, typed);

	std::vector<int> too_small;
	CHECK_EQ(FitTextLines(doc, TextLineRows(doc), FitOptions{}, "fit text", &too_small), 1);
	CHECK(too_small.empty());
	const std::string fitted = doc.Line(text)->Text.get();
	CHECK(fitted != typed);
	CHECK(fitted.find("\\N") != std::string::npos);
	// the line is still where it was put
	CHECK(fitted.find("{\\an5\\pos(250,200)}") != std::string::npos);
	// and it fits its bubble's text area
	{
		TextMeasure measure{doc.ScriptText()};
		const auto area = ReadBubble(*doc.Line(bubble))->TextArea();
		const auto size = measure.Measure(doc.Line(text)->Style, fitted);
		CHECK(size.width <= area.width && size.height <= area.height);
	}

	// one undo step for the lot, and fitting again changes nothing
	CHECK_EQ(doc.UndoDescription(), "fit text");
	CHECK_EQ(FitTextLines(doc, TextLineRows(doc), FitOptions{}, "fit text", nullptr), 0);
	doc.Undo();
	CHECK_EQ(doc.Line(text)->Text.get(), typed);

	// a bubble far too small to hold it: the line is left alone and reported
	{
		AssDialogue *line = doc.Line(bubble);
		line->Text = BubbleLineText(*rect, {100, 100, 30, 20, rect});
		doc.Commit("shrink bubble", DocumentChange::Kind::LineText, {bubble});
		too_small.clear();
		CHECK_EQ(FitTextLines(doc, TextLineRows(doc), FitOptions{}, "fit text", &too_small), 0);
		CHECK_EQ(too_small.size(), size_t(1));
		CHECK_EQ(doc.Line(text)->Text.get(), typed);
	}

	// a line without a bubble of its own is skipped, not fitted
	{
		doc.Undo();
		AssDialogue *line = doc.Line(bubble);
		line->Effect = "bubble 99";
		doc.Commit("renumber", DocumentChange::Kind::LineText, {bubble});
		too_small.clear();
		CHECK_EQ(FitTextLines(doc, TextLineRows(doc), FitOptions{}, "fit text", &too_small), 0);
		CHECK(too_small.empty());
	}
}

static void TestTextMeasure() {
	using namespace suble;

	// Only the tags that would move, hide or cut off the line are dropped
	CHECK_EQ(StripPositionTags("{\\an5\\pos(10,20)\\b1}hi"), "{\\b1}hi");
	CHECK_EQ(StripPositionTags("{\\fs30\\clip(1,2,3,4)\\fscx50}x"), "{\\fs30\\fscx50}x");
	CHECK_EQ(StripPositionTags("{\\alpha&HFF&\\1a&H80&\\c&HFF&}x"), "{\\c&HFF&}x");
	CHECK_EQ(StripPositionTags("{\\move(1,2,3,4)}x{\\q1\\i1}y"), "x{\\i1}y");
	CHECK_EQ(StripPositionTags("{\\fade(255,0,255,0,1,2,3)\\fad(10,20)\\bord2}x"), "{\\bord2}x");
	CHECK_EQ(StripPositionTags("plain text"), "plain text");
	// a name is only a tag when no letter follows it: \anchor is not \an
	CHECK_EQ(StripPositionTags("{\\alphabet}x"), "{\\alphabet}x");
	// a drawing stays whole
	CHECK_EQ(StripPositionTags("{\\p1\\pos(5,5)}m 0 0 l 9 9"), "{\\p1}m 0 0 l 9 9");

	TextMeasure measure{std::string(kHeader)};
	CHECK_EQ(measure.FontSize("Default"), 40.0);
	CHECK_EQ(measure.FontSize("No such style"), 0.0);

	const auto one = measure.Measure("Default", "Hello");
	CHECK(one.ok && !one.clipped);
	CHECK(one.width > 40 && one.width < 200);
	CHECK(one.height > 20 && one.height < 70);

	// more text is wider but no taller
	const auto more = measure.Measure("Default", "Hello world");
	CHECK(more.width > one.width * 1.5);
	CHECK(std::abs(more.height - one.height) < 2);

	// a bigger font is bigger both ways, about twice over
	const auto big = measure.Measure("Default", "{\\fs80}Hello");
	CHECK(big.width > one.width * 1.8 && big.width < one.width * 2.2);
	CHECK(big.height > one.height * 1.6);

	// a break makes two lines: the width of the wider one, the height of both
	const auto broken = measure.Measure("Default", "Hello\\NHello world");
	CHECK(std::abs(broken.width - more.width) < 2);
	CHECK(broken.height > one.height * 1.9);

	// the line's own position and alignment make no difference to its size
	const auto posed = measure.Measure("Default", "{\\an5\\pos(700,1100)}Hello");
	CHECK_EQ(posed.width, one.width);
	CHECK_EQ(posed.height, one.height);

	// nothing drawn, nothing measured
	CHECK(!measure.Measure("Default", "").ok);
	CHECK(!measure.Measure("Default", "{\\b1}").ok);

	// \fscx and \fsp count
	CHECK(measure.Measure("Default", "{\\fscx200}Hello").width > one.width * 1.8);
	CHECK(measure.Measure("Default", "{\\fsp10}Hello").width > one.width + 30);

	// a drawing is measured by its outline: 200 x 100 units, plus the style's 2-unit border
	const auto drawing = measure.Measure("Default", "{\\p1\\bord0}m 0 0 l 200 0 200 100 0 100");
	CHECK(drawing.ok);
	CHECK(std::abs(drawing.width - 200) < 0.6);
	CHECK(std::abs(drawing.height - 100) < 0.6);

	// a curve is measured where the curve goes, not where its control points are
	const auto curve = measure.Measure("Default", "{\\p1\\bord0}m 0 0 b 0 200 200 200 200 0");
	CHECK(curve.ok && curve.height > 100 && curve.height < 160);

	// an unknown style falls back to the script's first one rather than failing
	CHECK(measure.Measure("No such style", "Hello").ok);

	// a line far too long for the canvas says so instead of lying about its width
	std::string huge = "{\\fs400}";
	for (int i = 0; i < 300; ++i) huge += "wide ";
	CHECK(measure.Measure("Default", huge).clipped);
}

static void TestPageRenderer() {
	using namespace suble;
	// A 200x100 rectangle at \pos(100,100) on page 1 (slot 0 to 1 s). Script PlayRes is 800x1200.
	const std::string script = std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,{\\an7\\pos(100,100)\\bord0\\shad0\\p1}m 0 0 l 200 0 200 100 0 100\n";

	std::string err;
	Document doc;
	CHECK(doc.OpenScript(script, err));

	PageRenderer renderer;
	renderer.SetScript(doc.ScriptText());

	// A page taller than the script's PlayResY must not be stretched
	auto tall = renderer.Render({800, 3000}, 0);
	auto tall_box = BoxOfAlpha(PageRenderer::Composite(tall), 800, 3000);
	CHECK(BoxNear(tall_box, 100, 100, 200, 100, 2));

	// A page of another width: uniform scale 1.5
	auto wide = renderer.Render({1200, 2000}, 0);
	auto wide_box = BoxOfAlpha(PageRenderer::Composite(wide), 1200, 2000);
	CHECK(BoxNear(wide_box, 150, 150, 300, 150, 3));

	// The line belongs to page 1 only: page 2's slot shows nothing
	auto other = renderer.Render({800, 1200}, 1);
	CHECK(other.images.empty());

	// Same input again gives the same result (cache), and a new script replaces it
	auto again = renderer.Render({800, 3000}, 0);
	CHECK(BoxNear(BoxOfAlpha(PageRenderer::Composite(again), 800, 3000), 100, 100, 200, 100, 2));
	renderer.SetScript(std::string(kHeader));
	CHECK(renderer.Render({800, 3000}, 0).images.empty());

	// A page with no size renders nothing
	CHECK(renderer.Render({0, 0}, 0).images.empty());
}

static void TestExport() {
	using namespace suble;
	Document d;
	std::string err;
	CHECK(d.OpenScript(std::string(kHeader) +
		"Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 2,{\\an5}Second\\Nline\n"
		"Dialogue: 1,0:00:01.00,0:00:02.00,Ghost,,0,0,0,text 1,First \xC3\xA9\n", err));
#ifdef _WIN32
	const std::string nl = "\r\n";
#else
	const std::string nl = "\n";
#endif
	auto with_newlines = [&](std::string t) {
		std::string o;
		for (char c : t) { if (c == '\n') o += nl; else if (c != '\r') o += c; }
		return o;
	};
	const std::string bom = "\xEF\xBB\xBF";
	std::string out;

	// Filters and encodings
	auto filters = ExportFilters();
	CHECK_EQ(filters.size(), (size_t)2);
	CHECK(filters[1].name == "Fix Styles" && filters[1].available && filters[1].priority == -5000);
	CHECK(!filters[0].available);
	auto encodings = ExportEncodings();
	CHECK(std::find(encodings.begin(), encodings.end(), std::string(kDefaultExportEncoding)) != encodings.end());

	// ASS without filters = the script text, UTF-8 BOM
	CHECK(ExportBytes(d, ExportFormat::Ass, {}, kDefaultExportEncoding, out, err));
	CHECK_EQ(out, bom + with_newlines(d.ScriptText()));
	CHECK(out.find("Ghost") != std::string::npos);

	// Fix Styles replaces the unknown style; the document itself is not changed
	CHECK(ExportBytes(d, ExportFormat::Ass, {"Fix Styles"}, kDefaultExportEncoding, out, err));
	CHECK(out.find("Ghost") == std::string::npos);
	CHECK(out.find(",Default,,0,0,0,text 1,First") != std::string::npos);
	CHECK(d.ScriptText().find("Ghost") != std::string::npos);
	CHECK(!d.IsModified());

	// TXT: bubble text only, no filters
	CHECK(ExportBytes(d, ExportFormat::Txt, {"Fix Styles"}, kDefaultExportEncoding, out, err));
	CHECK_EQ(out, bom + with_newlines(ExportText(d.Ass())));
	CHECK_EQ(out, bom + with_newlines("First \xC3\xA9\n\nSecond line\n"));

	// Another encoding: Latin-1 has no BOM, the accent is one byte
	bool latin = false;
	for (auto const& e : encodings) if (e == "Western European (Windows-1252)") latin = true;
	if (latin) {
		CHECK(ExportBytes(d, ExportFormat::Txt, {}, "Western European (Windows-1252)", out, err));
		CHECK_EQ(out, with_newlines("First \xE9\n\nSecond line\n"));
	}
	// UTF-16LE: BOM converted (FF FE), text two bytes per character
	CHECK(ExportBytes(d, ExportFormat::Txt, {}, "Unicode (UTF-16LE)", out, err));
	CHECK(out.size() > 4 && (unsigned char)out[0] == 0xFF && (unsigned char)out[1] == 0xFE);
	CHECK_EQ(out.size() % 2, (size_t)0);
}

static std::string Texts(suble::Document const& d) {
	std::string out;
	for (int i = 0; i < d.LineCount(); ++i) { if (i) out += "|"; out += d.Line(i)->Text.get(); }
	return out;
}

static void TestLineOps() {
	using namespace suble;
	std::string err;
	auto fresh = [&](Document &d) {
		CHECK(d.OpenScript(std::string(kHeader) +
			"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,e1,A\n"
			"Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,e2,B\n"
			"Dialogue: 0,0:00:02.00,0:00:03.00,Default,,0,0,0,e3,C\n"
			"Dialogue: 0,0:00:03.00,0:00:04.00,Default,,0,0,0,e4,D\n", err));
	};
	Document d;
	fresh(d);

	// Copy: the selected lines in file order, CRLF, ASS text
	d.SetSelection({2, 0}, 2);
	std::string clip = CopyLines(d);
	CHECK_EQ(clip, d.Line(0)->GetEntryData() + "\r\n" + d.Line(2)->GetEntryData());
	CHECK_EQ(CopyLines(Document()), std::string());

	// Cut: same text, lines gone, one undo step
	std::string cut = CutLines(d);
	CHECK_EQ(cut, clip);
	CHECK_EQ(Texts(d), std::string("B|D"));
	d.Undo();
	CHECK_EQ(Texts(d), std::string("A|B|C|D"));

	// Paste: before the active line, pasted lines selected, first active
	d.SetSelection({1}, 1);
	CHECK(PasteLines(d, clip));
	CHECK_EQ(Texts(d), std::string("A|A|C|B|C|D"));
	CHECK_EQ(d.ActiveRow(), 1);
	CHECK(d.Selection().size() == 2);
	d.Undo();
	// plain text becomes a line with only that text, on the page (slot) of the active line
	d.SetSelection({1}, 1);
	CHECK(PasteLines(d, "plain one\nplain two"));
	CHECK_EQ(Texts(d), std::string("A|plain one|plain two|B|C|D"));
	CHECK_EQ(int(d.Line(1)->Start), int(d.Line(3)->Start));
	CHECK(!PasteLines(d, ""));
	d.Undo();

	// Dialogue-only paste (text box): plain text is refused
	CHECK(!PasteDialogueLines(d, "plain"));
	CHECK(PasteDialogueLines(d, clip));
	CHECK_EQ(d.LineCount(), 6);
	d.Undo();

	// Paste over: one selected line pastes downwards from the active line, fields as chosen
	PasteOverFields text{};
	text[kText] = true;
	d.SetSelection({1}, 1);
	CHECK(PasteOver(d, "x\ny", text));
	CHECK_EQ(Texts(d), std::string("A|x|y|D"));
	CHECK_EQ(d.Line(1)->Style.get(), std::string("Default"));
	d.Undo();
	// several selected: over the selection (ASS lines bring their fields)
	d.SetSelection({0, 3}, 0);
	PasteOverFields style{};
	style[kLayer] = true;
	d.Edit(); d.Line(2)->Layer = 7; d.Commit("layer", DocumentChange::Kind::Everything);
	CHECK(PasteOver(d, d.Line(2)->GetEntryData() + "\r\n" + d.Line(1)->GetEntryData() + "\r\nignored", style));
	CHECK_EQ(d.Line(0)->Layer, 7);
	CHECK_EQ(d.Line(3)->Layer, 0);
	CHECK_EQ(d.Line(0)->Text.get(), std::string("A"));
	d.Undo(); d.Undo();
	// the page field: the page of the pasted line's slot (needs pages in the project)
	{
		Document p;
		CHECK(p.OpenScript(std::string(kHeader) +
			"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,e1,A\n"
			"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,e2,B\n", err));
		std::vector<PageInfo> pages(2);
		pages[0].width = 100; pages[0].height = 100; pages[1].width = 100; pages[1].height = 100;
		p.AddPages(pages, {});
		p.SetLinePage(1, 1);
		p.Commit("page", DocumentChange::Kind::Everything);
		CHECK(p.PageOfLine(0).value_or(9) == 0 && p.PageOfLine(1).value_or(9) == 1);
		PasteOverFields page{};
		page[kPage] = true;
		p.SetSelection({0}, 0);
		CHECK(PasteOver(p, p.Line(1)->GetEntryData(), page));
		CHECK(p.PageOfLine(0).value_or(9) == 1);
		CHECK_EQ(p.Line(0)->Text.get(), std::string("A"));
	}

	// Duplicate: contiguous blocks are copied after the block
	d.SetSelection({0, 1, 3}, 0);
	CHECK(DuplicateLines(d));
	CHECK_EQ(Texts(d), std::string("A|B|A|B|C|D|D"));
	CHECK(d.Selection().size() == 3);
	CHECK_EQ(d.ActiveRow(), 2);
	d.Undo();

	// Join concatenate: first line gets the texts with spaces and the latest end
	d.SetSelection({1, 2}, 1);
	CHECK(JoinConcatenate(d));
	CHECK_EQ(Texts(d), std::string("A|B C|D"));
	CHECK_EQ(int(d.Line(1)->End), 3000);
	d.Undo();
	d.SetSelection({1}, 1);
	CHECK(!JoinConcatenate(d));

	// Swap: exactly two lines trade places, selection and active line stay
	d.SetSelection({0, 3}, 3);
	CHECK(SwapLines(d));
	CHECK_EQ(Texts(d), std::string("D|B|C|A"));
	CHECK_EQ(d.ActiveRow(), 0);
	d.Undo();
	d.SetSelection({0, 1, 2}, 0);
	CHECK(!SwapLines(d));
}

static std::string StyleNames(suble::Document const& d) {
	std::string out;
	for (auto const& s : d.Ass().Styles) { if (!out.empty()) out += "|"; out += s.name; }
	return out;
}

static void TestStyles() {
	using namespace suble;
	std::string err;
	Document d;
	CHECK(d.OpenScript(std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,A{\\rAlt}b\n"
		"Dialogue: 0,0:00:01.00,0:00:02.00,Alt,,0,0,0,,B\n", err));
	CHECK(StyleIsUsed(d, "Default"));
	CHECK(StyleIsUsed(d, "Alt"));          // used by a line and by an \r tag
	CHECK(!StyleIsUsed(d, "Other"));

	// a new style: appended, one undo step "style change"
	AssStyle s1;
	s1.name = "Alt";
	CHECK(ApplyStyle(d, "", s1, false) == StyleApply::Ok);
	CHECK_EQ(StyleNames(d), std::string("Default|Alt"));
	CHECK_EQ(d.UndoDescription(), std::string("style change"));
	// the same name (any case) is a conflict and changes nothing
	AssStyle dup;
	dup.name = "alt";
	CHECK(ApplyStyle(d, "", dup, false) == StyleApply::NameConflict);
	CHECK(ApplyStyle(d, "Default", dup, false) == StyleApply::NameConflict);
	CHECK_EQ(StyleNames(d), std::string("Default|Alt"));

	// rename without touching the uses
	AssStyle renamed = *d.Edit().GetStyle("Alt");
	renamed.name = "Other";
	renamed.fontsize = 55;
	CHECK(ApplyStyle(d, "Alt", renamed, false) == StyleApply::Ok);
	CHECK_EQ(StyleNames(d), std::string("Default|Other"));
	CHECK(StyleIsUsed(d, "Alt"));
	d.Undo();
	CHECK_EQ(StyleNames(d), std::string("Default|Alt"));
	// rename with the uses: line styles and \r tags
	CHECK(ApplyStyle(d, "Alt", renamed, true) == StyleApply::Ok);
	CHECK(!StyleIsUsed(d, "Alt"));
	CHECK(StyleIsUsed(d, "Other"));
	CHECK_EQ(d.Line(1)->Style.get(), std::string("Other"));
	CHECK(d.Line(0)->Text.get().find("{\\rOther}") != std::string::npos);
	d.Undo();
	CHECK_EQ(d.Line(1)->Style.get(), std::string("Alt"));
	CHECK(d.Line(0)->Text.get().find("{\\rAlt}") != std::string::npos);

	// move, delete, put
	AssStyle third;
	third.name = "Beta";
	CHECK(ApplyStyle(d, "", third, false) == StyleApply::Ok);
	ReorderStyles(d, {"Beta", "Default", "Alt"});
	CHECK_EQ(StyleNames(d), std::string("Beta|Default|Alt"));
	CHECK_EQ(d.UndoDescription(), std::string("style move"));
	d.Undo();
	CHECK_EQ(StyleNames(d), std::string("Default|Alt|Beta"));
	DeleteStyles(d, {"Alt", "Beta"});
	CHECK_EQ(StyleNames(d), std::string("Default"));
	CHECK_EQ(d.UndoDescription(), std::string("style delete"));
	d.Undo();
	CHECK_EQ(StyleNames(d), std::string("Default|Alt|Beta"));
	{
		AssFile &ass = d.Edit();
		AssStyle over;
		over.name = "ALT";
		over.fontsize = 77;
		PutStyle(ass, over);
		AssStyle fresh;
		fresh.name = "Fresh";
		PutStyle(ass, fresh);
		d.Commit("style copy", DocumentChange::Kind::Styles);
	}
	CHECK_EQ(StyleNames(d), std::string("Default|ALT|Beta|Fresh"));   // the existing style takes the new name too
	CHECK(d.Edit().GetStyle("alt")->fontsize == 77);

	// read the styles of a script and of a project
	auto styles = StylesOfFile(d.ScriptText(), false, err);
	CHECK(styles.size() == 4);
	auto bytes = d.SaveProject(err);
	CHECK(bytes.has_value());
	auto from_project = StylesOfFile(*bytes, true, err);
	CHECK(from_project.size() == 4);
	CHECK(StylesOfFile("not a script", false, err).empty());
}

static void TestAttachments() {
	using namespace suble;
	// Aegisub's rules for a name that may be written to disk
	CHECK(IsSafeAttachmentFilename("font.ttf"));
	CHECK(!IsSafeAttachmentFilename(""));
	CHECK(!IsSafeAttachmentFilename("."));
	CHECK(!IsSafeAttachmentFilename(".."));
	CHECK(!IsSafeAttachmentFilename("../escape.ttf"));
	CHECK(!IsSafeAttachmentFilename("dir/font.ttf"));
	CHECK(!IsSafeAttachmentFilename("dir\\font.ttf"));
	CHECK(!IsSafeAttachmentFilename(std::string("bell\x07.ttf")));

	CHECK_EQ(PrettySize(512), std::string("512 B"));
	CHECK_EQ(PrettySize(2048), std::string("2.00 kB"));

	std::string err;
	Document d;
	CHECK(d.OpenScript(std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,A\n", err));
	CHECK(Attachments(d.Ass()).empty());

	// attach a file, read it back and extract it again
	const agi::fs::path dir((std::filesystem::temp_directory_path() / "suble-attach-test").string());
	std::filesystem::remove_all(dir);
	std::filesystem::create_directories(dir);
	const agi::fs::path source((dir / "picture.bmp").string());
	{
		std::ofstream out(source, std::ios::binary);
		out << "BM" << std::string(100, 'x');
	}
	AttachFiles(d, {source}, false);
	auto list = Attachments(d.Ass());
	CHECK(list.size() == 1);
	CHECK_EQ(list[0].name, std::string("picture.bmp"));
	CHECK(list[0].size > 0);   // the size as the script holds it, which is not the size on disk
	CHECK_EQ(list[0].group, std::string("[Graphics]"));
	CHECK_EQ(d.UndoDescription(), std::string("attach graphics file"));
	CHECK(d.ScriptText().find("[Graphics]") != std::string::npos);

	const agi::fs::path out_path((dir / "copy.bmp").string());
	CHECK(ExtractAttachment(d.Ass(), 0, out_path));
	CHECK(std::filesystem::file_size(out_path) == 102);
	CHECK_EQ(AttachmentDestination(d.Ass(), 0, dir).filename().string(), std::string("picture.bmp"));

	// fonts go in the other group
	const agi::fs::path font((dir / "face.ttf").string());
	{
		std::ofstream out(font, std::ios::binary);
		out << std::string(50, 'f');
	}
	AttachFiles(d, {font}, true);
	CHECK(Attachments(d.Ass()).size() == 2);
	CHECK_EQ(Attachments(d.Ass())[1].group, std::string("[Fonts]"));
	CHECK_EQ(d.UndoDescription(), std::string("attach font file"));

	DeleteAttachments(d, {0});
	list = Attachments(d.Ass());
	CHECK(list.size() == 1);
	CHECK_EQ(list[0].name, std::string("face_0.ttf"));   // fonts keep the SSA name mangling
	CHECK_EQ(d.UndoDescription(), std::string("remove attachment"));
	d.Undo();
	CHECK(Attachments(d.Ass()).size() == 2);
	std::filesystem::remove_all(dir);
}

static void TestCharset() {
	using namespace suble;
	auto encodings = Encodings();
	CHECK(!encodings.empty());
	CHECK(std::find(encodings.begin(), encodings.end(), std::string("Unicode (UTF-8)")) != encodings.end());

	std::string out, err;
	// "ábc" in Latin-1 becomes the same text in UTF-8
	const std::string latin1 = "\xE1" "bc";
	CHECK(ToUtf8(latin1, "Western (ISO-8859-1)", out, err));
	CHECK_EQ(out, std::string("\xC3\xA1" "bc"));
	CHECK(ToUtf8("plain", "Unicode (UTF-8)", out, err));
	CHECK_EQ(out, std::string("plain"));
	CHECK(!ToUtf8("x", "Not A Charset", out, err));
	CHECK(!err.empty());
}

static void TestFontCollect() {
	using namespace suble;
	std::string err;
	Document d;
	CHECK(d.OpenScript(std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,Hello\n", err));
	std::string log;
	auto result = CollectFonts(d.Ass(), FontCollectMode::CheckOnly, {},
	                           [&](std::string const& text, int) { log += text; });
	// the font of the Default style is looked for, whether or not this machine has it
	CHECK(log.find("Parsing file") != std::string::npos);
	CHECK(log.find("Searching for font files") != std::string::npos);
	CHECK(log.find("Arial") != std::string::npos);
	(void)result;
}

static void TestTagEdit() {
	using namespace suble;
	// Aegisub normalize_pos: a position in the text with tags, as a position in the plain text
	CHECK_EQ(NormalizePos("{\\b1}Hello", 5), 0);
	CHECK_EQ(NormalizePos("{\\b1}Hello", 7), 2);
	CHECK_EQ(NormalizePos("Hello", 3), 3);

	std::string err;
	Document d;
	CHECK(d.OpenScript(std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,Hello world\n", err));
	d.SetSelection({0}, 0);

	// bold comes from the style (off here), so the first toggle sets it on at the cursor
	int shift = ToggleOverrideTag(d, &AssStyle::bold, "\\b", "toggle bold", 0, 0);
	CHECK_EQ(shift, 5);
	CHECK_EQ(d.Line(0)->Text.get(), std::string("{\\b1}Hello world"));
	CHECK_EQ(d.UndoDescription(), std::string("toggle bold"));

	// the second toggle reads the tag it just wrote and turns it off, in the same block
	CHECK_EQ(ToggleOverrideTag(d, &AssStyle::bold, "\\b", "toggle bold", 5, 5), 0);
	CHECK_EQ(d.Line(0)->Text.get(), std::string("{\\b0}Hello world"));

	// a tag over a selection closes it again at the far end
	d.Undo();
	d.Undo();
	CHECK_EQ(d.Line(0)->Text.get(), std::string("Hello world"));
	ToggleOverrideTag(d, &AssStyle::italic, "\\i", "toggle italic", 0, 5);
	CHECK_EQ(d.Line(0)->Text.get(), std::string("{\\i1}Hello{\\i0} world"));

	// ParsedLine reads back what the tags say at a block
	ParsedLine parsed(d.Line(0));
	CHECK_EQ(parsed.GetBool(parsed.BlockAtPos(1), false, "\\i"), true);
	CHECK_EQ(parsed.GetInt(parsed.BlockAtPos(1), 40, "\\fs"), 40);   // not set, so the style's size stands
}

static void TestBubbleShapes() {
	using namespace suble;
	CHECK_EQ(Shapes().size(), size_t(9));
	for (auto const &shape : Shapes()) {
		// every shape is drawn in the same 100 x 100 box, so \fscx and \fscy are the bubble's size
		CHECK(!shape.drawing.empty());
		CHECK(shape.drawing.substr(0, 2) == "m ");
		CHECK(!shape.text_areas.empty());
		for (auto const &area : shape.text_areas) {
			CHECK(area.width > 0 && area.height > 0);
			CHECK(area.x >= 0 && area.y >= 0);
			CHECK(area.x + area.width <= 100);
			CHECK(area.y + area.height <= 100);
		}
		CHECK(FindShape(shape.id) == &shape);
		CHECK(FindShapeByDrawing(shape.drawing) == &shape);
	}
	CHECK(FindShape("no such shape") == nullptr);

	// The rectangle turned a quarter turn is the same box with the room swapped round, and the pair
	// of joined boxes is 1.7 rectangles wide and 1.1 tall, as the owner asked.
	Shape const *plain = FindShape("rectangle");
	Shape const *turned = FindShape("rectangle90");
	Shape const *joined = FindShape("connected");
	CHECK(plain && turned && joined);
	CHECK_EQ(plain->width_scale, 1.0);
	CHECK_EQ(plain->height_scale, 1.0);
	CHECK(std::abs(turned->width_scale - 2.0 / 3) < 1e-9);
	CHECK(std::abs(turned->height_scale - 3.0 / 2) < 1e-9);
	// the pair is stacked, so its room is the rectangle's turned round as well: 1.4 boxes across and
	// 1.7 down, each box being a rectangle on its side
	CHECK(std::abs(joined->width_scale - 1.4 * 2 / 3.0) < 1e-9);
	CHECK(std::abs(joined->height_scale - 1.7 * 3 / 2.0) < 1e-9);
	const BubbleBox flat = DefaultBubbleBox(800, 1200, plain);
	const BubbleBox tall = DefaultBubbleBox(800, 1200, turned);
	const BubbleBox pair = DefaultBubbleBox(800, 1200, joined);
	// turned a quarter turn: as tall as the plain one is wide, and as wide as it is tall
	CHECK(std::abs(tall.height - flat.width) < 1e-9);
	CHECK(std::abs(tall.width - flat.height) < 1e-9);
	// 1.4 turned boxes across and 1.7 down, measured against the plain rectangle
	CHECK(std::abs(pair.width - flat.height * 1.4) < 1e-9);
	CHECK(std::abs(pair.height - flat.width * 1.7) < 1e-9);
	// each of the two is a rectangle on its side, stepped sideways by four tenths of one and
	// overlapping three tenths down
	CHECK(std::abs(pair.width * 71.5 / 100 - tall.width) < 0.5);
	CHECK(std::abs(pair.height * 58.8 / 100 - tall.height) < 0.5);

	// a bubble line carries the shape at the size asked for, from its top-left corner
	Shape const *oval = FindShape("oval");
	CHECK(oval != nullptr);
	BubbleBox box{30, 50, 200, 120, oval};
	const std::string text = BubbleLineText(*oval, box);
	CHECK(text.find("\\an7") != std::string::npos);
	CHECK(text.find("\\pos(30,50)") != std::string::npos);
	CHECK(text.find("\\fscx200\\fscy120") != std::string::npos);
	CHECK(text.find("\\c&HFFFFFF&\\3c&H000000&") != std::string::npos);
	CHECK(text.find("\\p1}") != std::string::npos);
	CHECK(text.find(std::string(oval->drawing)) != std::string::npos);

	// the text area scales with the bubble, and the text line sits in the middle of it
	const ShapeRect area = box.TextArea();
	CHECK_EQ(area.x, 30 + 14.6 * 2);
	CHECK_EQ(area.width, 70.8 * 2);
	// the oval's text area is 70.8 wide in the box, so its middle is 30 + (14.6 + 35.4) * 2 across
	CHECK_EQ(BubbleTextLineText(box), std::string("{\\an5\\pos(130,110)}"));

	// reading a bubble line back gives the same box
	std::string err;
	Document doc;
	CHECK(doc.OpenScript(std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 1," + text + "\n" +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,text 1,{\\an5\\pos(100,100)}Hi\n" +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,plain line\n", err));
	auto read = ReadBubble(*doc.Line(0));
	CHECK(read.has_value());
	CHECK_EQ(read->x, 30.0);
	CHECK_EQ(read->y, 50.0);
	CHECK_EQ(read->width, 200.0);
	CHECK_EQ(read->height, 120.0);
	CHECK(read->shape == oval);
	CHECK(!ReadBubble(*doc.Line(2)).has_value());   // no drawing, no bubble

	// a line with a drawing Suble did not make still has a box: all of it is text area
	Document other;
	CHECK(other.OpenScript(std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,{\\pos(5,7)\\p1}m 0 0 l 50 0 l 50 50\n", err));
	auto odd = ReadBubble(*other.Line(0));
	CHECK(odd.has_value());
	CHECK(odd->shape == nullptr);
	CHECK_EQ(odd->TextArea().width, 100.0);

	// moving a line moves its \pos, and the partner line is found by its serial
	CHECK(MoveLine(*doc.Line(0), 10, -20));
	CHECK_EQ(ReadBubble(*doc.Line(0))->x, 40.0);
	CHECK_EQ(ReadBubble(*doc.Line(0))->y, 30.0);
	CHECK(!MoveLine(*doc.Line(2), 10, 10));   // no \pos to move
	CHECK_EQ(RowsOfSerial(doc.Ass(), Serial{SerialKind::Text, 1}).size(), size_t(1));
	CHECK_EQ(RowsOfSerial(doc.Ass(), Serial{SerialKind::Text, 1})[0], 1);
	CHECK(RowsOfSerial(doc.Ass(), Serial{SerialKind::Bubble, 9}).empty());

	// adding a bubble puts it after the last line of its page and selects it, in one undo step
	Document add;
	CHECK(add.OpenScript(std::string(kHeader) +
		"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,first page line\n", err));
	const int bubble_row = AddBubble(add, *oval, 0, BubbleBox{10, 20, 150, 90, oval});
	CHECK_EQ(bubble_row, 1);
	CHECK_EQ(add.ActiveRow(), 1);
	CHECK_EQ(add.Line(1)->Effect.get(), std::string("bubble 1"));
	CHECK_EQ(add.Line(1)->Layer, 0);
	CHECK_EQ(add.UndoDescription(), std::string("add bubble"));
	CHECK(ReadBubble(*add.Line(1)).has_value());

	// its text line goes right after it, one layer up, in the middle of the text area
	const int text_row = AddTextForBubble(add, bubble_row);
	CHECK_EQ(text_row, 2);
	CHECK_EQ(add.ActiveRow(), 2);
	CHECK_EQ(add.Line(2)->Effect.get(), std::string("text 1"));
	CHECK_EQ(add.Line(2)->Layer, 1);
	CHECK_EQ(add.Line(2)->Text.get(), BubbleTextLineText(*ReadBubble(*add.Line(1))));
	CHECK_EQ(add.UndoDescription(), std::string("add text for bubble"));

	// asking again picks the line that is already there instead of adding another
	add.SetSelection({0}, 0);
	CHECK_EQ(AddTextForBubble(add, bubble_row), 2);
	CHECK_EQ(add.ActiveRow(), 2);
	CHECK_EQ(add.LineCount(), 3);
	CHECK_EQ(AddTextForBubble(add, 0), -1);   // not a bubble

	// the next bubble takes the next number, and deleting one in the middle leaves its number behind
	const int second = AddBubble(add, *FindShape("rectangle"), 0, BubbleBox{0, 0, 100, 100});
	CHECK_EQ(add.Line(second)->Effect.get(), std::string("bubble 2"));
	const int third = AddBubble(add, *FindShape("rectangle"), 0, BubbleBox{0, 0, 100, 100});
	CHECK_EQ(add.Line(third)->Effect.get(), std::string("bubble 3"));
	add.DeleteLines({second});
	CHECK_EQ(NextSerial(add.Ass()), 4);   // the gap at 2 stays a gap

	// undo takes the bubble and its text line away again
	{
		Document u;
		CHECK(u.OpenScript(std::string(kHeader) +
			"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,one line\n", err));
		const int row = AddBubble(u, *oval, 0, BubbleBox{10, 20, 150, 90, oval});
		AddTextForBubble(u, row);
		CHECK_EQ(u.LineCount(), 3);
		u.Undo();
		CHECK_EQ(u.LineCount(), 2);
		u.Undo();
		CHECK_EQ(u.LineCount(), 1);
		u.Redo();
		CHECK_EQ(u.LineCount(), 2);
	}

	// the tags are written in the script's own coordinates, which a page pixel converts into
	{
		Document p;
		CHECK(p.OpenScript(std::string(kHeader), err));   // the header says PlayResX 800
		CHECK_EQ(ScriptUnitsPerPixel(p.Ass(), 400), 2.0);
		CHECK_EQ(ScriptPage(p.Ass(), 400, 600).width, 800.0);
		CHECK_EQ(ScriptPage(p.Ass(), 400, 600).height, 1200.0);
	}

	// a new bubble is a quarter of the page wide, three to two, in the middle of the page
	const BubbleBox fresh = DefaultBubbleBox(800, 1200);
	CHECK_EQ(fresh.width, 200.0);
	CHECK_EQ(fresh.height, 400.0 / 3);
	CHECK_EQ(fresh.x, 300.0);
}


// The quad maths of the perspective tool, ported from arch1t3cht's fork.
static void TestPerspective() {
	using namespace suble;
	auto near = [](Vector2D a, Vector2D b, float eps = 0.05f) {
		return std::abs(a.X() - b.X()) < eps && std::abs(a.Y() - b.Y()) < eps;
	};

	// A quad's own coordinates: the corners are the unit square, and the two directions undo each
	// other even where the perspective is strong.
	std::vector<Vector2D> quad({Vector2D(100, 100), Vector2D(500, 160),
	                            Vector2D(460, 400), Vector2D(140, 330)});
	CHECK(near(XYToUV(quad, quad[0]), Vector2D(0, 0)));
	CHECK(near(XYToUV(quad, quad[1]), Vector2D(1, 0)));
	CHECK(near(XYToUV(quad, quad[2]), Vector2D(1, 1)));
	CHECK(near(XYToUV(quad, quad[3]), Vector2D(0, 1)));
	for (Vector2D uv : {Vector2D(0.25f, 0.75f), Vector2D(0.5f, 0.5f), Vector2D(0.9f, 0.1f)})
		CHECK(near(XYToUV(quad, UVToXY(quad, uv)), uv, 0.002f));

	// The midpoint is where the diagonals cross, which for a rectangle is its centre.
	CHECK(near(QuadMidpoint(MakeRect(Vector2D(10, 20), Vector2D(110, 220))), Vector2D(60, 120)));

	// A line with no perspective: its quad is the text box where \pos puts it, and reading the quad
	// back gives no rotation and the scale it started with.
	LineGeometry flat;
	flat.pos = Vector2D(400, 300);
	flat.org = Vector2D(400, 300);
	flat.align = 5;   // centred both ways
	flat.bbox = {Vector2D(0, 0), Vector2D(200, 50)};
	std::vector<Vector2D> box = QuadFromText(flat);
	CHECK(near(box[0], Vector2D(300, 275)));
	CHECK(near(box[2], Vector2D(500, 325)));
	LineGeometry read = flat;
	CHECK(TextFromQuad(box, read, OrgMode::Center));
	CHECK(std::abs(read.angle_x) < 0.01 && std::abs(read.angle_y) < 0.01 && std::abs(read.angle_z) < 0.01);
	CHECK(std::abs(read.fsc.X() - 100) < 0.05 && std::abs(read.fsc.Y() - 100) < 0.05);
	CHECK(std::abs(read.fax) < 0.001);
	CHECK(near(read.pos, flat.pos, 0.1f));

	// A turned line and back again: the tags the quad gives are the tags that draw that quad.
	LineGeometry turned = flat;
	turned.angle_x = 25;
	turned.angle_y = -14;
	turned.angle_z = 8;
	turned.fsc = Vector2D(120, 80);
	std::vector<Vector2D> turned_quad = QuadFromText(turned);
	LineGeometry back = flat;
	CHECK(TextFromQuad(turned_quad, back, OrgMode::Center));
	CHECK(std::abs(back.angle_x - 25) < 0.05);
	CHECK(std::abs(back.angle_y + 14) < 0.05);
	CHECK(std::abs(back.angle_z - 8) < 0.05);
	CHECK(std::abs(back.fsc.X() - 120) < 0.1 && std::abs(back.fsc.Y() - 80) < 0.1);
	std::vector<Vector2D> again = QuadFromText(back);
	for (int i = 0; i < 4; ++i) CHECK(near(again[i], turned_quad[i], 0.2f));

	// \org modes: Center puts it in the middle of the quad, Keep leaves it where it was, and No \fax
	// finds a point that takes the shear out.
	LineGeometry centred = flat;
	CHECK(TextFromQuad(turned_quad, centred, OrgMode::Center));
	CHECK(near(centred.org, QuadMidpoint(turned_quad), 0.1f));
	LineGeometry kept = flat;
	kept.org = Vector2D(123, 456);
	CHECK(TextFromQuad(turned_quad, kept, OrgMode::Keep));
	CHECK(near(kept.org, Vector2D(123, 456)));
	LineGeometry nofax = flat;
	CHECK(TextFromQuad(turned_quad, nofax, OrgMode::NoFax));
	CHECK(std::abs(nofax.fax) < 0.001);
	std::vector<Vector2D> nofax_quad = QuadFromText(nofax);
	for (int i = 0; i < 4; ++i) CHECK(near(nofax_quad[i], turned_quad[i], 0.3f));

	// The border and the shadow follow the scale, so they stay the same size on the page.
	LineGeometry edged = flat;
	edged.bord = Vector2D(4, 4);
	edged.shad = Vector2D(2, 2);
	CHECK(TextFromQuad(QuadFromText(turned), edged, OrgMode::Center));
	CHECK(std::abs(edged.bord.X() - 4 * 1.2f) < 0.05 && std::abs(edged.bord.Y() - 4 * 0.8f) < 0.05);
	CHECK(std::abs(edged.shad.X() - 2 * 1.2f) < 0.05 && std::abs(edged.shad.Y() - 2 * 0.8f) < 0.05);

	// A quad folded over on itself gives numbers that are not numbers at all, and is refused.
	LineGeometry broken = flat;
	CHECK(!TextFromQuad(std::vector<Vector2D>({Vector2D(0, 0), Vector2D(0, 0),
	                                           Vector2D(0, 0), Vector2D(0, 0)}), broken, OrgMode::Center));
}


// Finding and replacing, as Aegisub does it (search_replace_engine.cpp).
static void TestSearchReplace() {
	using namespace suble;
	auto load = [](Document &doc) {
		std::string error;
		CHECK(doc.OpenScript(std::string(kHeader) +
			"Dialogue: 0,0:00:00.00,0:00:01.00,Default,Rua,0,0,0,,The {\\b1}first{\\b0} line\n"
			"Dialogue: 0,0:00:00.00,0:00:01.00,Second,,0,0,0,note,the second LINE\n"
			"Comment: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,a commented line\n"
			"Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,nothing here\n", error));
	};

	// Matching one line at a time, which is what Select Lines asks for
	{
		Document doc;
		load(doc);
		SearchReplaceSettings settings;
		settings.find = "line";
		CHECK(Matches(*doc.Line(0), settings));     // not case sensitive by default
		CHECK(Matches(*doc.Line(1), settings));
		settings.match_case = true;
		CHECK(Matches(*doc.Line(0), settings));
		CHECK(!Matches(*doc.Line(1), settings));    // that one says LINE
		settings.match_case = false;
		settings.exact_match = true;
		CHECK(!Matches(*doc.Line(0), settings));
		settings.find = "nothing here";
		CHECK(Matches(*doc.Line(3), settings));
		settings.exact_match = false;

		// other fields
		settings.field = SearchReplaceSettings::Field::Style;
		settings.find = "Second";
		CHECK(!Matches(*doc.Line(0), settings) && Matches(*doc.Line(1), settings));
		settings.field = SearchReplaceSettings::Field::Actor;
		settings.find = "Rua";
		CHECK(Matches(*doc.Line(0), settings) && !Matches(*doc.Line(1), settings));
		settings.field = SearchReplaceSettings::Field::Effect;
		settings.find = "note";
		CHECK(!Matches(*doc.Line(0), settings) && Matches(*doc.Line(1), settings));

		// the tags are skipped when asked, so a word broken by one is still found
		settings.field = SearchReplaceSettings::Field::Text;
		settings.find = "first line";
		CHECK(!Matches(*doc.Line(0), settings));
		settings.skip_tags = true;
		CHECK(Matches(*doc.Line(0), settings));
		settings.skip_tags = false;

		// and regular expressions
		settings.use_regex = true;
		settings.find = "s.cond";
		CHECK(Matches(*doc.Line(1), settings));
	}

	// Find next walks the file from the caret and comes round to where it started
	{
		Document doc;
		load(doc);
		doc.SetSelection({0}, 0);
		SearchReplaceSettings settings;
		settings.find = "line";
		SearchReplaceEngine engine;
		CHECK(!engine.Configured());
		engine.Configure(settings);
		CHECK(engine.Configured());

		SearchReplaceEngine::Caret caret;
		CHECK(engine.FindNext(doc, caret));
		CHECK_EQ(doc.ActiveRow(), 0);                     // the first line's own "line"
		CHECK_EQ(doc.Line(0)->Text.get().substr(caret.start, caret.end - caret.start), std::string("line"));
		CHECK(engine.FindNext(doc, caret));
		CHECK_EQ(doc.ActiveRow(), 1);
		CHECK(engine.FindNext(doc, caret));
		CHECK_EQ(doc.ActiveRow(), 2);                     // the commented line counts unless told not to
		CHECK(engine.FindNext(doc, caret));
		CHECK_EQ(doc.ActiveRow(), 0);                     // round again

		// nothing in the file matches
		settings.find = "elephant";
		engine.Configure(settings);
		caret = {};
		CHECK(!engine.FindNext(doc, caret));

		// commented lines left out
		settings.find = "line";
		settings.ignore_comments = true;
		engine.Configure(settings);
		doc.SetSelection({1}, 1);
		caret = {};
		CHECK(engine.FindNext(doc, caret));
		CHECK_EQ(doc.ActiveRow(), 1);
		CHECK(engine.FindNext(doc, caret));
		CHECK_EQ(doc.ActiveRow(), 0);                     // skipped the comment
	}

	// Replace next replaces the match the caret is on, then moves on
	{
		Document doc;
		load(doc);
		doc.SetSelection({0}, 0);
		SearchReplaceSettings settings;
		settings.find = "line";
		settings.replace_with = "row";
		SearchReplaceEngine engine;
		engine.Configure(settings);

		SearchReplaceEngine::Caret caret;
		CHECK(engine.FindNext(doc, caret));               // puts the caret on the first match
		CHECK(engine.ReplaceNext(doc, caret));
		CHECK(doc.Line(0)->Text.get().find("row") != std::string::npos);
		CHECK(doc.Line(0)->Text.get().find("line") == std::string::npos);
		CHECK_EQ(doc.UndoDescription(), std::string("replace"));
	}

	// Replace all, over the file or over what is selected
	{
		Document doc;
		load(doc);
		SearchReplaceSettings settings;
		settings.find = "line";
		settings.replace_with = "row";
		SearchReplaceEngine engine;
		engine.Configure(settings);
		CHECK_EQ(engine.ReplaceAll(doc), 3);
		CHECK(doc.Line(1)->Text.get().find("row") != std::string::npos);

		Document selected;
		load(selected);
		selected.SetSelection({1}, 1);
		settings.limit_to = SearchReplaceSettings::Limit::Selected;
		engine.Configure(settings);
		CHECK_EQ(engine.ReplaceAll(selected), 1);
		CHECK(selected.Line(0)->Text.get().find("line") != std::string::npos);   // untouched
		CHECK(selected.Line(1)->Text.get().find("row") != std::string::npos);

		// a regular expression with a group, and nothing to find
		Document regex;
		load(regex);
		SearchReplaceSettings re;
		re.find = "(se)cond";
		re.replace_with = "$1venth";
		re.use_regex = true;
		engine.Configure(re);
		CHECK_EQ(engine.ReplaceAll(regex), 1);
		CHECK(regex.Line(1)->Text.get().find("seventh") != std::string::npos);
		re.find = "elephant";
		engine.Configure(re);
		CHECK_EQ(engine.ReplaceAll(regex), 0);
	}
}

int main() {
	agi::dispatch::Init([](agi::dispatch::Thunk) { });
	agi::log::log = new agi::log::LogSink;
	agi::util::InitLocale();
	TestSerial();
	TestNumbering();
	TestLayout();
	TestTxt();
	TestExport();
	TestLineOps();
	TestStyles();
	TestBubbleShapes();
	TestTagEdit();
	TestAttachments();
	TestCharset();
	TestFontCollect();
	TestAssIo();
	TestDocument();
	TestUndoSelection();
	TestDocumentPages();
	TestPageScript();
	TestTextMeasure();
	TestWarnings();
	TestFitText();
	TestFitDocument();
	TestPageRenderer();
	TestPerspective();
	TestSearchReplace();
	TestJson();
	TestZip();
	TestProject();
	if (failures) { std::fprintf(stderr, "%d check(s) failed\n", failures); return 1; }
	std::puts("suble-core-test: all checks passed");
	return 0;
}
