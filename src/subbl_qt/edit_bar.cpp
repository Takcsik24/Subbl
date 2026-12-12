#include "edit_bar.h"

#include "i18n.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFont>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLineEdit>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QStringList>
#include <QVBoxLayout>

namespace subbl_qt {
namespace {

/// The four buttons Show Original brings with it, on one line or two depending on the room there is.
class ButtonRow : public QWidget {
public:
	explicit ButtonRow(QWidget *parent = nullptr) : QWidget(parent) {
		grid_ = new QGridLayout(this);
		grid_->setContentsMargins(0, 0, 0, 0);
	}

	void Add(QPushButton *button) {
		buttons_.push_back(button);
		Lay(columns_);
	}

protected:
	void resizeEvent(QResizeEvent *event) override {
		QWidget::resizeEvent(event);
		int needed = 0;
		for (QPushButton *button : buttons_) needed += button->sizeHint().width() + 6;
		Lay(width() >= needed ? int(buttons_.size()) : 2);
	}

private:
	void Lay(int columns) {
		if (columns < 1) columns = 1;
		if (columns == columns_ && grid_->count() == int(buttons_.size())) return;
		columns_ = columns;
		while (QLayoutItem *item = grid_->takeAt(0)) delete item;
		for (int i = 0; i < int(buttons_.size()); ++i)
			grid_->addWidget(buttons_[size_t(i)], i / columns, i % columns);
	}

