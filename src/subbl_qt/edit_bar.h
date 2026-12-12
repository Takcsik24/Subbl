// Aegisub's controls around the edit box (subs_edit_box.cpp): the fields of the line being edited, the
// tag buttons, and the row that comes up with Show Original.
// Left out, on the owner's list: the start, end and duration boxes, the Time/Frame choice and the
// character counter, all of which need timings Subbl has none of (requirements section 13).
#pragma once
#include <QWidget>

#include <functional>

#include <libaegisub/color.h>

class QCheckBox;
class QComboBox;
class QPushButton;
class QSpinBox;
class QHBoxLayout;

namespace subbl_qt {

class EditBar : public QWidget {
public:
	explicit EditBar(QWidget *parent = nullptr);

	/// What a line holds, as the bar shows it.
	struct Fields {
		bool comment = false;
		QString style;
		QString actor;
		QString effect;
		int layer = 0;
		int margin[3] = {0, 0, 0};
	};

	/// Show a line's fields, or grey the bar out when there is no line.
	void ShowFields(Fields const &fields, bool enabled);
	Fields const &Shown() const { return shown_; }
	/// The styles to choose from, and the actors and effects already used in the script.
	void SetChoices(QStringList const &styles, QStringList const &actors, QStringList const &effects);
	/// Aegisub's colour buttons are fixed icons; with no icon set yet, Subbl's show the style's colours.
	void SetColours(agi::Color const colours[4]);
	/// Show or hide the row of buttons that comes with Show Original (Aegisub's bottom_sizer).
	void ShowOriginalRow(bool shown);

	// What the bar asks for; the main window carries it out on every selected line.
	std::function<void(bool)> on_comment;
	std::function<void(QString)> on_style;
	std::function<void()> on_edit_style;
	std::function<void(QString)> on_actor;
	std::function<void(QString)> on_effect;
	std::function<void(int)> on_layer;
	std::function<void(int which, int value)> on_margin;   ///< 0 left, 1 right, 2 vertical
	std::function<void(int which)> on_toggle_style;        ///< 0 bold, 1 italic, 2 underline, 3 strikeout
	std::function<void()> on_font;
	std::function<void(int which)> on_colour;              ///< 0 primary, 1 secondary, 2 outline, 3 shadow
	std::function<void(bool)> on_show_original;
	std::function<void()> on_next_line;                    ///< Aegisub's tick: commit and go on
	std::function<void()> on_revert;
	std::function<void()> on_clear;
	std::function<void()> on_clear_text;
	std::function<void()> on_insert_original;

	QCheckBox *commentBox() const { return comment_; }
	QComboBox *styleBox() const { return style_; }
	QPushButton *styleEditButton() const { return style_edit_; }
	QComboBox *actorBox() const { return actor_; }
	QComboBox *effectBox() const { return effect_; }
	QSpinBox *layerSpin() const { return layer_; }
	QSpinBox *marginSpin(int which) const { return margin_[which]; }
	QPushButton *styleButton(int which) const { return style_buttons_[which]; }
	QPushButton *fontButton() const { return font_; }
	QPushButton *colourButton(int which) const { return colour_[which]; }
	QPushButton *nextLineButton() const { return next_line_; }
	QCheckBox *showOriginalBox() const { return show_original_; }
	QWidget *originalRow() const { return original_row_; }
	QPushButton *revertButton() const { return revert_; }
	QPushButton *clearButton() const { return clear_; }
	QPushButton *clearTextButton() const { return clear_text_; }
	QPushButton *insertOriginalButton() const { return insert_original_; }

protected:
	/// Aegisub puts the buttons on the fields' own row when there is room for both (OnSize).
	void resizeEvent(QResizeEvent *event) override;

private:
	/// Move `moved` between the row it shares when wide and the row of its own when narrow.
	/// `insert_at` is where the group goes in the shared row; -1 appends it.
	void Reflow(QWidget *moved, QHBoxLayout *shared, QHBoxLayout *own, int needed, bool &split,
	            int stretch = 0, int insert_at = -1);

private:
	QCheckBox *comment_ = nullptr;
	QComboBox *style_ = nullptr;
	QPushButton *style_edit_ = nullptr;
	QComboBox *actor_ = nullptr;
	QComboBox *effect_ = nullptr;
	QSpinBox *layer_ = nullptr;
	QSpinBox *margin_[3] = {nullptr, nullptr, nullptr};
	QPushButton *style_buttons_[4] = {nullptr, nullptr, nullptr, nullptr};
	QPushButton *font_ = nullptr;
	QPushButton *colour_[4] = {nullptr, nullptr, nullptr, nullptr};
	QPushButton *next_line_ = nullptr;
	QCheckBox *show_original_ = nullptr;
	QWidget *fields_ = nullptr;         ///< the layer and the margins, so the row's spare space stays right
	QWidget *names_ = nullptr;          ///< the actor and the effect, together so they can move as one
	QWidget *buttons_ = nullptr;        ///< Aegisub's middle_right_sizer, moved between the two rows
	QHBoxLayout *top_row_ = nullptr;
	QHBoxLayout *names_row_ = nullptr;  ///< where the actor and effect go when the panel is narrow
	QHBoxLayout *fields_row_ = nullptr; ///< middle_left_sizer
	QHBoxLayout *button_row_ = nullptr; ///< the row the buttons fall back to when the window is narrow
	QHBoxLayout *show_row_ = nullptr;   ///< where Show Original goes when it does not fit on the row
	bool names_split_ = true;
	bool button_bar_split_ = true;
	bool show_split_ = true;
	QWidget *original_row_ = nullptr;
	QPushButton *revert_ = nullptr, *clear_ = nullptr, *clear_text_ = nullptr, *insert_original_ = nullptr;
	Fields shown_;
	bool loading_ = false;   ///< true while the controls are being filled, so nothing is sent back
};

}
