// "Select Fields to Paste Over" (Aegisub dialog_paste_over.cpp).
#pragma once
#include <QDialog>

#include "subbl/line_ops.h"

class QListWidget;

namespace subbl_qt {

class PasteOverDialog : public QDialog {
public:
	/// `fields` are the remembered choices (Aegisub option "Tool/Paste Lines Over/Fields").
	explicit PasteOverDialog(subbl::PasteOverFields const& fields, QWidget *parent = nullptr);
	subbl::PasteOverFields Fields() const;
	QListWidget *list() const { return list_; }
	/// Aegisub's stored default is a list of ten with only the last one on; with the page field in place of the two
	/// times the list has ten entries too, so that is Text.
	static subbl::PasteOverFields Defaults();
	static subbl::PasteOverFields Load();
	static void Save(subbl::PasteOverFields const& fields);

private:
	void CheckAll(bool on);
	QListWidget *list_ = nullptr;
};

}
