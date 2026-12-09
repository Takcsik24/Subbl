// Styling Assistant (Aegisub dialog_styling_assistant.cpp): walk through the lines and give each one a style.
#pragma once
#include <QDialog>
#include <functional>

class QCheckBox;
class QKeyEvent;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;

namespace subbl { class Document; }

namespace subbl_qt {

class StylingAssistantDialog : public QDialog {
public:
	explicit StylingAssistantDialog(subbl::Document &doc, QWidget *parent = nullptr);
	~StylingAssistantDialog() override;

	QPlainTextEdit *currentLine() const { return current_line_; }
	QListWidget *styleList() const { return style_list_; }
	QLineEdit *styleEdit() const { return style_name_; }
	QCheckBox *followBox() const { return follow_; }

	/// Give the line the style in the box; with `next` also step to the next line. Aegisub keeps the line as it
	/// is when the name is not a style of the script.
	void Commit(bool next);
	/// Step by one line (Page Up / Page Down).
	void GoToLine(int delta);

	/// Show this line on the screen; the main window sets it.
	std::function<void(int row)> on_show_line;

protected:
	void keyPressEvent(QKeyEvent *event) override;
	bool eventFilter(QObject *watched, QEvent *event) override;

private:
	bool HandleKey(QKeyEvent *event);   ///< true when the key was used
	void ActiveLineChanged();
	void RefreshStyles();
	void CompleteName();

	subbl::Document &doc_;
	int subscription_ = 0;
	bool filling_ = false;
	QPlainTextEdit *current_line_ = nullptr;
	QListWidget *style_list_ = nullptr;
	QLineEdit *style_name_ = nullptr;
	QCheckBox *follow_ = nullptr;
};

}
