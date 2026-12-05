// Options window (Aegisub layout: a list of pages on the left). One page so far: Interface.
#pragma once
#include <QDialog>

class QSpinBox;

namespace subbl_qt {

class OptionsDialog : public QDialog {
public:
	explicit OptionsDialog(int scroll_step, QWidget *parent = nullptr);
	int ScrollStep() const;
	QSpinBox *scrollSpin() const { return scroll_; }

	static constexpr int kDefaultScrollStep = 240;

private:
	QSpinBox *scroll_ = nullptr;
};

}
