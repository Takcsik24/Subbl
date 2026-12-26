#include "spellcheck_dialog.h"

#include "icons.h"

#include "i18n.h"
#include "custom_words_dialog.h"
#include "dictionary_dialog.h"
#include "spellcheck_service.h"
#include "suble/document.h"

#include "ass_dialogue.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

namespace suble_qt {

namespace {

QString Q(std::string const& s) { return QString::fromStdString(s); }

}

QPushButton *SpellcheckDialog::Add(QString const& name, QString const& label, std::function<void()> action) {
	auto *b = new QPushButton(label, this);
	b->setObjectName(name);
	b->setAutoDefault(false);
	buttons_ << b;
	connect(b, &QPushButton::clicked, this, [action] { action(); });
	return b;
}

QPushButton *SpellcheckDialog::button(QString const& name) const {
	for (auto *b : buttons_) if (b->objectName() == name) return b;
	return nullptr;
}

SpellcheckDialog::SpellcheckDialog(suble::Document &doc, QWidget *parent) : QDialog(parent), doc_(doc) {
	setWindowTitle(T("Spell Checker"));
	setWindowIcon(Icon("spellcheck_toolbutton"));   // as Aegisub's dialog_spellchecker.cpp: SetIcons(GETICONS(spellcheck_toolbutton))
	setObjectName("spellChecker");

	word_ = new QLineEdit(this);
	word_->setObjectName("misspelledWord");
	word_->setReadOnly(true);
	replace_ = new QLineEdit(this);
	replace_->setObjectName("replaceWith");
	suggestions_ = new QListWidget(this);
	suggestions_->setObjectName("suggestions");
	suggestions_->setMinimumSize(220, 120);
	language_ = new QComboBox(this);
	language_->setObjectName("language");

	auto *words = new QGridLayout;
	words->addWidget(new QLabel(T("Misspelled word:"), this), 0, 0);
	words->addWidget(word_, 0, 1);
	words->addWidget(new QLabel(T("Replace with:"), this), 1, 0);
	words->addWidget(replace_, 1, 1);
	words->setColumnStretch(1, 1);

	skip_comments_ = new QCheckBox(T("&Skip Comments"), this);
	skip_comments_->setObjectName("skipComments");
	skip_comments_->setChecked(QSettings().value("spellcheck/skip_comments", true).toBool());
	skip_uppercase_ = new QCheckBox(T("Ignore &UPPERCASE words"), this);
	skip_uppercase_->setObjectName("skipUppercase");
	skip_uppercase_->setChecked(QSettings().value("spellcheck/skip_uppercase", true).toBool());
	connect(skip_comments_, &QCheckBox::toggled, this,
	        [](bool on) { QSettings().setValue("spellcheck/skip_comments", on); });
	connect(skip_uppercase_, &QCheckBox::toggled, this,
	        [](bool on) { QSettings().setValue("spellcheck/skip_uppercase", on); });

	auto *actions = new QVBoxLayout;
	actions->addWidget(skip_comments_);
	actions->addWidget(skip_uppercase_);
	actions->addWidget(Add("replace", T("&Replace"), [this] { Replace(); FindNext(); }));
	actions->addWidget(Add("replaceAll", T("Replace &all"), [this] {
		auto_replace_[word_->text().toStdString()] = replace_->text().toStdString();
		Replace();
		FindNext();
	}));
	actions->addWidget(Add("ignore", T("&Ignore"), [this] { FindNext(); }));
	actions->addWidget(Add("ignoreAll", T("Ignore a&ll"), [this] {
		auto_ignore_.insert(word_->text().toStdString());
		FindNext();
	}));
	actions->addWidget(Add("add", T("Add to &dictionary"), [this] {
		if (checker_) checker_->AddWord(word_->text().toStdString());
		FindNext();
	}));
	actions->addWidget(Add("remove", T("Remove fro&m dictionary"), [this] {
		if (checker_) checker_->RemoveWord(replace_->text().toStdString());
		SetWord(word_->text().toStdString());
	}));
	actions->addWidget(Add("customWords", T("&Words you added..."), [this] {
		CustomWordsDialog dialog(this);
		dialog.exec();
	}));
	actions->addWidget(Add("dictionaries", T("&Dictionaries..."), [this] {
		DictionaryDialog dialog(this);
		dialog.exec();
		RefreshLanguages();
	}));
	actions->addWidget(Add("close", T("Close"), [this] { reject(); }));
	actions->addStretch(1);

	auto *left = new QVBoxLayout;
	left->addWidget(suggestions_, 1);
	left->addWidget(language_);
	auto *bottom = new QHBoxLayout;
	bottom->addLayout(left, 1);
	bottom->addLayout(actions);
	status_ = new QLabel(this);
	status_->setObjectName("spellStatus");
	status_->setWordWrap(true);

	auto *main = new QVBoxLayout(this);
	main->addLayout(words);
	main->addLayout(bottom, 1);
	main->addWidget(status_);

	connect(suggestions_, &QListWidget::currentTextChanged, this,
	        [this](QString const& text) { if (!text.isEmpty()) replace_->setText(text); });
	connect(suggestions_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *) {
		Replace();
		FindNext();
	});
	connect(replace_, &QLineEdit::textChanged, this, [this](QString const& text) {
		button("remove")->setEnabled(checker_ && checker_->CanRemoveWord(text.toStdString()));
	});
	connect(language_, QOverload<int>::of(&QComboBox::activated), this, [this](int) { ChangeLanguage(); });

