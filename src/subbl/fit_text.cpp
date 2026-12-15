#include "fit_text.h"

#include "bubble.h"
#include "bubble_lines.h"
#include "document.h"
#include "tag_scan.h"
#include "text_measure.h"

#include "ass_dialogue.h"
#include "ass_file.h"

#include <libaegisub/format.h>

#include <unicode/brkiter.h>
#include <unicode/unistr.h>

#include <algorithm>
#include <cmath>
#include <memory>

namespace subbl {

namespace {

/// A number for a tag: no trailing zeroes, as Aegisub writes them.
std::string Num(double value) {
	std::string text = agi::format("%.2f", value);
	while (!text.empty() && text.back() == '0') text.pop_back();
	if (!text.empty() && text.back() == '.') text.pop_back();
	return text.empty() || text == "-0" ? "0" : text;
}

// ---- The pieces of a line ----
//
// A line's text is cut into tokens that together are the text again, character for character, so a
// line that needs no change comes back out exactly as it went in.

enum class Kind {
	Tag,     ///< an override block, "{...}", kept as the user wrote it
	Word,    ///< text that must stay together on one line
	Gap,     ///< a place a break may go, holding the spaces a break would replace (often empty)
	Break,   ///< a break the user typed themselves
};

struct Token {
	Kind kind = Kind::Word;
	std::string text;
	bool opens_drawing = false;   ///< a Tag with \p1 or higher
	bool closes_drawing = false;  ///< a Tag with \p0
};

/// Where each UTF-16 index of `text` starts in the UTF-8 string, one past the end included.
std::vector<size_t> Utf16ToUtf8(std::string const& text) {
	std::vector<size_t> at;
	at.reserve(text.size() + 1);
	for (size_t i = 0; i < text.size(); ) {
		const unsigned char c = (unsigned char)text[i];
		const size_t len = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : 4;
		at.push_back(i);
		if (len == 4) at.push_back(i);   // one code point, two UTF-16 units
		i += std::min(len, text.size() - i);
	}
	at.push_back(text.size());
	return at;
}

bool IsEscape(std::string const& text, size_t at) {
	return at + 1 < text.size() && text[at] == '\\' &&
	       (text[at + 1] == 'h' || text[at + 1] == 'n' || text[at + 1] == 'N');
}

/// Where a line of plain text may be broken, by ICU's rules (the text's own script decides, so text
/// without spaces breaks between characters). A break next to a `\h` or `\n` escape is left out: those
/// are there to hold words together.
std::vector<size_t> BreakOpportunities(std::string const& text) {
	std::vector<size_t> breaks;
	if (text.empty()) return breaks;

	UErrorCode err = U_ZERO_ERROR;
	// the root locale: the rules of the text's own script decide, not the machine's language
	std::unique_ptr<icu::BreakIterator> iter(icu::BreakIterator::createLineInstance(icu::Locale::getRoot(), err));
	if (U_FAILURE(err) || !iter) return breaks;

	const icu::UnicodeString wide = icu::UnicodeString::fromUTF8(text);
	const auto offsets = Utf16ToUtf8(text);
	iter->setText(wide);
	for (int32_t p = iter->first(); p != icu::BreakIterator::DONE; p = iter->next()) {
		if (p <= 0 || (size_t)p >= offsets.size()) continue;
		const size_t at = offsets[p];
		if (at == 0 || at >= text.size()) continue;
		if (text[at - 1] == '\\') continue;                      // never inside an escape
		if (at >= 2 && IsEscape(text, at - 2)) continue;          // not right after \h or \n
		if (IsEscape(text, at)) continue;                         // nor right before one
		breaks.push_back(at);
	}
	return breaks;
}

bool IsSpace(char c) { return c == ' ' || c == '\t'; }

/// Plain text as Word and Gap tokens, split at the break opportunities; `\N` makes a Break.
void TokenizeText(std::string const& text, std::vector<Token> &out) {
	size_t start = 0;
	while (start <= text.size()) {
		// up to the next hard break
		size_t hard = text.size();
		for (size_t i = start; i + 1 < text.size(); ++i)
			if (text[i] == '\\' && text[i + 1] == 'N') { hard = i; break; }

		const std::string part = text.substr(start, hard - start);
		if (!part.empty()) {
			auto breaks = BreakOpportunities(part);
			breaks.push_back(part.size());
			size_t from = 0;
			for (size_t to : breaks) {
				if (to <= from) continue;
				size_t word_end = to;
				while (word_end > from && IsSpace(part[word_end - 1])) --word_end;
				if (word_end > from) out.push_back({Kind::Word, part.substr(from, word_end - from)});
				else if (!out.empty() && out.back().kind == Kind::Gap) {
					out.back().text += part.substr(from, to - from);   // only spaces: one gap, not two
					from = to;
					continue;
				}
				if (to < part.size() || word_end < to)
					out.push_back({Kind::Gap, part.substr(word_end, to - word_end)});
				from = to;
			}
		}

		if (hard == text.size()) break;
		out.push_back({Kind::Break, "\\N"});
		start = hard + 2;
	}
}

std::vector<Token> Tokenize(std::string const& text) {
	std::vector<Token> tokens;
	bool drawing = false;
	size_t i = 0;
	while (i < text.size()) {
		if (text[i] == '{') {
			const size_t close = text.find('}', i);
			if (close == std::string::npos) {   // an unclosed block is text, as libass reads it
				TokenizeText(text.substr(i), tokens);
				break;
			}
			Token tag{Kind::Tag, text.substr(i, close + 1 - i)};
			for (size_t j = i + 1; j < close; ) {
				if (text[j] != '\\') { ++j; continue; }
				const size_t end = TagEnd(text, j + 1, close);
				if (TagIs(text, j + 1, "p")) {
					const double scale = TagNumber(text, j + 1, close, 0);
					if (scale >= 1) { tag.opens_drawing = true; drawing = true; }
					else { tag.closes_drawing = true; drawing = false; }
				}
				j = end;
			}
			tokens.push_back(std::move(tag));
			i = close + 1;
			continue;
		}

		const size_t next = text.find('{', i);
		const std::string run = text.substr(i, next == std::string::npos ? std::string::npos : next - i);
		if (drawing) tokens.push_back({Kind::Word, run});   // a drawing never breaks
		else TokenizeText(run, tokens);
		if (next == std::string::npos) break;
		i = next;
	}
	return tokens;
}

/// The text back again, with `\N` at every chosen gap.
std::string Build(std::vector<Token> const& tokens, std::vector<size_t> const& breaks) {
	std::string out;
	for (size_t i = 0; i < tokens.size(); ++i) {
		const bool broken = std::find(breaks.begin(), breaks.end(), i) != breaks.end();
		if (tokens[i].kind == Kind::Gap && broken) out += "\\N";
		else out += tokens[i].text;
	}
	return out;
}

/// What to measure for one line of the layout: the tags from the lines before it, which still apply,
/// and its own tokens up to `last`, without a gap left hanging at the end.
std::string LineText(std::vector<Token> const& tokens, size_t first, size_t last) {
	std::string out;
	for (size_t i = 0; i < first; ++i)
		if (tokens[i].kind == Kind::Tag) out += tokens[i].text;
	for (size_t i = first; i <= last && i < tokens.size(); ++i) {
		if (tokens[i].kind == Kind::Break) continue;
		if (tokens[i].kind == Kind::Gap && i == last) continue;
		out += tokens[i].text;
	}
	return out;
}

// ---- The font size ----

/// Multiply every `\fs` in the block by `ratio`, and put the style's own size, scaled, after every
/// `\r`: a reset would otherwise bring the unscaled size back.
std::string ScaleSizes(std::string const& block, double ratio, TextMeasure const& measure,
                       double line_size, bool &saw_size) {
	std::string out;
	size_t i = 0;
	while (i < block.size()) {
		if (block[i] != '\\') { out += block[i++]; continue; }
		const size_t end = TagEnd(block, i + 1, block.size());
		if (TagIs(block, i + 1, "fs")) {
			size_t after = 0;
			const double size = TagNumber(block, i + 1, end, 0, &after);
			if (size > 0) {
				out += "\\fs" + Num(size * ratio);
				out.append(block, after, end - after);   // anything else that was in the tag
				saw_size = true;
				i = end;
				continue;
			}
		}
		else if (block[i + 1] == 'r') {   // \r and \rStyle: no other tag starts with an r
			out.append(block, i, end - i);
			// \r alone goes back to the line's style, \rName to that style
			const std::string name = block.substr(i + 2, end - i - 2);
			const double size = name.empty() ? line_size : measure.FontSize(name);
			out += "\\fs" + Num((size > 0 ? size : line_size) * ratio);
			saw_size = true;
			i = end;
			continue;
		}
		out.append(block, i, end - i);
		i = end;
	}
	return out;
}

/// What the block's own `\fscx` and `\fscy` leave in force.
void ReadScale(std::string const& block, double &x, double &y) {
	for (size_t i = 0; i < block.size(); ) {
		if (block[i] != '\\') { ++i; continue; }
		const size_t end = TagEnd(block, i + 1, block.size());
		if (TagIs(block, i + 1, "fscx")) x = TagNumber(block, i + 1, end, x);
		else if (TagIs(block, i + 1, "fscy")) y = TagNumber(block, i + 1, end, y);
		i = end;
	}
}

/// Multiply the `\fscx` and `\fscy` of a drawing's own block, or add them when it has none, so the
/// drawing shrinks by the same ratio as the text (requirements section 10). `x` and `y` come in as
/// the scale in force before the block and go out as the one the user's own tags leave behind, which
/// is what the text after the drawing goes back to.
std::string ScaleDrawing(std::string const& block, double ratio, double &x, double &y) {
	double own_x = x, own_y = y;
	ReadScale(block, own_x, own_y);

	std::string out;
	bool wrote_x = false, wrote_y = false;
	size_t i = 0;
	while (i < block.size()) {
		if (block[i] != '\\') { out += block[i++]; continue; }
		const size_t end = TagEnd(block, i + 1, block.size());
		const bool is_x = TagIs(block, i + 1, "fscx"), is_y = TagIs(block, i + 1, "fscy");
		if (is_x || is_y) {
			size_t after = 0;
			TagNumber(block, i + 1, end, 100, &after);
			out += is_x ? "\\fscx" : "\\fscy";
			out += Num((is_x ? own_x : own_y) * ratio);
			out.append(block, after, end - after);
			(is_x ? wrote_x : wrote_y) = true;
			i = end;
			continue;
		}
		out.append(block, i, end - i);
		i = end;
	}
	if (!wrote_x) out += "\\fscx" + Num(own_x * ratio);
	if (!wrote_y) out += "\\fscy" + Num(own_y * ratio);
	x = own_x;
	y = own_y;
	return out;
}

/// The same tokens with the font size (and any drawing) multiplied by `ratio`.
std::vector<Token> WithRatio(std::vector<Token> const& tokens, double ratio, double line_size,
                             TextMeasure const& measure) {
	if (ratio == 1) return tokens;

	// whether anything is still written after each token: a drawing at the end of a line needs no
	// scale put back after it
	std::vector<bool> word_after(tokens.size(), false);
	for (size_t i = tokens.size(), seen = 0; i-- > 0; ) {
		word_after[i] = seen > 0;
		if (tokens[i].kind == Kind::Word) ++seen;
	}

	std::vector<Token> out;
	out.reserve(tokens.size() + 1);
	double scale_x = 100, scale_y = 100;   // what the user's own tags have set so far
	bool saw_size = false, text_before_size = false, in_drawing = false;
	for (size_t i = 0; i < tokens.size(); ++i) {
		Token const& token = tokens[i];
		if (token.kind != Kind::Tag) {
			if (!in_drawing && token.kind == Kind::Word && !saw_size) text_before_size = true;
			out.push_back(token);
			continue;
		}

		std::string block = token.text.substr(1, token.text.size() - 2);   // without the braces
		if (token.opens_drawing) {
			block = ScaleDrawing(block, ratio, scale_x, scale_y);
			in_drawing = true;
		}
		else {
			ReadScale(block, scale_x, scale_y);
			if (token.closes_drawing) in_drawing = false;
		}
		block = ScaleSizes(block, ratio, measure, line_size, saw_size);
		if (token.closes_drawing && word_after[i])
			block += "\\fscx" + Num(scale_x) + "\\fscy" + Num(scale_y);

		Token tag = token;
		tag.text = "{" + block + "}";
		out.push_back(std::move(tag));
	}

	// text that the style's own size governs needs the scaled size put in front of it: at the end of
	// the block the line already starts with, so the user's own tags stay where they were
	if (text_before_size || !saw_size) {
		const std::string size = "\\fs" + Num(line_size * ratio);
		if (!out.empty() && out.front().kind == Kind::Tag && !out.front().opens_drawing)
			out.front().text.insert(out.front().text.size() - 1, size);
		else
			out.insert(out.begin(), Token{Kind::Tag, "{" + size + "}"});
	}
	return out;
}

/// Every font size the line uses: the style's, and each `\fs` in it.
double SmallestSize(std::vector<Token> const& tokens, double line_size) {
	double smallest = line_size;
	for (auto const& token : tokens) {
		if (token.kind != Kind::Tag) continue;
		for (size_t i = 1; i + 1 < token.text.size(); ) {
			if (token.text[i] != '\\') { ++i; continue; }
			const size_t end = TagEnd(token.text, i + 1, token.text.size() - 1);
			if (TagIs(token.text, i + 1, "fs")) {
				const double size = TagNumber(token.text, i + 1, end, 0);
				if (size > 0) smallest = std::min(smallest, size);
			}
			i = end;
		}
	}
	return smallest;
}

/// Where to break so that no line is wider than `width`, greedily, as a text renderer would.
std::vector<size_t> Layout(TextMeasure &measure, std::string const& style,
                           std::vector<Token> const& tokens, double width) {
	std::vector<size_t> breaks;
	size_t first = 0;                      // the line's first token
	size_t gap = std::string::npos;        // the last gap this line could still be broken at
	for (size_t i = 0; i < tokens.size(); ++i) {
		switch (tokens[i].kind) {
		case Kind::Break:
			first = i + 1;
			gap = std::string::npos;
			break;
		case Kind::Gap:
			if (i > first) gap = i;
			break;
		case Kind::Tag:
			break;
		case Kind::Word: {
			const auto extent = measure.Measure(style, LineText(tokens, first, i));
			if ((extent.width > width || extent.clipped) && gap != std::string::npos) {
				breaks.push_back(gap);
				first = gap + 1;
				gap = std::string::npos;
			}
			break;
		}
		}
	}
	return breaks;
}

}

FitResult FitTextToArea(TextMeasure &measure, std::string const& style, std::string const& text,
                        ShapeRect const& area, FitOptions const& options) {
	FitResult result;
	result.text = text;
	if (area.width <= 0 || area.height <= 0) return result;

	const auto tokens = Tokenize(text);
	const bool has_text = std::any_of(tokens.begin(), tokens.end(),
	                                  [](Token const& t) { return t.kind == Kind::Word; });
	if (!has_text) return result;

	const double line_size = measure.FontSize(style);
	if (line_size <= 0) return result;
	result.font_size = line_size;

	const double smallest = SmallestSize(tokens, line_size);
	const double step = std::max(0.01, options.size_step);
	// how far the size may go each way: down to the smallest size allowed, and back up to the size
	// the style itself gives the line, which is where a line that was shrunk came from. Growing stops
	// there, so deleting a word puts the size back without a short line ever swelling to fill the
	// bubble.
	const int downs = smallest > options.min_font_size ? int((smallest - options.min_font_size) / step) : 0;
	const int ups = smallest < line_size ? int((line_size - smallest) / step) : 0;

	std::string fitted;
	double fitted_ratio = 1;
	auto fits_at = [&](double size) {
		const double ratio = size / smallest;
		if (ratio <= 0) return false;
		const auto scaled = WithRatio(tokens, ratio, line_size, measure);
		const auto breaks = Layout(measure, style, scaled, area.width);
		const std::string candidate = Build(scaled, breaks);
		const auto extent = measure.Measure(style, candidate);
		if (!extent.ok || extent.clipped) return false;
		if (extent.width > area.width || extent.height > area.height) return false;
		fitted = candidate;
		fitted_ratio = ratio;
		return true;
	};

	if (!fits_at(smallest)) {
		if (downs <= 0 || !fits_at(smallest - downs * step)) {
			result.outcome = FitOutcome::TooSmall;
			return result;
		}
		// the smallest step that fits: shrink as little as the bubble allows
		int low = 1, high = downs;
		while (low < high) {
			const int mid = low + (high - low) / 2;
			if (fits_at(smallest - mid * step)) high = mid;
			else low = mid + 1;
		}
		fits_at(smallest - low * step);
	} else if (ups > 0) {
		// it fits with room to spare, so put back as much of the style's own size as still fits
		int low = 0, high = ups;
		while (low < high) {
			const int mid = low + (high - low + 1) / 2;
			if (fits_at(smallest + mid * step)) low = mid;
			else high = mid - 1;
		}
		fits_at(smallest + low * step);
	}

	result.ratio = fitted_ratio;
	result.font_size = smallest * fitted_ratio;
	if (fitted == text) {
		result.outcome = FitOutcome::AlreadyFits;
		return result;
	}
	result.outcome = FitOutcome::Fitted;
	result.text = fitted;
	return result;
}

std::vector<int> TextLineRows(Document const& doc) {
	std::vector<int> rows;
	for (int row = 0, count = doc.LineCount(); row < count; ++row) {
		AssDialogue const *line = doc.Line(row);
		if (!line) continue;
		const auto serial = ParseSerial(line->Effect.get());
		if (serial && serial->kind == SerialKind::Text) rows.push_back(row);
	}
	return rows;
}

int FitTextLines(Document &doc, std::vector<int> const& rows, FitOptions const& options,
                 std::string const& description, std::vector<int> *too_small) {
	TextMeasure measure{doc.ScriptText()};
	std::vector<std::pair<int, std::string>> changes;

	for (int row : rows) {
		AssDialogue const *line = doc.Line(row);
		if (!line) continue;
		const auto serial = ParseSerial(line->Effect.get());
		if (!serial || serial->kind != SerialKind::Text) continue;

		const auto bubbles = RowsOfSerial(doc.Ass(), {SerialKind::Bubble, serial->number});
		if (bubbles.empty()) continue;
		AssDialogue const *bubble = doc.Line(bubbles.front());
		const auto box = bubble ? ReadBubble(*bubble) : std::nullopt;
		if (!box) continue;

		// a bubble of more than one box holds a text line in each: the first text line goes in the
		// first box, the next in the next
		const auto texts = RowsOfSerial(doc.Ass(), {SerialKind::Text, serial->number});
		const auto which = std::find(texts.begin(), texts.end(), row);
		const size_t index = which == texts.end() ? 0 : size_t(which - texts.begin());

		const auto result =
		    FitTextToArea(measure, line->Style, line->Text.get(), box->TextArea(index), options);
		if (result.outcome == FitOutcome::TooSmall && too_small) too_small->push_back(row);
		if (result.outcome == FitOutcome::Fitted) changes.emplace_back(row, result.text);
	}

	if (changes.empty()) return 0;

	doc.Edit();
	std::vector<int> touched;
	for (auto const& change : changes) {
		if (AssDialogue *line = doc.Line(change.first)) {
			line->Text = change.second;
			touched.push_back(change.first);
		}
	}
	doc.Commit(description, DocumentChange::Kind::LineText, touched);
	return int(touched.size());
}

}
