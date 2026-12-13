#include "edit_box.h"

#include "colours.h"
#include "i18n.h"
#include "syntax_highlighter.h"
#ifdef SUBBL_HUNSPELL
#include "spellcheck_service.h"
#endif

#include <QActionGroup>
#include <QContextMenuEvent>
#include <QLocale>
#include <QMenu>
#include <QTextCursor>

#include <QKeyEvent>
#include <QMimeData>
#include <QFocusEvent>
#include <QFont>
#include <QLabel>
#include <QPalette>
#include <QSettings>

#include <libaegisub/ass/dialogue_parser.h>
#include <libaegisub/calltip_provider.h>

#include <string>

namespace subbl_qt {

EditBox::EditBox(QWidget *parent) : QPlainTextEdit(parent) {
	setTabChangesFocus(true);   // Aegisub: Tab moves the focus instead of typing a tab
	// Aegisub's edit box has no undo stack of its own: every change goes into the document, and Ctrl+Z
	// undoes the document. Qt's own stack would otherwise swallow the keys before the menu sees them.
	setUndoRedoEnabled(false);
	highlighter_ = new SyntaxHighlighter(document());
	ReloadStyle();

	// Aegisub shows the arguments of the tag under the caret while typing (subs_edit_ctrl UpdateCallTip).
	calltip_ = new QLabel(this, Qt::ToolTip);
	calltip_->setTextFormat(Qt::RichText);
	calltip_->setMargin(3);
	calltip_->hide();
	connect(this, &QPlainTextEdit::cursorPositionChanged, this, [this] { UpdateCallTip(); });
	connect(this, &QPlainTextEdit::textChanged, this, [this] { UpdateCallTip(); });
}

bool EditBox::CallTipsEnabled() {
	// Aegisub option "App/Call Tips", off by default as in Aegisub's own default_config.json.
	return QSettings().value("app/call_tips", false).toBool();
}

void EditBox::SetCallTipsEnabled(bool on) { QSettings().setValue("app/call_tips", on); }

QString EditBox::CallTipText() const { return calltip_text_; }

void EditBox::UpdateCallTip() {
	calltip_text_.clear();
	if (!CallTipsEnabled()) {
		calltip_->hide();
		return;
	}
	const QString text = toPlainText();
	const std::string line = text.toStdString();
	// the caret counts UTF-16 units; libaegisub counts bytes
	const size_t pos = size_t(text.left(textCursor().position()).toUtf8().size());
	auto tokens = agi::ass::TokenizeDialogueBody(line);
	const agi::Calltip tip = agi::GetCalltip(tokens, line, pos);
	if (!tip.text) {
		calltip_->hide();
		return;
	}

	calltip_text_ = QString::fromUtf8(tip.text);
	// Aegisub highlights the argument being typed; here it is the bold one.
	const QString before = calltip_text_.left(int(tip.highlight_start)).toHtmlEscaped();
	const QString middle = calltip_text_.mid(int(tip.highlight_start),
	                                         int(tip.highlight_end - tip.highlight_start)).toHtmlEscaped();
	const QString after = calltip_text_.mid(int(tip.highlight_end)).toHtmlEscaped();
	calltip_->setText(middle.isEmpty() ? before + after : before + "<b>" + middle + "</b>" + after);
	calltip_->adjustSize();
	if (!hasFocus()) {
		calltip_->hide();
		return;
	}
	// above the caret, as Scintilla puts it
	const QPoint caret = mapToGlobal(cursorRect().topLeft());
	calltip_->move(caret.x(), caret.y() - calltip_->height());
	calltip_->show();
}

void EditBox::focusOutEvent(QFocusEvent *event) {
	calltip_->hide();
	QPlainTextEdit::focusOutEvent(event);
}

void EditBox::ReloadStyle() {
	// Aegisub option "Subtitle/Edit Box/Font Face" and "Font Size"; an empty face is the system's own.
	QSettings settings;
	const QString face = settings.value("font/edit_box_face").toString();
	// Aegisub's "Subtitle/Edit Box/Font Size" is 10
	const int size = settings.value("font/edit_box_size", 10).toInt();
	QFont chosen = face.isEmpty() ? QPlainTextEdit().font() : QFont(face);
	if (size > 0) chosen.setPointSize(size);
	setFont(chosen);

	// With the highlighting on, the box takes the colours it paints the text with, as Aegisub's does:
	// its syntax colours are made for that background, whatever the rest of the window looks like.
	if (SyntaxHighlighter::Enabled()) {
		QPalette pal = palette();
		pal.setColor(QPalette::Base, colours::Get("Subtitle/Background"));
		pal.setColor(QPalette::Text, colours::Get("Subtitle/Syntax/Normal"));
		setPalette(pal);
	}
	else {
		setPalette(QPalette());
	}
	highlighter_->Reload();
}

void EditBox::SetKaraokeTemplate(bool on) { highlighter_->SetKaraokeTemplate(on); }

bool EditBox::event(QEvent *event) {
	if (event->type() == QEvent::ShortcutOverride) {
		auto *key = static_cast<QKeyEvent *>(event);
		if (key->matches(QKeySequence::Undo) || key->matches(QKeySequence::Redo)) {
			event->ignore();   // not ours: the menu's Undo and Redo work on the document
			return true;
		}
	}
	return QPlainTextEdit::event(event);
}

void EditBox::keyPressEvent(QKeyEvent *event) {
	const int key = event->key();
	// Aegisub: Ctrl+Shift+Space (Alt+Space on macOS) inserts a hard space, \h.
#ifdef Q_OS_MACOS
	const Qt::KeyboardModifiers hard_space = Qt::AltModifier;
#else
	const Qt::KeyboardModifiers hard_space = Qt::ControlModifier | Qt::ShiftModifier;
#endif
	if (key == Qt::Key_Space && (event->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) == hard_space) {
		insertPlainText(QStringLiteral("\\h"));
		event->accept();
		return;
	}
	if (key == Qt::Key_Return || key == Qt::Key_Enter) {
		const auto mods = event->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier);
		if (mods == Qt::ShiftModifier) insertPlainText(soft_line_break ? QStringLiteral("\\n") : QStringLiteral("\\N"));
		else if (mods == 0 && on_commit) on_commit();
		event->accept();
		return;
	}
	QPlainTextEdit::keyPressEvent(event);
}

