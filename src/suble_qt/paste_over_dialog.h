// "Select Fields to Paste Over" (Aegisub dialog_paste_over.cpp).
#pragma once
#include <QDialog>

#include "suble/line_ops.h"

class QListWidget;

namespace suble_qt {

class PasteOverDialog : public QDialog {
public:
	/// `fields` are the remembered choices (Aegisub option "Tool/Paste Lines Over/Fields").
	explicit PasteOverDialog(suble::PasteOverFields const& fields, QWidget *parent = nullptr);
	suble::PasteOverFields Fields() const;
	QListWidget *list() const { return list_; }
	/// Aegisub's stored default is a list of ten with only the last one on; with the page field in place of the two
	/// times the list has ten entries too, so that is Text.
	static suble::PasteOverFields Defaults();
	static suble::PasteOverFields Load();
	static void Save(suble::PasteOverFields const& fields);

private:
	void CheckAll(bool on);
	QListWidget *list_ = nullptr;
};

}
