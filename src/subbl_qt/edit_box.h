// The text box under the screen. Enter commits and goes to the next line, Shift+Enter inserts \N
// (or \n with the Soft Line Break option, as in Aegisub). The text is the raw ASS text of one line; real line breaks never enter it.
#pragma once
#include <QPlainTextEdit>

#include <functional>

namespace subbl_qt {

class EditBox : public QPlainTextEdit {
public:
	explicit EditBox(QWidget *parent = nullptr) : QPlainTextEdit(parent) {
		setTabChangesFocus(true);   // Aegisub: Tab moves the focus instead of typing a tab
	}

	/// Called on a plain Enter (the main window moves to the next line).
	std::function<void()> on_commit;

	/// Called with pasted text first; true when it was ASS "Dialogue:" lines and was pasted as lines (Aegisub try_paste_lines).
	std::function<bool(QString const&)> on_paste_lines;

	/// Aegisub option "Soft Line Break": Shift+Enter inserts \n instead of \N.
	bool soft_line_break = false;

protected:
	void keyPressEvent(QKeyEvent *event) override;
	void insertFromMimeData(const QMimeData *source) override;
};

}
