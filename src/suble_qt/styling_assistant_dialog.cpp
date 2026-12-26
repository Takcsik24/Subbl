#include "styling_assistant_dialog.h"

#include "icons.h"

#include "i18n.h"
#include "suble/document.h"

#include "ass_dialogue.h"
#include "ass_file.h"
#include "ass_style.h"

#include <QCheckBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QDialogButtonBox>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

namespace suble_qt {

StylingAssistantDialog::StylingAssistantDialog(suble::Document &doc, QWidget *parent)
: QDialog(parent), doc_(doc) {
	setWindowTitle(T("Styling Assistant"));
	setWindowIcon(Icon("styling_toolbutton"));   // as Aegisub's dialog_styling_assistant.cpp: SetIcons(GETICONS(styling_toolbutton))
	setObjectName("stylingAssistant");

	auto *line_box = new QGroupBox(T("Current line"), this);
	current_line_ = new QPlainTextEdit(line_box);
	current_line_->setObjectName("currentLine");
	current_line_->setReadOnly(true);
	current_line_->setMinimumSize(140, 40);
	auto *line_lay = new QVBoxLayout(line_box);
	line_lay->addWidget(current_line_);

	auto *styles_box = new QGroupBox(T("Styles available"), this);
	style_list_ = new QListWidget(styles_box);
	style_list_->setObjectName("stylesAvailable");
	style_list_->setMinimumSize(110, 70);
	auto *styles_lay = new QVBoxLayout(styles_box);
	styles_lay->addWidget(style_list_);

	auto *set_box = new QGroupBox(T("Set style"), this);
	style_name_ = new QLineEdit(set_box);
	style_name_->setObjectName("setStyle");
	style_name_->setMinimumWidth(120);
	auto *set_lay = new QVBoxLayout(set_box);
	set_lay->addWidget(style_name_);

	// Aegisub lists the keys of the Styling Assistant context next to what they do
	auto *keys_box = new QGroupBox(T("Keys"), this);
	auto *keys = new QGridLayout;
	static const char *const kKeys[][2] = {{"Accept changes", "Enter"}, {"Preview changes", "F8"},
	                                       {"Previous line", "Up"}, {"Next line", "Down"},
	                                       {"Click on list", "Select style"}};
	for (int i = 0; i < 5; ++i) {
		keys->addWidget(new QLabel(T(kKeys[i][0]), keys_box), i, 0);
		keys->addWidget(new QLabel(T(kKeys[i][1]), keys_box), i, 1);
	}
	// Aegisub seeks the video to the line; Suble shows the page the line is on
	follow_ = new QCheckBox(T("&Go to the page of the line"), keys_box);
	follow_->setObjectName("followLine");
	follow_->setChecked(QSettings().value("styling_assistant/follow", true).toBool());
	auto *keys_lay = new QVBoxLayout(keys_box);
	keys_lay->addLayout(keys);
	keys_lay->addWidget(follow_);
	keys_lay->addStretch(1);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto *right = new QVBoxLayout;
	right->addWidget(set_box);
	right->addWidget(keys_box, 1);
	auto *bottom = new QHBoxLayout;
	bottom->addWidget(styles_box, 1);
	bottom->addLayout(right);
	auto *main = new QVBoxLayout(this);
	main->addWidget(line_box);
	main->addLayout(bottom, 1);
	main->addWidget(buttons);

	// Aegisub's size, but the window can be pulled smaller than this
	resize(500, 400);

	connect(style_name_, &QLineEdit::textEdited, this, [this](QString const &) { CompleteName(); });
	connect(style_list_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
		style_name_->setText(item->text());
		Commit(false);
		style_name_->setFocus();
	});
	connect(style_list_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
		style_name_->setText(item->text());
		Commit(true);
		style_name_->setFocus();
	});
	connect(follow_, &QCheckBox::toggled, this, [this](bool on) {
		QSettings().setValue("styling_assistant/follow", on);
		if (on && on_show_line) on_show_line(doc_.ActiveRow());
	});

	// the name box and the list would swallow Enter and the arrows, so the keys are taken first
	for (QWidget *child : findChildren<QWidget *>()) child->installEventFilter(this);

	subscription_ = doc_.Subscribe([this](suble::DocumentChange const &change) {
		using K = suble::DocumentChange::Kind;
		if (change.kind == K::Styles || change.kind == K::Everything) RefreshStyles();
		ActiveLineChanged();
	});
	RefreshStyles();
	ActiveLineChanged();
}

