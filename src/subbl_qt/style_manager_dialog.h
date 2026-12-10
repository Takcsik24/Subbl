// Styles Manager (Aegisub dialog_style_manager.cpp): catalog storages next to the styles of the current script.
#pragma once
#include <QDialog>
#include <QListWidget>
#include <QString>
#include <QStringList>
#include <functional>
#include <memory>
#include <vector>

#include "ass_style.h"
#include "ass_style_storage.h"

class QComboBox;
class QPushButton;

namespace subbl { class Document; }

namespace subbl_qt {

/// A list that reports Delete, Ctrl+C and Ctrl+V (the manager's key handler).
class StyleList : public QListWidget {
public:
	explicit StyleList(QWidget *parent = nullptr) : QListWidget(parent) {}
	std::function<void()> on_delete, on_copy, on_paste;
protected:
	void keyPressEvent(QKeyEvent *event) override;
};

class StyleManagerDialog : public QDialog {
public:
	StyleManagerDialog(subbl::Document &doc, QStringList const& fonts, QWidget *parent = nullptr);
	~StyleManagerDialog() override;

	/// Folder holding the catalogs (`catalog/*.sty` below it). Default: the application data folder.
	/// The tests point the whole user folder at one of their own; an empty name puts it back.
	static void SetUserDir(QString const& dir);

	// Hooks the tests replace; the defaults ask the user.
	std::function<bool(QString const& title, QString const& text)> confirm;
	std::function<QString(QString const& title, QString const& label)> ask_name;
	/// Yes / No / Cancel (QMessageBox::StandardButton) for "change all instances of this style".
	std::function<int(QString const& title, QString const& text)> ask_rename;
	std::function<void(QString const& title, QString const& text)> warn;
	std::function<QString()> pick_file;                                 ///< import: the file to read
	std::function<QStringList(QStringList const&)> pick_styles;         ///< import: the names to import
	/// Edit a style: `apply` stores the edited style and returns false for a name conflict.
	std::function<void(AssStyle const& initial, std::function<bool(AssStyle const&)> apply)> run_editor;

	StyleList *storageList() const { return storage_list_; }
	StyleList *currentList() const { return current_list_; }
	QComboBox *catalogBox() const { return catalog_; }
	QPushButton *button(QString const& name) const;   ///< by object name, e.g. "storage.edit", "current.up"

	void CatalogNew();
	void CatalogDelete();
	void CopyToCurrent();
	void CopyToStorage();
	void StorageNew() { EditStorage(false, false); }
	void StorageEdit() { EditStorage(true, false); }
	void StorageCopy() { EditStorage(true, true); }
	void StorageDelete();
	void CurrentNew() { EditCurrent(false, false); }
	void CurrentEdit() { EditCurrent(true, false); }
	void CurrentCopy() { EditCurrent(true, true); }
	void CurrentDelete();
	void CurrentImport();
	/// type: 0 up, 1 top, 2 down, 3 bottom, 4 sort
	void Move(bool storage, int type);
	void ClipboardCopy(bool storage);
	void ClipboardPaste(bool storage);

private:
	void LoadCatalogs();
	void ChangeCatalog();
	void UpdateStorage();
	void LoadCurrent();
	void UpdateButtons();
	void EditStorage(bool existing, bool copy);
	void EditCurrent(bool existing, bool copy);
	AssStyle *Find(std::string const& name) const;
	std::vector<int> Sel(QListWidget *list) const;
	void Select(QListWidget *list, QStringList const& names);
	bool Confirm(QString const& title, QString const& text);
	QPushButton *Add(QWidget *parent, QString const& object, QString const& label);

	subbl::Document &doc_;
	QStringList fonts_;
	int subscription_ = 0;
	AssStyleStorage store_;
	QComboBox *catalog_ = nullptr;
	StyleList *storage_list_ = nullptr, *current_list_ = nullptr;
	std::vector<std::string> current_names_;
	QList<QPushButton *> buttons_;
	bool refreshing_ = false;
};

}