	RefreshLanguages();
	row_ = start_row_ = std::max(0, doc_.ActiveRow());
	resize(520, 300);
}

void SpellcheckDialog::RefreshLanguages() {
	// the languages with a dictionary; the one in use is picked by the shared checker
	codes_ = spell::Languages();
	{
		QSignalBlocker block(language_);
		language_->clear();
		for (QString const& code : codes_) {
			const QString name = QLocale(code).nativeLanguageName();
			language_->addItem(name.isEmpty() ? code : QString("%1 (%2)").arg(name, code));
		}
	}
	if (codes_.isEmpty()) {
		checker_ = nullptr;
		return;
	}
	int current = codes_.indexOf(spell::Language());
	if (current < 0) current = 0;
	language_->setCurrentIndex(current);
	if (spell::Language().isEmpty() || spell::Language() != codes_[current]) spell::SetLanguage(codes_[current]);
	checker_ = spell::Checker();
}

void SpellcheckDialog::ChangeLanguage() {
	const int index = language_->currentIndex();
	if (index < 0 || index >= codes_.size()) return;
	spell::SetLanguage(codes_[index]);
	checker_ = spell::Checker();
	FindNext();
}

bool SpellcheckDialog::CheckLine(int row, int start, bool) {
	AssDialogue *line = doc_.Line(row);
	if (!line) return false;
	if (line->Comment && skip_comments_->isChecked()) return false;

	std::string text = line->Text.get();
	const bool ignore_uppercase = skip_uppercase_->isChecked();
	bool replaced = false;

	for (auto const& word_at : suble::WordsOfLine(text)) {
		if (static_cast<int>(word_at.start) < start) continue;
		const std::string word = text.substr(word_at.start, word_at.length);
		if (auto_ignore_.count(word) || !checker_ || checker_->CheckWord(word)) continue;
		if (ignore_uppercase && word == QString::fromStdString(word).toUpper().toStdString()) continue;

		auto replacement = auto_replace_.find(word);
		if (replacement == auto_replace_.end()) {
			if (replaced) {
				doc_.Edit();
				doc_.Line(row)->Text = text;
				doc_.Commit("spell check replace", suble::DocumentChange::Kind::LineText, {row});
			}
			row_ = row;
			word_start_ = word_at.start;
			word_length_ = word_at.length;
			doc_.SetSelection({row}, row);
			SetWord(word);
			return true;
		}
		// the person asked for this word to be replaced everywhere
		text.replace(word_at.start, word_at.length, replacement->second);
		replaced = true;
	}
	if (replaced) {
		doc_.Edit();
		doc_.Line(row)->Text = text;
		doc_.Commit("spell check replace", suble::DocumentChange::Kind::LineText, {row});
	}
	return false;
}

bool SpellcheckDialog::FindNext() {
	if (!checker_) return false;
	const int count = doc_.LineCount();
	if (count == 0) return false;

	// the line the person is on may have changed; then the walk starts again from there
	const int active = doc_.ActiveRow();
	if (active >= 0 && active != row_) {
		row_ = start_row_ = active;
		looped_ = false;
	}

	// after the word just handled, then on through the lines, wrapping around to the start line
	const int from = static_cast<int>(word_start_ + word_length_);
	if (CheckLine(row_, from, true)) return true;
	int row = row_;
	while (!looped_ || row != start_row_) {
		if (++row >= count) {
			row = 0;
			looped_ = true;
		}
		word_start_ = word_length_ = 0;
		if (CheckLine(row, 0, false)) return true;
		if (looped_ && row == start_row_) break;
	}

	// Aegisub closes the dialog here; Suble leaves it open so the language and the dictionaries
	// can still be reached, and empties the boxes
	word_->clear();
	replace_->clear();
	suggestions_->clear();
	word_length_ = 0;
	// no message box: the dialog says it itself
	const QString text = walked_ ? T("Suble has finished checking spelling of this script.")
	                             : T("Suble has found no spelling mistakes in this script.");
	status_->setText(text);
	if (on_finished) on_finished(text);
	return false;
}

void SpellcheckDialog::SetWord(std::string const& word) {
	walked_ = true;
	status_->clear();
	word_->setText(Q(word));
	auto suggestions = checker_ ? checker_->Suggestions(word) : std::vector<std::string>();
	{
		QSignalBlocker block(suggestions_);
		suggestions_->clear();
		for (auto const& suggestion : suggestions) suggestions_->addItem(Q(suggestion));
	}
	replace_->setText(suggestions.empty() ? Q(word) : Q(suggestions.front()));
	button("add")->setEnabled(checker_ && checker_->CanAddWord(word));
}

void SpellcheckDialog::Replace() {
	AssDialogue *line = doc_.Line(row_);
	if (!line || word_length_ == 0) return;
	std::string text = line->Text.get();
	if (word_start_ + word_length_ > text.size()) return;
	// only replace when the line still holds the word that was found
	if (text.substr(word_start_, word_length_) != word_->text().toStdString()) return;
	const std::string replacement = replace_->text().toStdString();
	text.replace(word_start_, word_length_, replacement);
	doc_.Edit();
	doc_.Line(row_)->Text = text;
	doc_.Commit("spell check replace", suble::DocumentChange::Kind::LineText, {row_});
	word_length_ = replacement.size();
}

}
