// Aegisub's syntax highlighting for the edit box (subs_edit_ctrl.cpp UpdateStyle): the line is tokenized
// by libaegisub and every piece is painted in the colour of its kind, with misspelled words underlined.
#pragma once
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <vector>

class QTextDocument;

namespace subbl_qt {

class SyntaxHighlighter : public QSyntaxHighlighter {
public:
	explicit SyntaxHighlighter(QTextDocument *document);

	/// Aegisub option "Subtitle/Highlight/Syntax" (default on).
	static bool Enabled();
	static void SetEnabled(bool on);

	/// Aegisub styles a karaoke template line (a comment whose effect starts with "template") differently.
	void SetKaraokeTemplate(bool on);
	/// Read the colour options again and paint the text with them.
	void Reload();

protected:
	void highlightBlock(QString const& text) override;

private:
	std::vector<QTextCharFormat> formats_;
	QTextCharFormat spelling_;
	bool karaoke_template_ = false;
};

}