StylingAssistantDialog::~StylingAssistantDialog() { doc_.Unsubscribe(subscription_); }

void StylingAssistantDialog::RefreshStyles() {
	const QString had = style_list_->currentItem() ? style_list_->currentItem()->text() : QString();
	style_list_->clear();
	for (auto const &style : doc_.Ass().Styles) style_list_->addItem(QString::fromStdString(style.name));
	if (!had.isEmpty()) {
		auto found = style_list_->findItems(had, Qt::MatchExactly);
		if (!found.isEmpty()) style_list_->setCurrentItem(found.first());
	}
}

void StylingAssistantDialog::ActiveLineChanged() {
	AssDialogue *line = doc_.Line(doc_.ActiveRow());
	if (!line) return;
	filling_ = true;
	current_line_->setPlainText(QString::fromStdString(line->Text.get()));
	const QString style = QString::fromStdString(line->Style.get());
	style_name_->setText(style);
	style_name_->selectAll();
	style_name_->setPalette(QPalette());
	auto found = style_list_->findItems(style, Qt::MatchExactly);
	if (!found.isEmpty()) style_list_->setCurrentItem(found.first());
	filling_ = false;
	style_name_->setFocus();
	if (follow_->isChecked() && on_show_line) on_show_line(doc_.ActiveRow());
}

void StylingAssistantDialog::CompleteName() {
	if (filling_) return;
	// Aegisub: complete to the first style the typed text could begin, and colour the box red when there is none
	const QString prefix = style_name_->text().left(style_name_->selectionStart() < 0
		? style_name_->text().size() : style_name_->selectionStart()).toLower();
	QPalette palette;
	if (prefix.isEmpty()) {
		style_name_->setPalette(palette);
		return;
	}
	for (int i = 0; i < style_list_->count(); ++i) {
		const QString style = style_list_->item(i)->text();
		if (style.toLower().startsWith(prefix)) {
			QSignalBlocker block(style_name_);
			style_name_->setText(style);
			style_name_->setSelection(prefix.size(), style.size() - prefix.size());
			style_name_->setPalette(palette);
			return;
		}
	}
	const bool dark = palette.color(QPalette::Base).lightness() < 128;
	palette.setColor(QPalette::Base, dark ? QColor(130, 40, 40) : QColor(255, 108, 108));
	style_name_->setPalette(palette);
}

void StylingAssistantDialog::Commit(bool next) {
	AssDialogue *line = doc_.Line(doc_.ActiveRow());
	const std::string name = style_name_->text().toStdString();
	if (!line || !const_cast<AssFile &>(doc_.Ass()).GetStyle(name)) return;   // Aegisub does nothing for a name that is not a style
	if (line->Style.get() != name) {
		doc_.Edit();
		doc_.Line(doc_.ActiveRow())->Style = name;
		doc_.Commit("styling assistant", suble::DocumentChange::Kind::LineText, {doc_.ActiveRow()});
	}
	if (next) GoToLine(1);
}

void StylingAssistantDialog::GoToLine(int delta) {
	const int row = doc_.ActiveRow() + delta;
	if (row < 0 || row >= doc_.LineCount()) return;
	doc_.SetSelection({row}, row);
}

bool StylingAssistantDialog::HandleKey(QKeyEvent *event) {
	// Aegisub's "Styling Assistant" keys, with the arrows in place of Page Up and Page Down
	switch (event->key()) {
	case Qt::Key_Return:
	case Qt::Key_Enter:
		Commit(true);
		return true;
	case Qt::Key_F8:
		Commit(false);
		return true;
	case Qt::Key_Up:
		GoToLine(-1);
		return true;
	case Qt::Key_Down:
		GoToLine(1);
		return true;
	default:
		return false;
	}
}

bool StylingAssistantDialog::eventFilter(QObject *watched, QEvent *event) {
	if (event->type() == QEvent::KeyPress && HandleKey(static_cast<QKeyEvent *>(event))) return true;
	return QDialog::eventFilter(watched, event);
}

void StylingAssistantDialog::keyPressEvent(QKeyEvent *event) {
	if (!HandleKey(event)) QDialog::keyPressEvent(event);
}

}