	QGridLayout *grid_ = nullptr;
	std::vector<QPushButton *> buttons_;
	int columns_ = 4;
};

/// How wide a spin box needs to be for `count` digits, with room for its arrows (Aegisub sizes the
/// margin boxes from their text too, rather than from the widest value they allow).
int Digits(QWidget const *box, int count) {
	return box->fontMetrics().horizontalAdvance(QString(count, QLatin1Char('0'))) + 30;
}

/// A square in the colour the button sets, in place of Aegisub's fixed button_color_* icons.
QIcon Swatch(agi::Color colour) {
	QPixmap pixmap(16, 16);
	pixmap.fill(Qt::transparent);
	QPainter painter(&pixmap);
	painter.setPen(QPen(QColor(0, 0, 0, 160)));
	painter.setBrush(QColor(colour.r, colour.g, colour.b, 255 - colour.a));
	painter.drawRect(1, 1, 13, 13);
	return QIcon(pixmap);
}

}

EditBar::EditBar(QWidget *parent) : QWidget(parent) {
	setObjectName("editBar");
	auto *rows = new QVBoxLayout(this);
	rows->setContentsMargins(0, 0, 0, 0);
	rows->setSpacing(3);   // Aegisub's 3px border between its sizers

	// Aegisub's top row: the comment box, the style with its editor, the actor and the effect.
	top_row_ = new QHBoxLayout;
	top_row_->setContentsMargins(0, 0, 0, 0);
	rows->addLayout(top_row_);
	auto *top = top_row_;

	comment_ = new QCheckBox(T("&Comment"));
	comment_->setObjectName("commentBox");
	comment_->setToolTip(T("Comment this line out. Commented lines don't show up on screen."));
	top->addWidget(comment_);

	style_ = new QComboBox;
	style_->setObjectName("styleBox");
	style_->setToolTip(T("Style for this line"));
	style_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	style_->setMinimumWidth(80);
	top->addWidget(style_, 2);

	style_edit_ = new QPushButton(T("Edit"));
	style_edit_->setObjectName("styleEditButton");
	style_edit_->setAutoDefault(false);
	top->addWidget(style_edit_);

	// the actor and the effect, which fall to a line of their own when there is no room beside the style
	names_ = new QWidget;
	auto *names = new QHBoxLayout(names_);
	names->setContentsMargins(0, 0, 0, 0);
	names->setSpacing(3);

	actor_ = new QComboBox;
	actor_->setObjectName("actorBox");
	actor_->setEditable(true);
	actor_->setInsertPolicy(QComboBox::NoInsert);
	actor_->lineEdit()->setPlaceholderText(T("Actor"));
	actor_->setToolTip(T("Actor name for this speech. This is only for reference, and is mainly useless."));
	actor_->setMinimumWidth(80);
	names->addWidget(actor_, 2);

	effect_ = new QComboBox;
	effect_->setObjectName("effectBox");
	effect_->setEditable(true);
	effect_->setInsertPolicy(QComboBox::NoInsert);
	effect_->lineEdit()->setPlaceholderText(T("Effect"));
	effect_->setToolTip(T("Effect for this line. This can be used to store extra information for karaoke "
	                      "scripts, or for the effects supported by the renderer."));
	effect_->setMinimumWidth(70);
	names->addWidget(effect_, 3);

	names_row_ = new QHBoxLayout;
	names_row_->setContentsMargins(0, 0, 0, 0);
	rows->addLayout(names_row_);
	names_row_->addWidget(names_);

	// Aegisub's middle-left row, without the times: the layer and the margins. They sit in a widget of
	// their own so that the space the row has over is left at its end, as in Aegisub, instead of being
	// shared out between the boxes.
	fields_row_ = new QHBoxLayout;
	fields_row_->setContentsMargins(0, 0, 0, 0);
	rows->addLayout(fields_row_);
	fields_ = new QWidget;
	auto *fields = new QHBoxLayout(fields_);
	fields->setContentsMargins(0, 0, 0, 0);
	fields_row_->addWidget(fields_);

	layer_ = new QSpinBox;
	layer_->setObjectName("layerSpin");
	layer_->setRange(0, 999);   // as Aegisub's spin control
	layer_->setToolTip(T("Layer number"));
	layer_->setMaximumWidth(Digits(layer_, 4));
	fields->addWidget(layer_);
	fields->addSpacing(5);

	static const char *const kMarginNames[3] = {"marginLeft", "marginRight", "marginVert"};
	static const char *const kMarginTips[3] = {"Left Margin (0 = default from style)",
	                                           "Right Margin (0 = default from style)",
	                                           "Vertical Margin (0 = default from style)"};
	for (int i = 0; i < 3; ++i) {
		margin_[i] = new QSpinBox;
		margin_[i]->setObjectName(QLatin1String(kMarginNames[i]));
		margin_[i]->setRange(-9999, 99999);   // the range Aegisub clamps a typed margin to
		margin_[i]->setAlignment(Qt::AlignCenter);
		margin_[i]->setToolTip(T(kMarginTips[i]));
		margin_[i]->setMaximumWidth(Digits(margin_[i], 5));
		fields->addWidget(margin_[i]);
	}
	fields_row_->addSpacing(5);
	fields_row_->addStretch(1);   // what the row has over stays here, between the buttons and the box

	// Aegisub's middle-right row: the tag buttons, the tick, and Show Original.
	buttons_ = new QWidget;
	auto *buttons = new QHBoxLayout(buttons_);
	buttons->setContentsMargins(0, 0, 0, 0);
	buttons->setSpacing(1);

	static const char *const kStyleNames[4] = {"boldButton", "italicButton", "underlineButton",
	                                           "strikeoutButton"};
	static const char *const kStyleLabels[4] = {"B", "I", "U", "S"};
	static const char *const kStyleTips[4] = {
	    "Toggle bold (\\b) for the current selection or at the current cursor position",
	    "Toggle italics (\\i) for the current selection or at the current cursor position",
	    "Toggle underline (\\u) for the current selection or at the current cursor position",
	    "Toggle strikeout (\\s) for the current selection or at the current cursor position"};
	for (int i = 0; i < 4; ++i) {
		style_buttons_[i] = new QPushButton(QLatin1String(kStyleLabels[i]));
		style_buttons_[i]->setObjectName(QLatin1String(kStyleNames[i]));
		style_buttons_[i]->setAutoDefault(false);
		style_buttons_[i]->setToolTip(T(kStyleTips[i]));
		style_buttons_[i]->setMaximumWidth(28);
		QFont face = style_buttons_[i]->font();
		if (i == 0) face.setBold(true);
		if (i == 1) face.setItalic(true);
		if (i == 2) face.setUnderline(true);
		if (i == 3) face.setStrikeOut(true);
		style_buttons_[i]->setFont(face);
		buttons->addWidget(style_buttons_[i]);
	}

	font_ = new QPushButton(QString::fromUtf8("Aa"));
	font_->setObjectName("fontButton");
	font_->setAutoDefault(false);
	font_->setMaximumWidth(32);
	font_->setToolTip(T("Select a font face and size"));
	buttons->addWidget(font_);
	buttons->addSpacing(5);

	static const char *const kColourNames[4] = {"primaryColourButton", "secondaryColourButton",
	                                            "outlineColourButton", "shadowColourButton"};
	static const char *const kColourTips[4] = {"Set the primary fill color (\\c) at the cursor position",
	                                           "Set the secondary (karaoke) fill color (\\2c) at the cursor position",
	                                           "Set the outline color (\\3c) at the cursor position",
	                                           "Set the shadow color (\\4c) at the cursor position"};
	for (int i = 0; i < 4; ++i) {
		colour_[i] = new QPushButton;
		colour_[i]->setObjectName(QLatin1String(kColourNames[i]));
		colour_[i]->setAutoDefault(false);
		colour_[i]->setMaximumWidth(28);
		colour_[i]->setToolTip(T(kColourTips[i]));
		buttons->addWidget(colour_[i]);
	}
	buttons->addSpacing(5);

	next_line_ = new QPushButton(QString::fromUtf8("\xE2\x9C\x93"));   // a tick, as Aegisub's button is
	next_line_->setObjectName("nextLineButton");
	next_line_->setAutoDefault(false);
	next_line_->setMaximumWidth(32);
	next_line_->setToolTip(T("Move to the next line, creating a new one if needed"));
	buttons->addWidget(next_line_);
	buttons->addStretch(1);

	// Aegisub keeps this at the end of the button row; Subbl's edit panel is narrower, so it gets a line
	show_original_ = new QCheckBox(T("Show Original"));
	show_original_->setObjectName("showOriginalBox");
	show_original_->setToolTip(T("Show the contents of the subtitle line when it was first selected above "
	                             "the edit box. This is sometimes useful when editing subtitles or "
	                             "translating subtitles into another language."));

	button_row_ = new QHBoxLayout;
	button_row_->setContentsMargins(0, 0, 0, 0);
	rows->addLayout(button_row_);
	button_row_->addWidget(buttons_);
	show_row_ = new QHBoxLayout;
	show_row_->setContentsMargins(0, 0, 0, 0);
	rows->addLayout(show_row_);
	show_row_->addWidget(show_original_);

	// The row Aegisub keeps under the edit box and shows with Show Original. The main window puts it
	// there, since the edit box sits between the two.
	auto *original = new ButtonRow(this);
	original_row_ = original;
	auto make_button = [&](char const *name, QString const &text) {
		auto *button = new QPushButton(text);
		button->setObjectName(QLatin1String(name));
		button->setAutoDefault(false);
		original->Add(button);
		return button;
	};
	revert_ = make_button("revertButton", T("Revert"));
	revert_->setToolTip(T("Revert the active line to its initial state (shown in the upper editor)"));
	clear_ = make_button("clearButton", T("Clear"));
	clear_->setToolTip(T("Clear the current line's text"));
	clear_text_ = make_button("clearTextButton", T("Clear Text"));
	clear_text_->setToolTip(T("Clear the current line's text, leaving override tags"));
	insert_original_ = make_button("insertOriginalButton", T("Insert Original"));
	insert_original_->setToolTip(T("Insert the original line text at the cursor"));
	original_row_->setVisible(false);

	connect(comment_, &QCheckBox::toggled, this, [this](bool on) {
		if (!loading_ && on_comment) on_comment(on);
	});
	connect(style_, &QComboBox::currentTextChanged, this, [this](QString const &text) {
		if (!loading_ && on_style && !text.isEmpty()) on_style(text);
	});
	connect(style_edit_, &QPushButton::clicked, this, [this] { if (on_edit_style) on_edit_style(); });
	// the text of an editable box lands on the line when it is left or Enter is pressed, as in Aegisub
	connect(actor_->lineEdit(), &QLineEdit::editingFinished, this, [this] {
		if (!loading_ && on_actor && actor_->currentText() != shown_.actor) on_actor(actor_->currentText());
	});
	connect(actor_, &QComboBox::activated, this, [this](int) {
		if (!loading_ && on_actor) on_actor(actor_->currentText());
	});
	connect(effect_->lineEdit(), &QLineEdit::editingFinished, this, [this] {
		if (!loading_ && on_effect && effect_->currentText() != shown_.effect) on_effect(effect_->currentText());
	});
	connect(effect_, &QComboBox::activated, this, [this](int) {
		if (!loading_ && on_effect) on_effect(effect_->currentText());
	});
	connect(layer_, &QSpinBox::valueChanged, this, [this](int value) {
		if (!loading_ && on_layer) on_layer(value);
	});
	for (int i = 0; i < 3; ++i)
		connect(margin_[i], &QSpinBox::valueChanged, this, [this, i](int value) {
			if (!loading_ && on_margin) on_margin(i, value);
		});
	for (int i = 0; i < 4; ++i) {
		connect(style_buttons_[i], &QPushButton::clicked, this, [this, i] {
			if (on_toggle_style) on_toggle_style(i);
		});
		connect(colour_[i], &QPushButton::clicked, this, [this, i] { if (on_colour) on_colour(i); });
	}
	connect(font_, &QPushButton::clicked, this, [this] { if (on_font) on_font(); });
	connect(next_line_, &QPushButton::clicked, this, [this] { if (on_next_line) on_next_line(); });
	connect(show_original_, &QCheckBox::toggled, this, [this](bool on) {
		if (!loading_ && on_show_original) on_show_original(on);
	});
	connect(revert_, &QPushButton::clicked, this, [this] { if (on_revert) on_revert(); });
	connect(clear_, &QPushButton::clicked, this, [this] { if (on_clear) on_clear(); });
	connect(clear_text_, &QPushButton::clicked, this, [this] { if (on_clear_text) on_clear_text(); });
	connect(insert_original_, &QPushButton::clicked, this, [this] {
		if (on_insert_original) on_insert_original();
	});

	const agi::Color defaults[4] = {agi::Color(255, 255, 255), agi::Color(255, 0, 0),
	                                agi::Color(0, 0, 0), agi::Color(0, 0, 0)};
	SetColours(defaults);
	ShowFields({}, false);
}

void EditBar::ShowFields(Fields const &fields, bool enabled) {
	loading_ = true;
	shown_ = fields;
	comment_->setChecked(fields.comment);
	if (!fields.style.isEmpty() && style_->findText(fields.style) < 0) style_->addItem(fields.style);
	style_->setCurrentText(fields.style);
	actor_->setCurrentText(fields.actor);
	effect_->setCurrentText(fields.effect);
	layer_->setValue(fields.layer);
	for (int i = 0; i < 3; ++i) margin_[i]->setValue(fields.margin[i]);
	loading_ = false;

	QWidget *const controls[] = {comment_, style_,         style_edit_,     actor_,
	                             effect_, layer_,          margin_[0],      margin_[1],
	                             margin_[2], style_buttons_[0], style_buttons_[1], style_buttons_[2],
	                             style_buttons_[3], font_, colour_[0],      colour_[1],
	                             colour_[2], colour_[3],   next_line_,      original_row_};
	for (QWidget *control : controls) control->setEnabled(enabled);
}

void EditBar::SetChoices(QStringList const &styles, QStringList const &actors, QStringList const &effects) {
	loading_ = true;
	auto fill = [](QComboBox *box, QStringList const &items) {
		const QString keep = box->currentText();
		box->clear();
		box->addItems(items);
		box->setCurrentText(keep);
	};
	fill(style_, styles);
	fill(actor_, actors);
	fill(effect_, effects);
	loading_ = false;
}

void EditBar::SetColours(agi::Color const colours[4]) {
	for (int i = 0; i < 4; ++i) colour_[i]->setIcon(Swatch(colours[i]));
}

void EditBar::ShowOriginalRow(bool shown) {
	const bool guard = loading_;
	loading_ = true;
	show_original_->setChecked(shown);
	loading_ = guard;
	original_row_->setVisible(shown);
}

void EditBar::Reflow(QWidget *moved, QHBoxLayout *shared, QHBoxLayout *own, int needed, bool &split,
                     int stretch, int insert_at) {
	// Aegisub's OnSize: a group shares the row above while both fit, and drops to its own when it does not
	const int wanted = moved->sizeHint().width();
	if (split && width() > needed + wanted + 6) {
		own->removeWidget(moved);
		if (insert_at < 0) shared->addWidget(moved, stretch);
		else shared->insertWidget(insert_at, moved, stretch);
		split = false;
	}
	else if (!split && width() < needed + wanted + 6) {
		shared->removeWidget(moved);
		own->addWidget(moved);
		split = true;
	}
}

void EditBar::resizeEvent(QResizeEvent *event) {
	QWidget::resizeEvent(event);
	// the actor and the effect keep Aegisub's own share of the row (2 and 3, against the style's 2)
	Reflow(names_, top_row_, names_row_,
	       comment_->sizeHint().width() + style_->minimumWidth() + style_edit_->sizeHint().width()
	           + top_row_->spacing() * 3,
	       names_split_, 5);
	const int fields = fields_->sizeHint().width() + 10;
	Reflow(buttons_, fields_row_, button_row_, fields, button_bar_split_, 0, 1);   // right after the boxes
	// Aegisub has Show Original at the end of that row; it only drops to its own line when space runs out
	Reflow(show_original_, fields_row_, show_row_, fields + buttons_->sizeHint().width(), show_split_);
}

}
