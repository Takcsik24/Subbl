#include "warnings_dialog.h"

#include "i18n.h"

#include <QDialogButtonBox>

#include <algorithm>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace suble_qt {

QString WarningsDialog::ReasonsText(suble::LineWarning const& warning, QString const& separator) {
	QStringList reasons;
	for (auto kind : warning.kinds) {
		QString reason = T(suble::WarningText(kind));
		// the animated and karaoke tags say which ones were found
		if (kind == suble::WarningKind::AnimatedTags || kind == suble::WarningKind::KaraokeTags) {
			QStringList tags;
			for (auto const& tag : warning.tags) {
				const bool karaoke = tag.size() > 1 && (tag[1] == 'k' || tag[1] == 'K');
				if (karaoke == (kind == suble::WarningKind::KaraokeTags))
					tags << QString::fromStdString(tag);
			}
			if (!tags.isEmpty()) reason += " (" + tags.join(", ") + ")";
		}
		reasons << reason;
	}
	return reasons.join(separator);
}

WarningsDialog::WarningsDialog(std::vector<suble::LineWarning> const& warnings, Moment moment, QWidget *parent)
: QDialog(parent), warnings_(warnings) {
	setWindowTitle(T("Warnings"));
	setObjectName("warnings");

	auto *layout = new QVBoxLayout(this);
	auto *heading = new QLabel(warnings.size() == 1
		? T("One line of this project needs looking at:")
		: T("%1 lines of this project need looking at:").arg(int(warnings.size())), this);
	heading->setObjectName("warningsHeading");
	heading->setWordWrap(true);
	layout->addWidget(heading);

	list_ = new QTreeWidget(this);
	list_->setObjectName("warningsList");
	list_->setRootIsDecorated(false);
	list_->setUniformRowHeights(true);
	list_->setSelectionMode(QAbstractItemView::SingleSelection);
	list_->setHeaderLabels({T("Line"), T("Page"), T("Problem")});
	for (auto const& warning : warnings) {
		auto *item = new QTreeWidgetItem(list_);
		item->setText(0, QString::number(warning.row + 1));
		item->setText(1, warning.page > 0 ? QString::number(warning.page) : QString("-"));
		item->setText(2, ReasonsText(warning));
		item->setData(0, Qt::UserRole, warning.row);
	}
	list_->resizeColumnToContents(0);
	list_->resizeColumnToContents(1);
	list_->header()->setStretchLastSection(true);
	if (list_->topLevelItemCount() > 0) list_->setCurrentItem(list_->topLevelItem(0));
	layout->addWidget(list_, 1);

	auto *buttons = new QDialogButtonBox(this);
	go_to_button_ = buttons->addButton(T("Go to line"), QDialogButtonBox::ActionRole);
	go_to_button_->setObjectName("warningsGoTo");
	const bool any_tags = std::any_of(warnings.begin(), warnings.end(),
	                                  [](suble::LineWarning const& w) { return !w.tags.empty(); });
	remove_button_ = buttons->addButton(T("Remove these tags"), QDialogButtonBox::ActionRole);
	remove_button_->setObjectName("warningsRemoveTags");
	remove_button_->setEnabled(any_tags);
	remove_button_->setToolTip(T("Takes the animated and karaoke tags off the lines listed here, as one "
	                             "undo step: \\move becomes a \\pos where the movement began."));

	const QString go_on = moment == Moment::Save ? T("Save anyway")
	                    : moment == Moment::Export ? T("Export anyway") : T("Close");
	continue_button_ = buttons->addButton(go_on, QDialogButtonBox::AcceptRole);
	continue_button_->setObjectName("warningsContinue");
	continue_button_->setDefault(true);
	if (moment != Moment::Review) {
		auto *cancel = buttons->addButton(QDialogButtonBox::Cancel);
		cancel->setObjectName("warningsCancel");
	}
	layout->addWidget(buttons);

	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(go_to_button_, &QPushButton::clicked, this, [this] { GoToSelected(); });
	connect(list_, &QTreeWidget::itemDoubleClicked, this, [this] { GoToSelected(); });
	connect(remove_button_, &QPushButton::clicked, this, [this] {
		remove_tags_ = true;
		accept();
	});

	resize(560, 320);
}

void WarningsDialog::GoToSelected() {
	QTreeWidgetItem *item = list_->currentItem();
	if (!item || !go_to_) return;
	go_to_(item->data(0, Qt::UserRole).toInt());
}

}
