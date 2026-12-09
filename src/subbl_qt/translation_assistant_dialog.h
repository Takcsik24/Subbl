// Translation Assistant (Aegisub dialog_translation.cpp): walk through the text blocks of the lines and
// replace each one with its translation.
#pragma once
#include <QDialog>
#include <QString>
#include <functional>
#include <memory>
#include <vector>

class AssDialogue;
class AssDialogueBlock;
class QCheckBox;
class QKeyEvent;
class QLabel;
class QPlainTextEdit;
class QPushButton;

namespace subbl { class Document; }

namespace subbl_qt {

class TranslationAssistantDialog : public QDialog {
public:
	explicit TranslationAssistantDialog(subbl::Document &doc, QWidget *parent = nullptr);
	~TranslationAssistantDialog() override;

	/// False when the script has no text to translate; Aegisub says so and does not open the dialog.
	bool HasWork() const { return has_work_; }

	QPlainTextEdit *original() const { return original_; }
	QPlainTextEdit *translation() const { return translation_; }
	QLabel *lineNumber() const { return line_number_; }
	/// Aegisub's "Enable preview": go to the line on the screen while walking the blocks.
	QCheckBox *previewBox() const { return preview_; }
	/// Go to the page of the line now.
	QPushButton *goButton() const { return go_; }
	/// The text of the block being translated.
	QString BlockText() const;

	/// Put the translation in place of this block; with `next` also step to the next one.
	void Commit(bool next);
	bool NextBlock();
	bool PrevBlock();
	void InsertOriginal();

	/// Show this line on the screen; the main window sets it.
	std::function<void(int row)> on_show_line;
	/// "No more lines to translate." and the like; the default shows a message box.
	std::function<void(QString const &)> on_message;

protected:
	void keyPressEvent(QKeyEvent *event) override;
	bool eventFilter(QObject *watched, QEvent *event) override;

private:
	bool HandleKey(QKeyEvent *event);   ///< true when the key was used
	void LineChanged();
	void UpdateDisplay();
	bool BadBlock(size_t index) const;
	void Finish(QString const &message);

	subbl::Document &doc_;
	int subscription_ = 0;
	bool switching_ = false;
	bool has_work_ = true;
	int row_ = 0;
	size_t block_ = 0;
	std::vector<std::unique_ptr<AssDialogueBlock>> blocks_;
	QPlainTextEdit *original_ = nullptr, *translation_ = nullptr;
	QLabel *line_number_ = nullptr;
	QCheckBox *preview_ = nullptr;
	QPushButton *go_ = nullptr;
};

}
