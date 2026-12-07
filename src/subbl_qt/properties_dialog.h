// Script Properties (Aegisub dialog_properties.cpp): script info fields, resolution, wrap style, border scaling.
#pragma once
#include <QDialog>
#include <QString>
#include <map>
#include <string>
#include <utility>
#include <vector>

class AssFile;
class QCheckBox;
class QComboBox;
class QLineEdit;

namespace subbl_qt {

class PropertiesDialog : public QDialog {
public:
	explicit PropertiesDialog(AssFile const& ass, QWidget *parent = nullptr);
	/// Every script info key the dialog edits with the value it now shows, in Aegisub's order.
	std::vector<std::pair<std::string, std::string>> Values() const;

	QLineEdit *property(std::string const& key) const;
	QLineEdit *resX() const { return res_x_; }
	QLineEdit *resY() const { return res_y_; }
	QLineEdit *layoutResX() const { return layout_x_; }
	QLineEdit *layoutResY() const { return layout_y_; }
	QComboBox *wrapStyle() const { return wrap_; }
	QCheckBox *scaleBorder() const { return scale_border_; }
	QComboBox *ycbcrMatrix() const { return ycbcr_; }

private:
	std::vector<std::pair<std::string, QLineEdit *>> properties_;
	QLineEdit *res_x_ = nullptr, *res_y_ = nullptr, *layout_x_ = nullptr, *layout_y_ = nullptr;
	QComboBox *wrap_ = nullptr, *ycbcr_ = nullptr;
	QCheckBox *scale_border_ = nullptr;
};

}