void EditBox::insertFromMimeData(const QMimeData *source) {
	if (on_paste_lines && source->hasText() && on_paste_lines(source->text())) return;
	// Pasted line breaks become \N so the text stays one ASS line.
	QString text = source->text();
	text.replace(QStringLiteral("\r\n"), QStringLiteral("\\N"));
	text.replace('\n', QStringLiteral("\\N"));
	text.replace('\r', QStringLiteral("\\N"));
	insertPlainText(text);
}

QString EditBox::wordAtCursor() const {
	if (word_length_ <= 0) return {};
	return QString::fromStdString(toPlainText().toStdString().substr(word_start_, word_length_));
}

void EditBox::ReplaceWordAtCursor(QString const &replacement) {
	if (word_length_ <= 0) return;
	std::string text = toPlainText().toStdString();
	if (static_cast<size_t>(word_start_ + word_length_) > text.size()) return;
	text.replace(word_start_, word_length_, replacement.toStdString());
	setPlainText(QString::fromStdString(text));
	// leave the replacement selected, as Aegisub does
	QTextCursor cursor = textCursor();
	cursor.setPosition(QString::fromStdString(text.substr(0, word_start_)).size());
	cursor.setPosition(cursor.position() + replacement.size(), QTextCursor::KeepAnchor);
	setTextCursor(cursor);
	setFocus();
}

