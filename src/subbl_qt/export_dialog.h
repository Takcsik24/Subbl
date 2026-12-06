// Export dialog (Aegisub dialog_export.cpp layout): output format, filters, text encoding.
#pragma once
#include <QDialog>
#include <QString>
#include <string>
#include <vector>

#include "subbl/export.h"

class QComboBox;
class QListWidget;
class QPlainTextEdit;
class QPushButton;

namespace subbl_qt {

class ExportDialog : public QDialog {
public:
	/// `filters` is Aegisub's "a|b" list of selected filters, `encoding` the pretty name ("" = UTF-8).
	ExportDialog(std::string const& filters, std::string const& encoding, subbl::ExportFormat format, QWidget *parent = nullptr);

	subbl::ExportFormat Format() const;
	std::string Encoding() const;
	/// Names of the checked filters, in list order.
	std::vector<std::string> SelectedFilters() const;
	/// The same as "a|b" (what Aegisub stores in Export Filters).
	std::string SelectedFiltersText() const;

	QComboBox *formatBox() const { return format_; }
	QComboBox *encodingBox() const { return encoding_; }
	QListWidget *filterList() const { return filters_; }
	QPlainTextEdit *descriptionBox() const { return description_; }
	QPushButton *moveUpButton() const { return up_; }
	QPushButton *moveDownButton() const { return down_; }
	QPushButton *selectAllButton() const { return all_; }
	QPushButton *selectNoneButton() const { return none_; }

private:
	void Swap(int row, int select_dir);
	void SetAll(bool checked);
	void RefreshFormat();
	void ShowDescription();

	std::vector<subbl::ExportFilterInfo> info_;
	QComboBox *format_ = nullptr;
	QComboBox *encoding_ = nullptr;
	QListWidget *filters_ = nullptr;
	QPlainTextEdit *description_ = nullptr;
	QPushButton *up_ = nullptr, *down_ = nullptr, *all_ = nullptr, *none_ = nullptr;
};

}
