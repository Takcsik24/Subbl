// Suble core: measure how much room a line's text needs (wx-free). Requirements section 10.
//
// The measurement is done by libass, the same renderer that draws the page, so every inline tag it
// understands counts: \fn, \fs, \fscx, \fscy, \fsp, \b, \i, \r, \bord, \xbord, \ybord, the style
// defaults behind them, and drawings with their true outline (beziers included).
#pragma once

#include <memory>
#include <string>

namespace suble {

/// The box the ink of a line covers, in script units: the units \pos and \fs are written in.
struct TextExtent {
	double width = 0;
	double height = 0;
	bool ok = false;        ///< false when the text drew nothing at all
	bool clipped = false;   ///< true when the text was wider than the measuring canvas
};

/// A line's text without the tags that would move it, hide it or cut it off, so that what is left can
/// be measured where the measurement puts it. Dropped: \pos \move \org \an \a \q \clip \iclip \fad
/// \fade \alpha \1a \2a \3a \4a. Everything else is kept, blur and border included.
std::string StripPositionTags(std::string const& text);

class TextMeasure {
public:
	/// `script` is the project's script text (Document::ScriptText()): its [Script Info], styles and
	/// embedded fonts are what the measurements follow. Dialogue lines in it are ignored.
	explicit TextMeasure(std::string const& script);
	~TextMeasure();
	TextMeasure(TextMeasure const&) = delete;
	TextMeasure &operator=(TextMeasure const&) = delete;

	/// The ink box of `text` (override tags and all; `\N` breaks a line) in style `style`.
	/// The text is measured left-aligned and never wrapped, so the width is that of the widest line
	/// and the height covers them all. Tags that would move or hide it are dropped first.
	TextExtent Measure(std::string const& style, std::string const& text) const;

	/// The font size of that style, or 0 when the script has no such style.
	double FontSize(std::string const& style) const;

private:
	struct Impl;
	std::unique_ptr<Impl> impl_;
};

}
