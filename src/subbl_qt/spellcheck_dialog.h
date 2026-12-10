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
class QLabel;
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
	/// What the dialog says when there is nothing (or nothing more) to correct.
	QLabel *statusLabel() const { return status_; }
	QCheckBox *skipCommentsBox() const { return skip_comments_; }
	QCheckBox *skipUppercaseBox() const { return skip_uppercase_; }
	QPushButton *button(QString const& name) const;

	void Replace();
	/// Take the language list from the dictionaries that are there now.
	void RefreshLanguages();
	/// Called when the walk is over; the dialog shows the same text itself.
	std::function<void(QString const& text)> on_finished;

private:
	bool CheckLine(int row, int start, bool first);
	void SetWord(std::string const& word);
	void ChangeLanguage();
	QPushButton *Add(QString const& name, QString const& label, std::function<void()> action);

	subbl::Document &doc_;
	subbl::SpellChecker *checker_ = nullptr;   ///< the window's shared checker
	std::map<std::string, std::string> auto_replace_;
	std::set<std::string> auto_ignore_;
	QStringList codes_;
	int row_ = 0, start_row_ = 0;
	size_t word_start_ = 0, word_length_ = 0;
	bool looped_ = false, walked_ = false;
	QLineEdit *word_ = nullptr, *replace_ = nullptr;
	QListWidget *suggestions_ = nullptr;
	QComboBox *language_ = nullptr;
	QLabel *status_ = nullptr;
	QCheckBox *skip_comments_ = nullptr, *skip_uppercase_ = nullptr;
	QList<QPushButton *> buttons_;
};

}
