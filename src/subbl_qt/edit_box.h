// The text box under the screen. Enter commits and goes to the next line, Shift+Enter inserts \N,
// Ctrl+Enter inserts \n. The text is the raw ASS text of one line; real line breaks never enter it.
#pragma once
#include <QPlainTextEdit>

#include <functional>

namespace subbl_qt {

class EditBox : public QPlainTextEdit {
public:
	explicit EditBox(QWidget *parent = nullptr) : QPlainTextEdit(parent) { }

	/// Called on a plain Enter (the main window moves to the next line).
	std::function<void()> on_commit;

protected:
	void keyPressEvent(QKeyEvent *event) override;
	void insertFromMimeData(const QMimeData *source) override;
};

}
