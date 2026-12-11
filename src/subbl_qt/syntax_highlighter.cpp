#include "syntax_highlighter.h"

#include "colours.h"
#ifdef SUBBL_HUNSPELL
#include "spellcheck_service.h"
#endif

#include <QSettings>
#include <QTextDocument>

#include <memory>
#include <string>

#include <libaegisub/ass/dialogue_parser.h>
#include <libaegisub/spellchecker.h>

namespace subbl_qt {

namespace {
namespace ss = agi::ass::SyntaxStyle;

/// Aegisub's SetStyles(): which colour option paints which kind of text.
const char *ColourOf(int style) {
	switch (style) {
		case ss::COMMENT:            return "Subtitle/Syntax/Comment";
		case ss::DRAWING_CMD:        return "Subtitle/Syntax/Drawing Command";
		case ss::DRAWING_X:
		case ss::DRAWING_ENDPOINT_X: return "Subtitle/Syntax/Drawing X";
		case ss::DRAWING_Y:
		case ss::DRAWING_ENDPOINT_Y: return "Subtitle/Syntax/Drawing Y";
		case ss::OVERRIDE:           return "Subtitle/Syntax/Brackets";
		case ss::PUNCTUATION:        return "Subtitle/Syntax/Slashes";
		case ss::TAG:                return "Subtitle/Syntax/Tags";
		case ss::ERROR:              return "Subtitle/Syntax/Error";
		case ss::PARAMETER:          return "Subtitle/Syntax/Parameters";
		case ss::LINE_BREAK:         return "Subtitle/Syntax/Line Break";
		// Aegisub's karaoke template and variable colours are not kept: karaoke templating is an
		// Automation feature, so those pieces are painted like any other text.
		default:                     return "Subtitle/Syntax/Normal";
	}
}

#ifdef SUBBL_HUNSPELL
/// libaegisub asks for its own spell checker; Subbl's sits behind this.
class CheckerAdapter final : public agi::SpellChecker {
public:
	explicit CheckerAdapter(subbl::SpellChecker *checker) : checker_(checker) {}
	void AddWord(std::string_view word) override { checker_->AddWord(std::string(word)); }
	void RemoveWord(std::string_view word) override { checker_->RemoveWord(std::string(word)); }
	bool CanAddWord(std::string_view word) override { return checker_->CanAddWord(std::string(word)); }
	bool CanRemoveWord(std::string_view word) override { return checker_->CanRemoveWord(std::string(word)); }
	bool CheckWord(std::string_view word) override { return checker_->CheckWord(std::string(word)); }
	std::vector<std::string> GetSuggestions(std::string_view word) override {
		return checker_->Suggestions(std::string(word));
	}
	std::vector<std::string> GetLanguageList() override { return {}; }

private:
	subbl::SpellChecker *checker_;
};
#endif
}

SyntaxHighlighter::SyntaxHighlighter(QTextDocument *document) : QSyntaxHighlighter(document) {
	Reload();
}

bool SyntaxHighlighter::Enabled() {
	// Aegisub option "Subtitle/Highlight/Syntax"
	return QSettings().value("subtitle/highlight_syntax", true).toBool();
}

void SyntaxHighlighter::SetEnabled(bool on) { QSettings().setValue("subtitle/highlight_syntax", on); }

void SyntaxHighlighter::SetKaraokeTemplate(bool on) {
	if (karaoke_template_ == on) return;
	karaoke_template_ = on;
	rehighlight();
}

void SyntaxHighlighter::Reload() {
	formats_.assign(ss::KARAOKE_VARIABLE + 1, QTextCharFormat());
	for (int style = 0; style <= ss::KARAOKE_VARIABLE; ++style) {
		const QString name = QLatin1String(ColourOf(style));
		QTextCharFormat format;
		format.setForeground(colours::Get(name));
		if (colours::Bold(name)) format.setFontWeight(QFont::Bold);
		// Aegisub underlines the endpoints of a spline ("Syntax/Underline/Drawing Endpoint").
		if (style == ss::DRAWING_ENDPOINT_X || style == ss::DRAWING_ENDPOINT_Y) format.setFontUnderline(true);
		if (style == ss::ERROR) format.setBackground(colours::Get("Subtitle/Syntax/Background/Error"));
		formats_[style] = format;
	}
	spelling_ = formats_[ss::NORMAL];
	spelling_.setUnderlineStyle(QTextCharFormat::SpellCheckUnderline);
	spelling_.setUnderlineColor(Qt::red);
	rehighlight();
}

void SyntaxHighlighter::highlightBlock(QString const& text) {
	if (!Enabled() || text.isEmpty()) return;

	const std::string line = text.toStdString();
	auto tokens = agi::ass::TokenizeDialogueBody(line, karaoke_template_);
	agi::ass::SplitWords(line, tokens);

	agi::SpellChecker *checker = nullptr;
#ifdef SUBBL_HUNSPELL
	std::unique_ptr<CheckerAdapter> adapter;
	if (subbl::SpellChecker *own = spell::Checker()) {
		adapter = std::make_unique<CheckerAdapter>(own);
		checker = adapter.get();
	}
#endif

	// The ranges count bytes of the UTF-8 line; the text is counted in UTF-16 units.
	size_t byte = 0;
	int unit = 0;
	for (auto const& range : agi::ass::SyntaxHighlight(line, tokens, checker)) {
		const int length = QString::fromUtf8(line.data() + byte, int(range.length)).size();
		const bool spelling = range.type == ss::SPELLING;
		const int style = spelling ? int(ss::NORMAL) : range.type;
		if (length > 0)
			setFormat(unit, length, spelling ? spelling_
			                                 : formats_[size_t(style) < formats_.size() ? style : ss::NORMAL]);
		byte += range.length;
		unit += length;
	}
}

}