QMenu *EditBox::BuildContextMenu(QPoint const &pos) {
	QMenu *menu = createStandardContextMenu(pos);
#ifdef SUBBL_HUNSPELL
	// Aegisub puts the spell checker above the usual entries
	const std::string text = toPlainText().toStdString();
	const int at = static_cast<int>(QString::fromStdString(text)
		.left(cursorForPosition(pos).position()).toUtf8().size());
	word_start_ = word_length_ = 0;
	for (auto const &word : subbl::WordsOfLine(text)) {
		if (at >= static_cast<int>(word.start) && at <= static_cast<int>(word.start + word.length)) {
			word_start_ = static_cast<int>(word.start);
			word_length_ = static_cast<int>(word.length);
			break;
		}
	}
	const QString word = wordAtCursor();
	subbl::SpellChecker *checker = spell::Checker();
	QAction *first = menu->actions().isEmpty() ? nullptr : menu->actions().first();

	QList<QAction *> added;
	auto add = [&](QAction *action) { added << action; };

	if (checker && !word.isEmpty()) {
		const std::string plain = word.toStdString();
		if (checker->CanRemoveWord(plain)) {
			auto *remove = new QAction(T("Remove \"%1\" from dictionary").arg(word), menu);
			remove->setObjectName("spell/remove");
			connect(remove, &QAction::triggered, menu, [this, plain] {
				if (auto *c = spell::Checker()) c->RemoveWord(plain);
			});
			add(remove);
		}
		QStringList suggestions;
		for (auto const &suggestion : checker->Suggestions(plain))
			suggestions << QString::fromStdString(suggestion);

		if (checker->CheckWord(plain)) {
			// a word the dictionary knows: the suggestions go in a submenu, as in Aegisub
			if (suggestions.isEmpty()) {
				auto *none = new QAction(T("No spell checker suggestions"), menu);
				none->setObjectName("spell/none");
				none->setEnabled(false);
				add(none);
			}
			else {
				auto *sub = new QMenu(T("Spell checker suggestions for \"%1\"").arg(word), menu);
				sub->menuAction()->setObjectName("spell/suggestions");
				for (QString const &suggestion : suggestions) {
					QAction *action = sub->addAction(suggestion);
					connect(action, &QAction::triggered, menu,
					        [this, suggestion] { ReplaceWordAtCursor(suggestion); });
				}
				add(sub->menuAction());
			}
		}
		else {
			if (suggestions.isEmpty()) {
				auto *none = new QAction(T("No correction suggestions"), menu);
				none->setObjectName("spell/none");
				none->setEnabled(false);
				add(none);
			}
			for (QString const &suggestion : suggestions) {
				auto *action = new QAction(suggestion, menu);
				action->setObjectName("spell/suggestion");
				connect(action, &QAction::triggered, menu,
				        [this, suggestion] { ReplaceWordAtCursor(suggestion); });
				add(action);
			}
			auto *add_word = new QAction(T("Add \"%1\" to dictionary").arg(word), menu);
			add_word->setObjectName("spell/add");
			add_word->setEnabled(checker->CanAddWord(plain));
			connect(add_word, &QAction::triggered, menu, [plain] {
				if (auto *c = spell::Checker()) c->AddWord(plain);
			});
			add(add_word);
		}
	}

	// the language list, with Disable at the top, as in Aegisub
	QStringList languages = spell::Languages();
	if (!languages.isEmpty()) {
		auto *sub = new QMenu(T("Spell checker language"), menu);
		sub->menuAction()->setObjectName("spell/language");
		auto *group = new QActionGroup(sub);
		const QString current = spell::Language();
		QAction *disable = sub->addAction(T("Disable"));
		disable->setObjectName("spell/language/disable");
		disable->setCheckable(true);
		disable->setChecked(current.isEmpty());
		group->addAction(disable);
		connect(disable, &QAction::triggered, menu, [] { spell::SetLanguage(QString()); });
		for (QString const &language : languages) {
			const QString name = QLocale(language).nativeLanguageName();
			QAction *action = sub->addAction(name.isEmpty() ? language
			                                                : QString("%1 (%2)").arg(name, language));
			action->setCheckable(true);
			action->setChecked(language == current);
			group->addAction(action);
			connect(action, &QAction::triggered, menu, [language] { spell::SetLanguage(language); });
		}
		add(sub->menuAction());
	}

	if (!added.isEmpty()) {
		auto *separator = new QAction(menu);
		separator->setSeparator(true);
		added << separator;
		menu->insertActions(first, added);
	}
#else
	(void)pos;
#endif
	return menu;
}

void EditBox::contextMenuEvent(QContextMenuEvent *event) {
	QMenu *menu = BuildContextMenu(event->pos());
	menu->setAttribute(Qt::WA_DeleteOnClose);
	menu->popup(event->globalPos());
}

}
