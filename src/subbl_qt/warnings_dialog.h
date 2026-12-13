// What is wrong with the project, line by line (requirements section 11). It opens before a save or
// an export, so there is something to say yes or no to, and after a fit, where there is only the list
// to read.
#pragma once
#include "subbl/warnings.h"

#include <QDialog>
#include <QString>

#include <functional>
#include <vector>

class QPushButton;
class QTreeWidget;

namespace subbl_qt {

class WarningsDialog : public QDialog {
public:
	enum class Moment {
		Save,     ///< the first button saves anyway
		Export,   ///< it exports anyway
		Review,   ///< nothing is waiting on the answer: it just closes
	};

	WarningsDialog(std::vector<subbl::LineWarning> const& warnings, Moment moment, QWidget *parent = nullptr);

	/// True when the person asked for the tags to be taken off. The dialog is accepted either way, so
	/// a save or an export carries on afterwards.
	bool RemoveTags() const { return remove_tags_; }
	/// Called with a 0-based row when the person picks a line to go to.
	void OnGoToLine(std::function<void(int)> handler) { go_to_ = std::move(handler); }

	/// One line of the list, as the dialog writes it: "Animated tags (\move); the bubble has no text line".
	static QString ReasonsText(subbl::LineWarning const& warning, QString const& separator = "; ");

	QTreeWidget *list() const { return list_; }
	QPushButton *goToButton() const { return go_to_button_; }
	QPushButton *removeButton() const { return remove_button_; }
	QPushButton *continueButton() const { return continue_button_; }

private:
	void GoToSelected();

	std::vector<subbl::LineWarning> warnings_;
	std::function<void(int)> go_to_;
	bool remove_tags_ = false;
	QTreeWidget *list_ = nullptr;
	QPushButton *go_to_button_ = nullptr, *remove_button_ = nullptr, *continue_button_ = nullptr;
};

}
