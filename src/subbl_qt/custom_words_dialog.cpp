#include "custom_words_dialog.h"

#include "i18n.h"
#include "spellcheck_service.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace subbl_qt {

CustomWordsDialog::CustomWordsDialog(QWidget *parent) : QDialog(parent) {
	setWindowTitle(T("Words you added"));
	setObjectName("customWords");

	list_ = new QListWidget(this);
	list_->setObjectName("customWordList");
	list_->setSelectionMode(QAbstractItemView::ExtendedSelection);
	list_->setMinimumSize(260, 220);

	remove_ = new QPushButton(T("&Remove"), this);
	remove_->setObjectName("removeWord");
	remove_->setAutoDefault(false);
	remove_->setEnabled(false);
	remove_all_ = new QPushButton(T("Remove &all"), this);
	remove_all_->setObjectName("removeAllWords");
	remove_all_->setAutoDefault(false);
	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto *row = new QHBoxLayout;
	row->addWidget(remove_);
	row->addWidget(remove_all_);
	row->addStretch(1);
	row->addWidget(buttons);
	auto *main = new QVBoxLayout(this);
	main->addWidget(new QLabel(T("The words you added to the dictionary of this language:"), this));
	main->addWidget(list_, 1);
	main->addLayout(row);
	resize(360, 340);

	confirm = [this](QString const& text) {
		return QMessageBox::question(this, T("Words you added"), text,
		                             QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
	};

	connect(list_, &QListWidget::itemSelectionChanged, this,
	        [this] { remove_->setEnabled(!list_->selectedItems().isEmpty()); });
	connect(remove_, &QPushButton::clicked, this, [this] { RemoveSelected(); });
	connect(remove_all_, &QPushButton::clicked, this, [this] { RemoveAll(); });

	Fill();
}

void CustomWordsDialog::Fill() {
	list_->clear();
	if (auto *checker = spell::Checker())
		for (auto const& word : checker->CustomWords()) list_->addItem(QString::fromStdString(word));
	remove_->setEnabled(false);
	remove_all_->setEnabled(list_->count() > 0);
}

void CustomWordsDialog::RemoveSelected() {
	auto *checker = spell::Checker();
	if (!checker) return;
	for (auto *item : list_->selectedItems()) checker->RemoveWord(item->text().toStdString());
	Fill();
}

void CustomWordsDialog::RemoveAll() {
	auto *checker = spell::Checker();
	if (!checker || list_->count() == 0) return;
	if (!confirm(T("Remove all %1 words you added?").arg(list_->count()))) return;
	checker->ClearCustomWords();
	Fill();
}

}
