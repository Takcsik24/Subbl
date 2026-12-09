// Spell Checker (Aegisub dialog_spellchecker.cpp).
#pragma once
#include <QDialog>
#include <QString>
#include <QStringList>
#include <functional>
#include <map>
#include <memory>
#include <set>

#include "subbl/spellcheck.h"

class QCheckBox;
class QComboBox;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace subbl { class Document; }

namespace subbl_qt {

class SpellcheckDialog : public QDialog {
public:
	SpellcheckDialog(subbl::Document &doc, QWidget *parent = nullptr);

	/// False when there is no dictionary to check with; the caller then says so and shows nothing.
	bool HasDictionary() const { return checker_ != nullptr; }
	/// Walk to the next misspelled word; false when there are none left.
	bool FindNext();

	QLineEdit *wordEdit() const { return word_; }
	QLineEdit *replaceEdit() const { return replace_; }
	QListWidget *suggestions() const { return suggestions_; }
	QComboBox *languageBox() const { return language_; }
	QCheckBox *skipCommentsBox() const { return skip_comments_; }
	QCheckBox *skipUppercaseBox() const { return skip_uppercase_; }
	QPushButton *button(QString const& name) const;

	void Replace();
	/// Shown when the walk is over; the default is a message box.
	std::function<void(QString const& text)> on_finished;

	/// The folders dictionaries are looked for in: beside the application and in its data folder.
	static std::vector<agi::fs::path> DictionaryFolders();
	static agi::fs::path UserDictionaryFolder();
	/// The tests point these somewhere of their own.
	static void SetDictionaryFolder(QString const& folder);

private:
	bool CheckLine(int row, int start, bool first);
	void SetWord(std::string const& word);
	void ChangeLanguage();
	QPushButton *Add(QString const& name, QString const& label, std::function<void()> action);

	subbl::Document &doc_;
	std::unique_ptr<subbl::SpellChecker> checker_;
	std::map<std::string, std::string> auto_replace_;
	std::set<std::string> auto_ignore_;
	QStringList codes_;
	int row_ = 0, start_row_ = 0;
	size_t word_start_ = 0, word_length_ = 0;
	bool looped_ = false, walked_ = false;
	QLineEdit *word_ = nullptr, *replace_ = nullptr;
	QListWidget *suggestions_ = nullptr;
	QComboBox *language_ = nullptr;
	QCheckBox *skip_comments_ = nullptr, *skip_uppercase_ = nullptr;
	QList<QPushButton *> buttons_;
};

}
