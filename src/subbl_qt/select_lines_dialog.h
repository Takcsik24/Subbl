// Select Lines, ported from Aegisub's `dialog_selection.cpp`: pick the lines whose field matches
// what is typed, and set, add to, subtract from or intersect with what is selected now.
#pragma once

#include "subbl/search_replace.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QRadioButton;

namespace subbl { class Document; }

namespace subbl_qt {

class SelectLinesDialog : public QDialog {
public:
	explicit SelectLinesDialog(subbl::Document &doc, QWidget *parent = nullptr);

	/// Do what the dialog says, as its Apply and OK buttons do. Returns how many lines came out
	/// selected, or -1 when the expression could not be read.
	int Apply();

private:
	void Save() const;

	subbl::Document &doc_;
	QRadioButton *matches_ = nullptr;
	QRadioButton *does_not_match_ = nullptr;
	QCheckBox *match_case_ = nullptr;
	QLineEdit *text_ = nullptr;
	QComboBox *mode_ = nullptr;
	QComboBox *field_ = nullptr;
	QCheckBox *dialogues_ = nullptr;
	QCheckBox *comments_ = nullptr;
	QComboBox *action_ = nullptr;
};

}
