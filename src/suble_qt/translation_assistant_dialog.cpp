#include "translation_assistant_dialog.h"

#include "icons.h"

#include "i18n.h"
#include "suble/document.h"

#include "ass_dialogue.h"

#include <libaegisub/unicode.h>

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QVBoxLayout>

namespace suble_qt {

namespace {

bool IsWhitespace(std::string const &text) {
	return agi::unicode::is_whitespace(text);
}

}

TranslationAssistantDialog::TranslationAssistantDialog(suble::Document &doc, QWidget *parent)
: QDialog(parent), doc_(doc) {
	setWindowTitle(T("Translation Assistant"));
	setWindowIcon(Icon("translation_toolbutton"));   // as Aegisub's dialog_translation.cpp: SetIcons(GETICONS(translation_toolbutton))
	setObjectName("translationAssistant");

	auto *original_box = new QGroupBox(T("Original"), this);
	line_number_ = new QLabel(original_box);
	line_number_->setObjectName("lineNumber");
	original_ = new QPlainTextEdit(original_box);
	original_->setObjectName("originalText");
	original_->setReadOnly(true);
	original_->setMinimumSize(150, 40);
	auto *original_lay = new QVBoxLayout(original_box);
	original_lay->addWidget(line_number_);
	original_lay->addWidget(original_, 1);

	auto *translation_box = new QGroupBox(T("Translation"), this);
	translation_ = new QPlainTextEdit(translation_box);
	translation_->setObjectName("translationText");
	translation_->setMinimumSize(150, 40);
	auto *translation_lay = new QVBoxLayout(translation_box);
	translation_lay->addWidget(translation_);

	auto *keys_box = new QGroupBox(T("Keys"), this);
	auto *keys = new QGridLayout;
	static const char *const kKeys[][2] = {{"Accept changes", "Enter"}, {"Preview changes", "F8"},
	                                       {"Previous line", "Up"}, {"Next line", "Down"},
	                                       {"Insert original", "Insert"}, {"Insert a line break (\\N)", "Shift+Enter"}};
	for (int i = 0; i < 6; ++i) {
		keys->addWidget(new QLabel(T(kKeys[i][0]), keys_box), i, 0);
		keys->addWidget(new QLabel(T(kKeys[i][1]), keys_box), i, 1);
	}
	// Aegisub's "Enable preview" seeks the video to the line; Suble shows the page the line is on
	preview_ = new QCheckBox(T("Enable &preview"), keys_box);
	preview_->setObjectName("enablePreview");
	preview_->setChecked(QSettings().value("translation_assistant/preview", true).toBool());
	connect(preview_, &QCheckBox::toggled, this, [this](bool on) {
		QSettings().setValue("translation_assistant/preview", on);
		if (on && on_show_line) on_show_line(row_);
	});
	go_ = new QPushButton(T("&Go to the page of the line"), keys_box);
	go_->setObjectName("goToPage");
	go_->setAutoDefault(false);
	connect(go_, &QPushButton::clicked, this, [this] {
		if (on_show_line) on_show_line(row_);
	});
	auto *keys_lay = new QVBoxLayout(keys_box);
	keys_lay->addLayout(keys);
	keys_lay->addWidget(preview_);
	keys_lay->addWidget(go_);
	keys_lay->addStretch(1);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto *main = new QVBoxLayout(this);
	main->addWidget(original_box, 1);
	main->addWidget(translation_box, 1);
	main->addWidget(keys_box);
	main->addWidget(buttons);

	// Aegisub's size, but the window can be pulled smaller than this
	resize(380, 480);

	on_message = [this](QString const &text) { QMessageBox::information(this, T("Translation Assistant"), text); };

	// the text boxes would swallow Enter and the arrows, so the keys are taken before they get there
	for (QWidget *child : findChildren<QWidget *>()) child->installEventFilter(this);

	row_ = std::max(0, doc_.ActiveRow());
	if (AssDialogue *line = doc_.Line(row_)) blocks_ = line->ParseTags();
	if (blocks_.empty() || BadBlock(0)) {
		if (!NextBlock()) has_work_ = false;
	}
	else
		UpdateDisplay();

	subscription_ = doc_.Subscribe([this](suble::DocumentChange const &change) {
		using K = suble::DocumentChange::Kind;
		if (switching_) return;
		if (change.kind == K::Selection || change.kind == K::LineText || change.kind == K::LineStructure ||
		    change.kind == K::Everything)
			LineChanged();
	});
}

TranslationAssistantDialog::~TranslationAssistantDialog() { doc_.Unsubscribe(subscription_); }

bool TranslationAssistantDialog::BadBlock(size_t index) const {
	// Aegisub: only plain text is translated, and whitespace-only blocks are skipped by default
	if (index >= blocks_.size()) return true;
	AssDialogueBlock *block = blocks_[index].get();
	const bool skip_whitespace = QSettings().value("translation_assistant/skip_whitespace", true).toBool();
	return block->GetType() != AssBlockType::PLAIN || (skip_whitespace && IsWhitespace(block->GetText()));
}

QString TranslationAssistantDialog::BlockText() const {
	if (block_ >= blocks_.size()) return {};
	return QString::fromStdString(blocks_[block_]->GetText());
}

void TranslationAssistantDialog::LineChanged() {
	const int row = doc_.ActiveRow();
	AssDialogue *line = doc_.Line(row);
	if (!line) return;
	row_ = row;
	blocks_ = line->ParseTags();
	block_ = 0;
	if (BadBlock(block_) && !NextBlock()) Finish(T("No more lines to translate."));
	else UpdateDisplay();
}

bool TranslationAssistantDialog::NextBlock() {
	switching_ = true;
	do {
		if (blocks_.empty() || block_ + 1 >= blocks_.size()) {
			if (row_ + 1 >= doc_.LineCount()) { switching_ = false; return false; }
			++row_;
			doc_.SetSelection({row_}, row_);
			AssDialogue *line = doc_.Line(row_);
			if (!line) { switching_ = false; return false; }
			blocks_ = line->ParseTags();
			block_ = 0;
		}
		else
			++block_;
	} while (BadBlock(block_));
	switching_ = false;
	UpdateDisplay();
	return true;
}

bool TranslationAssistantDialog::PrevBlock() {
	switching_ = true;
	do {
		if (block_ == 0) {
			if (row_ <= 0) { switching_ = false; return false; }
			--row_;
			doc_.SetSelection({row_}, row_);
			AssDialogue *line = doc_.Line(row_);
			if (!line || line->ParseTags().empty()) { switching_ = false; return false; }
			blocks_ = line->ParseTags();
			block_ = blocks_.size() - 1;
		}
		else
			--block_;
	} while (BadBlock(block_));
	switching_ = false;
	UpdateDisplay();
	return true;
}

void TranslationAssistantDialog::UpdateDisplay() {
	line_number_->setText(T("Current line: %1/%2").arg(row_ + 1).arg(doc_.LineCount()));
	original_->clear();
	QTextCursor cursor(original_->document());
	QTextCharFormat plain, current;
	plain.setForeground(palette().color(QPalette::Text));
	// Aegisub marks the block being translated in blue; on a dark theme that blue is too dark to read
	const bool dark = palette().color(QPalette::Base).lightness() < 128;
	current.setForeground(dark ? QColor(120, 175, 255) : QColor(10, 60, 200));
	for (size_t i = 0; i < blocks_.size(); ++i)
		cursor.insertText(QString::fromStdString(blocks_[i]->GetText()), i == block_ ? current : plain);
	translation_->clear();
	translation_->setFocus();
	if (preview_->isChecked() && on_show_line) on_show_line(row_);
}

void TranslationAssistantDialog::Commit(bool next) {
	if (block_ >= blocks_.size()) return;
	// Aegisub keeps the line on one line: a line break pasted into the box becomes \N too
	QString value = translation_->toPlainText();
	value.replace("\r\n", "\\N").replace('\r', "\\N").replace('\n', "\\N");
	switching_ = true;
	doc_.Edit();
	AssDialogue *line = doc_.Line(row_);
	if (!line) { switching_ = false; return; }
	*blocks_[block_] = AssDialogueBlockPlain(value.toStdString());
	line->UpdateText(blocks_);
	doc_.Commit("translation assistant", suble::DocumentChange::Kind::LineText, {row_});
	blocks_ = line->ParseTags();
	switching_ = false;
	if (next) {
		if (!NextBlock()) Finish(T("No more lines to translate."));
	}
	else
		UpdateDisplay();
}

void TranslationAssistantDialog::InsertOriginal() {
	translation_->insertPlainText(BlockText());
}

void TranslationAssistantDialog::Finish(QString const &message) {
	if (on_message) on_message(message);
	accept();
}

bool TranslationAssistantDialog::HandleKey(QKeyEvent *event) {
	// Aegisub's "Translation Assistant" keys, with the arrows in place of Page Up and Page Down;
	// Shift+Enter makes a new line in the translation
	switch (event->key()) {
	case Qt::Key_Return:
	case Qt::Key_Enter:
		// Enter always accepts the changes; Shift+Enter puts a line break into the translation
		if (event->modifiers() & Qt::ShiftModifier)
			translation_->insertPlainText("\\N");
		else
			Commit(true);
		return true;
	case Qt::Key_F8:
		Commit(false);
		return true;
	case Qt::Key_Up:
		PrevBlock();
		return true;
	case Qt::Key_Down:
		NextBlock();
		return true;
	case Qt::Key_Insert:
		if (event->modifiers() != Qt::NoModifier) return false;
		InsertOriginal();
		return true;
	default:
		return false;
	}
}

bool TranslationAssistantDialog::eventFilter(QObject *watched, QEvent *event) {
	if (event->type() == QEvent::KeyPress && HandleKey(static_cast<QKeyEvent *>(event))) return true;
	return QDialog::eventFilter(watched, event);
}

void TranslationAssistantDialog::keyPressEvent(QKeyEvent *event) {
	if (!HandleKey(event)) QDialog::keyPressEvent(event);
}

}
