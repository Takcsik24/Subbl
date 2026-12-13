// The text box under the screen. Enter commits and goes to the next line, Shift+Enter inserts \N
// (or \n with the Soft Line Break option, as in Aegisub). The text is the raw ASS text of one line; real line breaks never enter it.
#pragma once
#include <QPlainTextEdit>
#include <QPoint>
#include <QString>

#include <functional>

class QContextMenuEvent;
class QLabel;
class QMenu;

namespace subbl_qt {

class SyntaxHighlighter;

class EditBox : public QPlainTextEdit {
public:
	explicit EditBox(QWidget *parent = nullptr);

	/// Read the syntax colours and the font again (after the Options window changed them).
	void ReloadStyle();
	/// Aegisub paints a karaoke template line (a comment whose effect starts with "template") its own way.
	void SetKaraokeTemplate(bool on);
	SyntaxHighlighter *highlighter() const { return highlighter_; }

	/// Called on a plain Enter (the main window moves to the next line).
	std::function<void()> on_commit;

	/// Called with pasted text first; true when it was ASS "Dialogue:" lines and was pasted as lines (Aegisub try_paste_lines).
	std::function<bool(QString const&)> on_paste_lines;

	/// Aegisub option "Soft Line Break": Shift+Enter inserts \n instead of \N.
	bool soft_line_break = false;

	/// Aegisub option "App/Call Tips" (default on): the tag under the caret shows its arguments.
	static bool CallTipsEnabled();
	static void SetCallTipsEnabled(bool on);
	/// What the call tip says now, without its markup; empty when none is up.
	QString CallTipText() const;
	/// Work out the call tip for where the caret is and show or hide it (Aegisub's UpdateCallTip).
	void UpdateCallTip();

	/// The word the menu was opened on, and where it sits in the text.
	QString wordAtCursor() const;
	/// Build the menu that a right-click shows (the tests use it without showing it).
	QMenu *BuildContextMenu(QPoint const &pos);

protected:
	/// Let the window's Undo and Redo act on the document: Qt's text widget would otherwise claim the
	/// keys for a stack of its own, which Aegisub's edit box has not got.
	bool event(QEvent *event) override;
	void keyPressEvent(QKeyEvent *event) override;
	void focusOutEvent(QFocusEvent *event) override;
	void insertFromMimeData(const QMimeData *source) override;
	void contextMenuEvent(QContextMenuEvent *event) override;

private:
	void ReplaceWordAtCursor(QString const &replacement);

	int word_start_ = 0, word_length_ = 0;
	SyntaxHighlighter *highlighter_ = nullptr;
	QLabel *calltip_ = nullptr;
	QString calltip_text_;
};

}
