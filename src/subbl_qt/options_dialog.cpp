#include "options_dialog.h"

#include "i18n.h"

#include <algorithm>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QListWidget>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace subbl_qt {

OptionsDialog::OptionsDialog(int scroll_step, bool soft_line_break, QWidget *parent) : QDialog(parent) {
	setWindowTitle(T("Options"));
	setObjectName("optionsDialog");

	auto *pages = new QListWidget;
	pages->setObjectName("optionsPages");
	pages->addItem(T("Interface"));
	pages->setMaximumWidth(160);

	scroll_ = new QSpinBox;
	scroll_->setObjectName("scrollSpeed");
	scroll_->setRange(20, 2000);
	scroll_->setSingleStep(20);
	scroll_->setSuffix(" px");
	scroll_->setValue(scroll_step);
	scroll_->setToolTip(T("How far the screen scrolls for one step of the mouse wheel"));

	auto *interface_page = new QWidget;
	auto *form = new QFormLayout(interface_page);
	form->addRow(T("Screen scroll speed (per mouse wheel step)"), scroll_);

	zoom_ = new QComboBox;
	zoom_->setObjectName("defaultZoom");
	for (int i = 1; i <= 24; ++i) zoom_->addItem(QString::number(i * 12.5, 'g', 4) + "%");
	zoom_->setCurrentIndex(kDefaultZoomIndex);
	form->addRow(T("Default Zoom"), zoom_);

	// Aegisub option "Subtitle/Edit Box/Soft Line Break".
	soft_ = new QCheckBox(T("Shift+Enter adds \\n"));
	soft_->setObjectName("softLineBreak");
	soft_->setChecked(soft_line_break);
	form->addRow(soft_);

	auto *stack = new QStackedWidget;
	stack->addWidget(interface_page);
	pages->setCurrentRow(0);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto *row = new QHBoxLayout;
	row->addWidget(pages);
	row->addWidget(stack, 1);
	auto *layout = new QVBoxLayout(this);
	layout->addLayout(row, 1);
	layout->addWidget(buttons);
}

int OptionsDialog::ScrollStep() const { return scroll_->value(); }
void OptionsDialog::SetDefaultZoomIndex(int index) { zoom_->setCurrentIndex(std::clamp(index, 0, zoom_->count() - 1)); }
int OptionsDialog::DefaultZoomIndex() const { return zoom_->currentIndex(); }
bool OptionsDialog::SoftLineBreak() const { return soft_->isChecked(); }

}
