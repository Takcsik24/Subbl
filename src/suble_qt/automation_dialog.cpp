#include "automation_dialog.h"

#include "automation.h"
#include "i18n.h"
#include "icons.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace suble_qt {

AutomationDialog::AutomationDialog(automation::LocalScriptManager &local, automation::AutoloadScriptManager &global,
                                   QWidget *parent)
: QDialog(parent), local_manager_(local), global_manager_(global) {
	setWindowTitle(T("Automation Manager"));
	setWindowIcon(Icon("automation_toolbutton"));
	setSizeGripEnabled(true);   // wxRESIZE_BORDER

	list_ = new QTreeWidget;
	list_->setRootIsDecorated(false);
	list_->setSelectionMode(QAbstractItemView::SingleSelection);
	list_->setColumnCount(4);
	list_->setHeaderLabels({QString(), T("Name"), T("Filename"), T("Description")});
	list_->header()->setStretchLastSection(false);
	list_->setColumnWidth(0, 20);
	list_->setColumnWidth(1, 140);
	list_->setColumnWidth(2, 90);
	list_->setColumnWidth(3, 330);
	list_->setMinimumSize(600, 175);

	auto *add_button = new QPushButton(T("&Add"));
	remove_button_ = new QPushButton(T("&Remove"));
	reload_button_ = new QPushButton(T("Re&load"));
	auto *info_button = new QPushButton(T("Show &Info"));
	auto *reload_autoload_button = new QPushButton(T("Re&scan Autoload Dir"));
	auto *close_button = new QPushButton(T("&Close"));
	for (QPushButton *b : {add_button, remove_button_, reload_button_, info_button, reload_autoload_button})
		b->setAutoDefault(false);

	connect(list_, &QTreeWidget::itemSelectionChanged, this, [this] { UpdateDisplay(); });
	connect(add_button, &QPushButton::clicked, this, [this] { OnAdd(); });
	connect(remove_button_, &QPushButton::clicked, this, [this] { OnRemove(); });
	connect(reload_button_, &QPushButton::clicked, this, [this] { OnReload(); });
	connect(info_button, &QPushButton::clicked, this, [this] { OnInfo(); });
	connect(reload_autoload_button, &QPushButton::clicked, this, [this] { OnReloadAutoload(); });
	connect(close_button, &QPushButton::clicked, this, &QDialog::reject);

	auto *button_box = new QHBoxLayout;
	button_box->addStretch(2);
	button_box->addWidget(add_button);
	button_box->addWidget(remove_button_);
	button_box->addSpacing(10);
	button_box->addWidget(reload_button_);
	button_box->addWidget(info_button);
	button_box->addSpacing(10);
	button_box->addWidget(reload_autoload_button);
	button_box->addSpacing(10);
	button_box->addWidget(close_button);
	button_box->addStretch(2);

	auto *main_box = new QVBoxLayout(this);
	main_box->addWidget(list_, 1);
	main_box->addLayout(button_box);

	close_button->setDefault(true);

	local_listener_ = local_manager_.AddScriptChangeListener([this] { RebuildList(); });
	global_listener_ = global_manager_.AddScriptChangeListener([this] { RebuildList(); });
	RebuildList();
}

AutomationDialog::~AutomationDialog() {
	local_manager_.RemoveScriptChangeListener(local_listener_);
	global_manager_.RemoveScriptChangeListener(global_listener_);
}

void AutomationDialog::RebuildList() {
	script_info_.clear();
	list_->clear();

	for (auto const &script : local_manager_.GetScripts()) AddScript(script.get(), false);
	for (auto const &script : global_manager_.GetScripts()) AddScript(script.get(), true);

	UpdateDisplay();
}

void AutomationDialog::AddScript(automation::Script *script, bool is_global) {
	script_info_.push_back({script, is_global});

	auto *item = new QTreeWidgetItem(list_);
	item->setText(0, is_global ? "G" : "L");
	item->setTextAlignment(0, Qt::AlignCenter);
	item->setData(0, Qt::UserRole, int(script_info_.size()) - 1);
	item->setText(1, QString::fromStdString(script->GetName()));
	item->setText(2, QString::fromStdString(script->GetPrettyFilename().string()));
	// one line per script, as Aegisub's list has it; a load error's full text is in the tooltip
	const QString description = QString::fromStdString(script->GetDescription());
	item->setText(3, description.simplified());
	item->setToolTip(3, description);
	// Aegisub's colours for a script that failed to load and one with warnings
	QColor background;
	if (!script->GetLoadedState()) background = QColor(255, 128, 128);
	else if (!script->GetWarnings().empty()) background = QColor(255, 255, 128);
	if (background.isValid())
		for (int column = 0; column < 4; ++column) {
			item->setBackground(column, background);
			item->setForeground(column, QColor(Qt::black));
		}
}

