// Automation Manager (Aegisub's dialog_automation.cpp): the scripts loaded for the open file (L) and
// for every file (G), with buttons to add and remove the file's own, reload one, show what a script
// is and does, and scan the autoload folders again.
#pragma once

#include <QDialog>

#include <vector>

class QPushButton;
class QTreeWidget;

namespace suble_qt::automation {
class Script;
class ScriptManager;
class LocalScriptManager;
class AutoloadScriptManager;
}

namespace suble_qt {

class AutomationDialog final : public QDialog {
public:
	AutomationDialog(automation::LocalScriptManager &local, automation::AutoloadScriptManager &global,
	                 QWidget *parent = nullptr);
	~AutomationDialog() override;

	QTreeWidget *list() const { return list_; }
	QPushButton *removeButton() const { return remove_button_; }
	QPushButton *reloadButton() const { return reload_button_; }
	/// What Show Info says about the selected script (the tests read it instead of a message box)
	QString InfoText() const;

private:
	struct ExtraScriptInfo {
		automation::Script *script;
		bool is_global;
	};

	void RebuildList();
	void AddScript(automation::Script *script, bool is_global);
	void UpdateDisplay();
	int SelectedIndex() const;
	void OnAdd();
	void OnRemove();
	void OnReload();
	void OnInfo();
	void OnReloadAutoload();

	automation::LocalScriptManager &local_manager_;
	automation::AutoloadScriptManager &global_manager_;
	int local_listener_ = 0;
	int global_listener_ = 0;
	std::vector<ExtraScriptInfo> script_info_;
	QTreeWidget *list_;
	QPushButton *remove_button_;
	QPushButton *reload_button_;
};

}
