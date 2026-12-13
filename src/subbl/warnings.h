// Subbl core: what is wrong with the lines of a project (wx-free). Requirements section 11.
//
// A page has no time of its own, so a tag that animates over time has nothing to animate over: libass
// draws one frozen state of it. Those tags are warned about rather than forbidden, together with the
// bubble numbering mistakes a project can fall into while it is being worked on.
#pragma once

#include "shapes.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace subbl {

class Document;
class TextMeasure;

enum class WarningKind {
	AnimatedTags,        ///< \fad, \fade, \move or \t: nothing for them to animate over
	KaraokeTags,         ///< \k, \K, \kf, \ko, \kt: the same, and no audio to follow either
	DoesNotFit,          ///< the text is wider or taller than its bubble's text area
	BubbleWithoutText,   ///< a bubble whose text line is missing
	TextWithoutBubble,   ///< a text line whose bubble is gone
	DuplicateSerial,     ///< two lines carry the same bubble or text number
};

struct LineWarning {
	int row = 0;                      ///< 0-based row; the grid shows row + 1
	int page = 0;                     ///< 1-based page number, 0 when the line is on no page
	std::vector<WarningKind> kinds;   ///< in the order of the enum, never empty
	std::vector<std::string> tags;    ///< the animated and karaoke tags found, as written ("\\move")
};

/// Measures text lines against their bubbles and remembers what it has measured already, so a project
/// is measured once and then only where it changes. Build a new one when the styles change: they are
/// what the sizes are measured against.
class FitCheck {
public:
	explicit FitCheck(std::string const& script);
	~FitCheck();
	FitCheck(FitCheck const&) = delete;
	FitCheck &operator=(FitCheck const&) = delete;

	/// True when the ink of `text` does not sit inside `area` (script units).
	bool Overflows(std::string const& style, std::string const& text, ShapeRect const& area);

private:
	std::unique_ptr<TextMeasure> measure_;
	std::map<std::string, bool> known_;
};

/// Every line with something wrong with it, in row order. Given a `fit`, the text lines are measured
/// against their own bubbles as well, so a line that spills out is reported whether or not anyone has
/// pressed Fit.
std::vector<LineWarning> CheckLines(Document const& doc, FitCheck *fit = nullptr);

/// English for one kind; the UI puts it through T().
const char *WarningText(WarningKind kind);

/// The animated and karaoke tags of `text`, as written, in the order they appear.
std::vector<std::string> AnimatedTagsIn(std::string const& text);

/// `text` without those tags: `\move` becomes a `\pos` at its start point, `\fad`, `\fade` and whole
/// `\t(...)` blocks go, and so do the karaoke tags. A block left with nothing in it goes too.
std::string WithoutAnimatedTags(std::string const& text);

/// Take them off these rows as one undo step called `description`. Commented lines are left alone,
/// as they are not warned about either. Returns how many lines changed; nothing is committed when
/// that is zero.
int RemoveAnimatedTags(Document& doc, std::vector<int> const& rows, std::string const& description);

}
