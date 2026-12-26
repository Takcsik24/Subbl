#include "properties_dialog.h"

#include "icons.h"

#include "i18n.h"

#include "ass_file.h"

#include <libaegisub/ycbcr.h>

#include <algorithm>

#include <boost/algorithm/string/predicate.hpp>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QIntValidator>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace suble_qt {

PropertiesDialog::PropertiesDialog(AssFile const& ass, QWidget *parent) : QDialog(parent) {
	setWindowTitle(T("Script Properties"));
	setWindowIcon(Icon("properties_toolbutton"));   // as Aegisub's dialog_properties.cpp: SetIcons(GETICONS(properties_toolbutton))
	setObjectName("propertiesDialog");
	auto qs = [](std::string_view s) { return QString::fromUtf8(s.data(), int(s.size())); };

	auto *top = new QGroupBox(T("Script"));
	auto *top_form = new QFormLayout(top);
	auto add = [&](const char *label, const char *key) {
		auto *edit = new QLineEdit(qs(ass.GetScriptInfo(key)));
		edit->setObjectName(QString("prop_") + key);
		top_form->addRow(T(label), edit);
		properties_.emplace_back(key, edit);
	};
	add("Title:", "Title");
	add("Original script:", "Original Script");
	add("Translation:", "Original Translation");
	add("Editing:", "Original Editing");
	add("Timing:", "Original Timing");
	add("Synch point:", "Synch Point");
	add("Updated by:", "Script Updated By");
	add("Update details:", "Update Details");

	auto *res_box = new QGroupBox(T("Resolution"));
	auto *grid = new QGridLayout(res_box);
	auto number = [&](const char *key, const char *name) {
		auto *edit = new QLineEdit(qs(ass.GetScriptInfo(key)));
		edit->setObjectName(name);
		edit->setValidator(new QIntValidator(0, 1000000, edit));
		return edit;
	};
	res_x_ = number("PlayResX", "resX");
	res_y_ = number("PlayResY", "resY");
	layout_x_ = number("LayoutResX", "layoutResX");
	layout_y_ = number("LayoutResY", "layoutResY");
	// The "From video" buttons need a video; Suble has none, so they stay as in Aegisub without one: disabled.
	auto *from_video = new QPushButton(T("From &video"));
	auto *layout_from = new QPushButton(T("From video"));
	auto *ycbcr_from = new QPushButton(T("From video"));
	for (auto *b : {from_video, layout_from, ycbcr_from}) b->setEnabled(false);
	grid->addWidget(new QLabel(T("Script: ")), 0, 0);
	grid->addWidget(res_x_, 0, 1);
	grid->addWidget(new QLabel(QString(QChar(0x00D7))), 0, 2);
	grid->addWidget(res_y_, 0, 3);
	grid->addWidget(from_video, 0, 4);
	grid->addWidget(new QLabel(T("Layout: ")), 1, 0);
	grid->addWidget(layout_x_, 1, 1);
	grid->addWidget(new QLabel(QString(QChar(0x00D7))), 1, 2);
	grid->addWidget(layout_y_, 1, 3);
	grid->addWidget(layout_from, 1, 4);
	ycbcr_ = new QComboBox;
	ycbcr_->setObjectName("ycbcrMatrix");
	for (auto s : agi::ycbcr::valid_header_strings) ycbcr_->addItem(qs(s));
	const QString matrix = qs(ass.GetScriptInfo("YCbCr Matrix"));
	int index = ycbcr_->findText(matrix);
	if (index < 0 && !matrix.isEmpty()) { ycbcr_->addItem(matrix); index = ycbcr_->count() - 1; }
	ycbcr_->setCurrentIndex(index);
	grid->addWidget(new QLabel(T("YCbCr Matrix:")), 2, 0);
	grid->addWidget(ycbcr_, 2, 1, 1, 3);
	grid->addWidget(ycbcr_from, 2, 4);
	grid->setColumnStretch(1, 1);
	grid->setColumnStretch(3, 1);

	auto *options = new QGroupBox(T("Options"));
	auto *options_form = new QFormLayout(options);
	wrap_ = new QComboBox;
	wrap_->setObjectName("wrapStyle");
	wrap_->addItem(T("0: Smart wrapping, top line is wider"));
	wrap_->addItem(T("1: End-of-line word wrapping, only \\N breaks"));
	wrap_->addItem(T("2: No word wrapping, both \\n and \\N break"));
	wrap_->addItem(T("3: Smart wrapping, bottom line is wider"));
	wrap_->setCurrentIndex(std::clamp(ass.GetScriptInfoAsInt("WrapStyle"), 0, 3));
	options_form->addRow(T("Wrap Style: "), wrap_);
	scale_border_ = new QCheckBox(T("Scale Border and Shadow"));
	scale_border_->setObjectName("scaleBorder");
	scale_border_->setToolTip(T("Scale border and shadow together with script/render resolution. If this is unchecked, relative border and shadow size will depend on renderer."));
	scale_border_->setChecked(boost::iequals(ass.GetScriptInfo("ScaledBorderAndShadow"), "yes"));
	options_form->addRow(QString(), scale_border_);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	auto *main = new QVBoxLayout(this);
	main->addWidget(top);
	main->addWidget(res_box);
	main->addWidget(options);
	main->addWidget(buttons);
}

QLineEdit *PropertiesDialog::property(std::string const& key) const {
	for (auto const& p : properties_) if (p.first == key) return p.second;
	return nullptr;
}

std::vector<std::pair<std::string, std::string>> PropertiesDialog::Values() const {
	std::vector<std::pair<std::string, std::string>> out;
	for (auto const& p : properties_) out.emplace_back(p.first, p.second->text().toStdString());
	out.emplace_back("PlayResX", res_x_->text().toStdString());
	out.emplace_back("PlayResY", res_y_->text().toStdString());
	out.emplace_back("LayoutResX", layout_x_->text().toStdString());
	out.emplace_back("LayoutResY", layout_y_->text().toStdString());
	out.emplace_back("WrapStyle", std::to_string(wrap_->currentIndex()));
	out.emplace_back("ScaledBorderAndShadow", scale_border_->isChecked() ? "yes" : "no");
	out.emplace_back("YCbCr Matrix", ycbcr_->currentText().toStdString());
	return out;
}

}
