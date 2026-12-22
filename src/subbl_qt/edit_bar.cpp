#include "edit_bar.h"

#include "i18n.h"
#include "subbl_qt/icons.h"

#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFont>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLineEdit>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QSizePolicy>
#include <QSpinBox>
#include <QStringList>
#include <QStyle>
#include <QStyleOptionButton>
#include <QVBoxLayout>

namespace subbl_qt {

/// A widget whose contents keep their own width: it gives way while there is room above what the
/// controls need and is cut off at the panel's edge below that, as a wx sizer is. Aegisub squeezes
/// nothing: `subs_edit_box.cpp` sets the panel's minimum to its fitted size and moves one row
/// (OnSize), and anything past the edge is simply not drawn.
class ClippedRow : public QWidget {
public:
	explicit ClippedRow(QWidget *parent = nullptr) : QWidget(parent) {
		inside_ = new QWidget(this);
		setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
	}

	QWidget *Inside() const { return inside_; }

	/// After the contents change shape (a row moved, a row shown), size them again and tell the
	/// panel what the row now needs.
	void Relay() {
		inside_->setGeometry(0, 0, std::max(width(), inside_->minimumSizeHint().width()),
		                     std::max(height(), inside_->minimumSizeHint().height()));
		updateGeometry();
	}

	QSize sizeHint() const override { return inside_->sizeHint(); }
	QSize minimumSizeHint() const override { return QSize(0, inside_->minimumSizeHint().height()); }

protected:
	void resizeEvent(QResizeEvent *event) override {
		QWidget::resizeEvent(event);
		Relay();
	}

