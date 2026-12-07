#include "paste_over_dialog.h"

#include "i18n.h"

#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

namespace subbl_qt {

PasteOverDialog::PasteOverDialog(subbl::PasteOverFields const& fields, QWidget *parent) : QDialog(parent) {
	setWindowTitle(T("Select Fields to Paste Over"));
	setObjectName("pasteOverDialog");
	auto *box = new QGroupBox(T("Fields"));
	auto *col = new QVBoxLayout(box);
	col->addWidget(new QLabel(T("Please select the fields that you want to paste over:")));
	list_ = new QListWidget;
	list_->setObjectName("pasteOverFields");
	const char *names[] = {"Comment", "Layer", "Page number", "Style", "Actor", "Margin Left", "Margin Right",
	                       "Margin Vertical", "Effect", "Text"};
	for (int i = 0; i < subbl::kPasteOverFieldCount; ++i) {
		auto *item = new QListWidgetItem(T(names[i]), list_);
		item->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
		item->setCheckState(fields[i] ? Qt::Checked : Qt::Unchecked);
	}
	col->addWidget(list_);

	auto *row = new QHBoxLayout;
	auto add = [&](QString const &label, const char *name, std::function<void()> f) {
		auto *b = new QPushButton(label);
		b->setObjectName(name);
		connect(b, &QPushButton::clicked, this, [f] { f(); });
		row->addWidget(b);
	};
	add(T("&All"), "pasteOverAll", [this] { CheckAll(true); });
	add(T("&None"), "pasteOverNone", [this] { CheckAll(false); });
	add(T("&Page"), "pasteOverPage", [this] {
		CheckAll(false);
		list_->item(subbl::kPage)->setCheckState(Qt::Checked);
	});
	add(T("T&ext"), "pasteOverText", [this] {
		CheckAll(false);
		list_->item(subbl::kText)->setCheckState(Qt::Checked);
	});
	col->addLayout(row);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	auto *main = new QVBoxLayout(this);
	main->addWidget(box);
	main->addWidget(buttons);
}

subbl::PasteOverFields PasteOverDialog::Fields() const {
	subbl::PasteOverFields out{};
	for (int i = 0; i < subbl::kPasteOverFieldCount; ++i) out[i] = list_->item(i)->checkState() == Qt::Checked;
	return out;
}

void PasteOverDialog::CheckAll(bool on) {
	for (int i = 0; i < list_->count(); ++i) list_->item(i)->setCheckState(on ? Qt::Checked : Qt::Unchecked);
}

subbl::PasteOverFields PasteOverDialog::Defaults() {
	subbl::PasteOverFields out{};
	out[subbl::kText] = true;   // Aegisub's list has ten entries with the last one on; here that is Text
	return out;
}

subbl::PasteOverFields PasteOverDialog::Load() {
	subbl::PasteOverFields out = Defaults();
	QVariantList stored = QSettings().value("paste_over/fields").toList();
	if (stored.size() == subbl::kPasteOverFieldCount)
		for (int i = 0; i < subbl::kPasteOverFieldCount; ++i) out[i] = stored[i].toBool();
	return out;
}

void PasteOverDialog::Save(subbl::PasteOverFields const& fields) {
	QVariantList list;
	for (bool b : fields) list.push_back(b);
	QSettings().setValue("paste_over/fields", list);
}

}