int AutomationDialog::SelectedIndex() const {
	auto items = list_->selectedItems();
	if (items.isEmpty()) return -1;
	return items.front()->data(0, Qt::UserRole).toInt();
}

void AutomationDialog::UpdateDisplay() {
	const int i = SelectedIndex();
	const bool selected = i >= 0;
	const bool local = selected && !script_info_[i].is_global;
	remove_button_->setEnabled(local);
	reload_button_->setEnabled(selected);
}

void AutomationDialog::OnAdd() {
	QSettings settings;
	const QStringList fnames = QFileDialog::getOpenFileNames(this,
		T("Add Automation script"),
		settings.value("path/last/automation").toString(),
		automation::WildcardString());
	if (fnames.isEmpty()) return;

	auto has_file = [](automation::ScriptManager const &manager, agi::fs::path const &fn) {
		auto const &scripts = manager.GetScripts();
		return std::any_of(scripts.begin(), scripts.end(), [&](auto const &s) { return fn == s->GetFilename(); });
	};

	for (QString const &fname : fnames) {
		agi::fs::path fnpath(QDir::toNativeSeparators(fname).toStdString());
		settings.setValue("path/last/automation", QString::fromStdString(fnpath.parent_path().string()));

		if (has_file(local_manager_, fnpath) || has_file(global_manager_, fnpath)) {
			automation::LogError(automation::Tf("Script '%s' is already loaded", QDir::toNativeSeparators(fname).toStdString()));
			continue;
		}

		local_manager_.Add(automation::CreateFromFile(fnpath, true));
	}
}

void AutomationDialog::OnRemove() {
	const int i = SelectedIndex();
	if (i < 0) return;
	ExtraScriptInfo const &ei = script_info_[i];
	if (ei.is_global) return;
	local_manager_.Remove(ei.script);
}

void AutomationDialog::OnReload() {
	const int i = SelectedIndex();
	if (i < 0) return;
	ExtraScriptInfo const &ei = script_info_[i];
	if (ei.is_global)
		global_manager_.ScriptManager::Reload(ei.script);
	else
		local_manager_.ScriptManager::Reload(ei.script);
}

QString AutomationDialog::InfoText() const {
	const int i = SelectedIndex();
	ExtraScriptInfo const *ei = i >= 0 ? &script_info_[i] : nullptr;

	QStringList info;
	info << automation::Tf("Total scripts loaded: %d\nGlobal scripts loaded: %d\nLocal scripts loaded: %d\n",
	                       local_manager_.GetScripts().size() + global_manager_.GetScripts().size(),
	                       global_manager_.GetScripts().size(),
	                       local_manager_.GetScripts().size());

	info << T("Scripting engines installed:");
	info << QStringLiteral("- Lua (*.lua,*.moon)");

	if (ei) {
		auto *script = ei->script;
		const QString state = script->GetLoadedState()
		    ? (script->GetWarnings().empty() ? T("Correctly loaded") : T("Loaded with warnings"))
		    : T("Failed to load");
		info << automation::Tf("\nScript info:\nName: %s\nDescription: %s\nAuthor: %s\nVersion: %s\nFull path: %s\nState: %s\n",
		                       script->GetName(), script->GetDescription(), script->GetAuthor(), script->GetVersion(),
		                       script->GetFilename().string(), state.toStdString());
		for (auto const &warning : script->GetWarnings())
			info << automation::Tf("Warning: %s\n", warning);

		info << T("Features provided by script:\n");
		for (auto *macro : script->GetMacros())
			info << automation::Tf("    Macro: %s (%s)", macro->Display().toStdString(), macro->Name());
		for (auto const &filter : script->GetFilters())
			info << automation::Tf("    Export filter: %s", filter.name);
	}
	return info.join('\n');
}

void AutomationDialog::OnInfo() {
	QMessageBox::information(this, T("Automation Script Info"), InfoText());
}

void AutomationDialog::OnReloadAutoload() {
	global_manager_.Reload();
}

}