	/// The contents lay themselves out, and when they change shape they say so with a LayoutRequest
	/// to this row, which has no layout of its own to hand it to. It has to be heard: when the
	/// buttons move in from the row below, they arrive hidden -- Qt shows a moved widget a moment
	/// later -- so the row first measures itself without them, and only this tells it they are back.
	/// Unheard, the row kept the height it had without them and cut the bottom off the buttons.
	bool event(QEvent *event) override {
		if (event->type() == QEvent::LayoutRequest) Relay();
		return QWidget::event(event);
	}

private:
	QWidget *inside_ = nullptr;
};

namespace {

/// How wide a spin box needs to be for `count` digits, with room for its arrows (Aegisub sizes the
/// margin boxes from their text too, rather than from the widest value they allow).
int Digits(QWidget const *box, int count) {
	return box->fontMetrics().horizontalAdvance(QString(count, QLatin1Char('0'))) + 30;
}

/// A square in the colour the button sets, in place of Aegisub's fixed button_color_* icons.
}

namespace {

const char *const kColourTips[4] = {"Set the primary fill color (\\c) at the cursor position",
                                    "Set the secondary (karaoke) fill color (\\2c) at the cursor position",
                                    "Set the outline color (\\3c) at the cursor position",
                                    "Set the shadow color (\\4c) at the cursor position"};

/// Put the picture on a button of the edit box. Aegisub's edit box asks each command for its icon
/// and draws it at 16 (subs_edit_box.cpp MakeButton), the toolbar's own size setting being the main
/// toolbar's business. A button whose picture was not packed keeps the letter it had, so the row
/// still reads either way.
void WearPicture(QPushButton *button, const char *icon, const char *letter) {
	const QIcon picture = subbl_qt::Icon(icon);
	if (picture.isNull()) {
		button->setText(QString::fromUtf8(letter));
		return;
	}
	button->setIcon(picture);
}

}   // namespace

EditBar::EditBar(QWidget *parent) : QWidget(parent) {
	setObjectName("editBar");
	auto *rows = new QVBoxLayout(this);
	rows->setContentsMargins(0, 0, 0, 0);
	rows->setSpacing(3);   // Aegisub's 3px border between its sizers

	// Each row keeps the width its own controls need and is cut off at the panel's edge, as a wx
	// sizer row is: what the row above has no room for says nothing about this one.
	auto add_row = [&](QHBoxLayout **row) {
		auto *clipped = new ClippedRow;
		*row = new QHBoxLayout(clipped->Inside());
		(*row)->setContentsMargins(0, 0, 0, 0);
		rows->addWidget(clipped);
		return clipped;
	};

	// Aegisub's top row: the comment box, the style with its editor, the actor and the effect.
	top_strip_ = add_row(&top_row_);
	auto *top = top_row_;

	comment_ = new QCheckBox(T("&Comment"));
	comment_->setObjectName("commentBox");
	comment_->setToolTip(T("Comment this line out. Commented lines don't show up on screen."));
	top->addWidget(comment_);

	style_ = new QComboBox;
	style_->setObjectName("styleBox");
	style_->setToolTip(T("Style for this line"));
	style_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	style_->setMinimumWidth(0);
	style_->setSizePolicy(QSizePolicy::Ignored, style_->sizePolicy().verticalPolicy());
	top->addWidget(style_, 2);

	style_edit_ = new QPushButton(T("Edit"));
	style_edit_->setObjectName("styleEditButton");
	style_edit_->setAutoDefault(false);
	top->addWidget(style_edit_);

	// the actor and the effect, on the same row as the style, as Aegisub's top_sizer has them
	actor_ = new QComboBox;
	actor_->setObjectName("actorBox");
	actor_->setEditable(true);
	actor_->setInsertPolicy(QComboBox::NoInsert);
	actor_->lineEdit()->setPlaceholderText(T("Actor"));
	actor_->setToolTip(T("Actor name for this speech. This is only for reference, and is mainly useless."));
	actor_->setMinimumWidth(0);   // a stretched box gives way to nothing, as a wx proportion does
	actor_->setSizePolicy(QSizePolicy::Ignored, actor_->sizePolicy().verticalPolicy());
	top->addWidget(actor_, 2);

	effect_ = new QComboBox;
	effect_->setObjectName("effectBox");
	effect_->setEditable(true);
	effect_->setInsertPolicy(QComboBox::NoInsert);
	effect_->lineEdit()->setPlaceholderText(T("Effect"));
	effect_->setToolTip(T("Effect for this line. This can be used to store extra information for karaoke "
	                      "scripts, or for the effects supported by the renderer."));
	effect_->setMinimumWidth(0);
	effect_->setSizePolicy(QSizePolicy::Ignored, effect_->sizePolicy().verticalPolicy());
	top->addWidget(effect_, 3);

	// Aegisub's middle-left row, without the times: the layer and the margins. They sit in a widget of
	// their own so that the space the row has over is left at its end, as in Aegisub, instead of being
	// shared out between the boxes.
	fields_strip_ = add_row(&fields_row_);
	fields_ = new QWidget;
	auto *fields = new QHBoxLayout(fields_);
	fields->setContentsMargins(0, 0, 0, 0);
	fields_row_->addWidget(fields_);

	layer_ = new QSpinBox;
	layer_->setObjectName("layerSpin");
	layer_->setRange(0, 999);   // as Aegisub's spin control
	layer_->setToolTip(T("Layer number"));
	layer_->setFixedWidth(Digits(layer_, 4));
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
		margin_[i]->setFixedWidth(Digits(margin_[i], 5));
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
	// The pictures Aegisub's own edit box buttons wear (subs_edit_box.cpp MakeButton, which asks each
	// command for its icon at the size it draws them, 16).
	static const char *const kStyleIcons[4] = {"button_bold", "button_italics", "button_underline",
	                                           "button_strikeout"};
	static const char *const kStyleLabels[4] = {"B", "I", "U", "S"};   // if a picture is not packed
	static const char *const kStyleTips[4] = {
	    "Toggle bold (\\b) for the current selection or at the current cursor position",
	    "Toggle italics (\\i) for the current selection or at the current cursor position",
	    "Toggle underline (\\u) for the current selection or at the current cursor position",
	    "Toggle strikeout (\\s) for the current selection or at the current cursor position"};
	for (int i = 0; i < 4; ++i) {
		style_buttons_[i] = new QPushButton;
		style_buttons_[i]->setObjectName(QLatin1String(kStyleNames[i]));
		style_buttons_[i]->setAutoDefault(false);
		style_buttons_[i]->setToolTip(T(kStyleTips[i]));
		WearPicture(style_buttons_[i], kStyleIcons[i], kStyleLabels[i]);
		buttons->addWidget(style_buttons_[i]);
	}

	font_ = new QPushButton;
	font_->setObjectName("fontButton");
	font_->setAutoDefault(false);
	font_->setToolTip(T("Select a font face and size"));
	WearPicture(font_, "button_fontname", "Aa");
	buttons->addWidget(font_);
	buttons->addSpacing(5);

	static const char *const kColourNames[4] = {"primaryColourButton", "secondaryColourButton",
	                                            "outlineColourButton", "shadowColourButton"};
	// The pictures Aegisub's four colour commands give: an AB with the part each colour paints shown
	// in it, rather than the colour in hand.
	static const char *const kColourIcons[4] = {"button_color_one", "button_color_two",
	                                            "button_color_three", "button_color_four"};

	for (int i = 0; i < 4; ++i) {
		colour_[i] = new QPushButton;
		colour_[i]->setObjectName(QLatin1String(kColourNames[i]));
		colour_[i]->setAutoDefault(false);
		colour_[i]->setToolTip(T(kColourTips[i]));
		WearPicture(colour_[i], kColourIcons[i], "");
		buttons->addWidget(colour_[i]);
	}
	buttons->addSpacing(5);

	next_line_ = new QPushButton;
	next_line_->setObjectName("nextLineButton");
	next_line_->setAutoDefault(false);
	next_line_->setToolTip(T("Move to the next line, creating a new one if needed"));
	// Aegisub's own tick: grid/line/next/create wears button_audio_commit there
	WearPicture(next_line_, "button_audio_commit", "\xE2\x9C\x93");
	buttons->addWidget(next_line_);
	buttons->addSpacing(10);   // Aegisub's spacer before what follows the tick

	// Aegisub keeps this at the end of the button row (middle_right_sizer), so it moves with it
	show_original_ = new QCheckBox(T("Show Original"));
	show_original_->setObjectName("showOriginalBox");
	show_original_->setToolTip(T("Show the contents of the subtitle line when it was first selected above "
	                             "the edit box. This is sometimes useful when editing subtitles or "
	                             "translating subtitles into another language."));
	buttons->addWidget(show_original_);
	SetIconSize(QSettings().value("app/edit_bar_icon_size", 16).toInt());

	buttons->addStretch(1);

	button_strip_ = add_row(&button_row_);
	button_row_->addWidget(buttons_);

	// The row Aegisub keeps under the edit box and shows with Show Original. The main window puts it
	// there, since the edit box sits between the two.
	auto *original = new ClippedRow;
	original_row_ = original;
	auto *original_buttons = new QHBoxLayout(original->Inside());
	original_buttons->setContentsMargins(0, 0, 0, 0);
	auto make_button = [&](char const *name, QString const &text) {
		auto *button = new QPushButton(text);
		button->setObjectName(QLatin1String(name));
		button->setAutoDefault(false);
		original_buttons->addWidget(button);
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
	original_buttons->addStretch(1);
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

void EditBar::SetIconSize(int size) {
	// The buttons that wear pictures are sized to them, and the button is as wide as the picture plus
	// the room a button leaves round one -- at 16, Aegisub's own size, that is the 28 and 32 the
	// buttons were before any of this was asked for.
	const QSize wanted(size, size);
	QPushButton *const wearing[] = {style_buttons_[0], style_buttons_[1], style_buttons_[2],
	                                style_buttons_[3], font_,             colour_[0],
	                                colour_[1],        colour_[2],        colour_[3],
	                                next_line_};
	int side = size + 12;   // the picture, and the room a plain button leaves round one: 28 at 16
	for (QPushButton *button : wearing) {
		if (button->icon().isNull()) continue;
		button->setIconSize(wanted);
		// What a button keeps for itself round the picture is the style's business, and some styles
		// (Windows's) keep a good deal more than the 12 above. A button too small for its picture
		// does not shrink the picture, it cuts it off, so ask the button what it wants to be.
		button->setMinimumSize(0, 0);
		button->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
		const QSize asks = button->sizeHint();
		side = std::max({side, asks.width(), asks.height()});
		// And make sure of it: measure the room that is left inside a button of that size, and grow
		// it by whatever the picture is still short of.
		for (int tries = 0; tries < 4; ++tries) {
			QStyleOptionButton how;
			how.initFrom(button);
			how.rect = QRect(0, 0, side, side);
			how.icon = button->icon();
			how.iconSize = wanted;
			const QRect room = button->style()->subElementRect(QStyle::SE_PushButtonContents, &how, button);
			const int short_by = std::max(size - room.width(), size - room.height());
			if (short_by <= 0) break;
			side += short_by;
		}
	}
	// Square, and all of a size, as Aegisub's are: its edit box buttons are the bitmap with the
	// button's own border round it, so they come out square whatever the bitmap is.
	for (QPushButton *button : wearing) {
		if (button->icon().isNull()) continue;
		button->setFixedSize(side, side);
	}
	// The row the buttons stand in keeps the size its contents had when it was last laid out, since
	// it lays them out itself to be clipped at the panel's edge rather than squeezed. Tell it they
	// have changed shape, or taller buttons are cut off by a row that stayed the height it was.
	if (buttons_) buttons_->adjustSize();
	if (button_strip_) button_strip_->Relay();
	updateGeometry();
}

void EditBar::SetColours(agi::Color const colours[4]) {
	// The buttons wear Aegisub's own pictures, which say which colour each one sets rather than what
	// that colour is now, so the line's colours only reach the tooltip, where they take nothing away.
	for (int i = 0; i < 4; ++i) {
		const agi::Color &colour = colours[i];
		QString name = QString::asprintf("#%02X%02X%02X", colour.r, colour.g, colour.b);
		if (colour.a) name += QString(" (%1% transparent)").arg(colour.a * 100 / 255);
		colour_[i]->setToolTip(T(kColourTips[i]) + "\n" + name);
	}
}

void EditBar::ShowOriginalRow(bool shown) {
	const bool guard = loading_;
	loading_ = true;
	show_original_->setChecked(shown);
	loading_ = guard;
	original_row_->setVisible(shown);
}

void EditBar::Relay() {
	// the row that gained the buttons and the one that lost them are both a different shape now
	button_strip_->setVisible(button_bar_split_);
	fields_strip_->Relay();
	button_strip_->Relay();
	updateGeometry();
}

void EditBar::resizeEvent(QResizeEvent *event) {
	QWidget::resizeEvent(event);
	// subs_edit_box.cpp OnSize, which moves one row and one row only: the buttons share the fields'
	// row while both fit on it and drop to a row of their own when they do not. The widths are the
	// rows' own minimums, as Aegisub takes them from its sizers, and the two tests are not the same
	// one: that gap is what keeps the row from flicking between the two as the panel is dragged.
	const int available = width();
	const int fields_min = fields_row_->minimumSize().width();
	const int buttons_min = buttons_->minimumSizeHint().width();
	if (button_bar_split_) {
		if (available > fields_min + buttons_min) {
			button_row_->removeWidget(buttons_);
			// after the margins, where Aegisub adds it, and before the room the row has over
			fields_row_->insertWidget(fields_row_->count() - 1, buttons_);
			button_bar_split_ = false;
			Relay();
		}
	} else if (available < fields_min) {
		fields_row_->removeWidget(buttons_);
		button_row_->addWidget(buttons_);
		button_bar_split_ = true;
		Relay();
	}

}

}
