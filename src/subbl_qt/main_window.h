// Subbl main window: the empty shell with every panel, the menus and the toolbar.
#pragma once
#include <QHash>
#include "subbl/document.h"

#include <QMainWindow>
#include <QString>

class QAction;
class QLabel;
class QMenu;
class QPlainTextEdit;
class QScrollArea;
class QSlider;
class QSplitter;
class QToolBar;
class QListWidget;
class QTableView;
class QCloseEvent;

namespace subbl_qt {

class DocumentModel;
class EditBox;

class MainWindow : public QMainWindow {
public:
	explicit MainWindow(QWidget *parent = nullptr);

	// Panels, exposed so tests can check the layout.
	QListWidget *pagesPanel() const { return pages_; }
	QToolBar *visualToolsBar() const { return visual_tools_; }
	QScrollArea *screen() const { return screen_; }
	QSlider *seekBar() const { return seek_; }
	QPlainTextEdit *editBox() const;
	QTableView *grid() const { return grid_; }
	subbl::Document &document() { return doc_; }
	QString filePath() const { return path_; }

	// File operations (the menu actions ask for a path and then call these).
	bool OpenFile(QString const &path, QString *error = nullptr);   ///< .subbl or ASS text
	bool SaveFile(QString const &path, QString *error = nullptr);   ///< always a .subbl project
	bool NewDocument();
	/// True when it is fine to discard the document (unmodified, or the user chose to).
	bool ConfirmDiscard();
	QToolBar *mainToolBar() const { return toolbar_; }
	QAction *actionByName(const QString &name) const;

private:
	QMenu *AddMenu(const QString &title);
	QAction *AddAction(QMenu *menu, const QString &name, const QString &text,
	                   const QKeySequence &shortcut = QKeySequence(), bool enabled = false);
	void BuildMenus();
	void BuildToolBar();
	void BuildCentral();
	void WireActions();
	void OnDocumentChanged(subbl::DocumentChange const &change);
	void UpdateUi();
	void LoadEditBox();
	void SyncSelectionToDocument();
	void SyncSelectionFromDocument();
	void OpenDialog();
	void SaveDialog(bool force_ask);
	void closeEvent(QCloseEvent *event) override;

	subbl::Document doc_;
	QString path_;
	bool syncing_ = false;

	QListWidget *pages_ = nullptr;
	QToolBar *toolbar_ = nullptr;
	QToolBar *visual_tools_ = nullptr;
	QScrollArea *screen_ = nullptr;
	QSlider *seek_ = nullptr;
	EditBox *edit_box_ = nullptr;
	QTableView *grid_ = nullptr;
	DocumentModel *model_ = nullptr;
	QSplitter *main_split_ = nullptr;
	QSplitter *right_split_ = nullptr;
	QHash<QString, QAction *> actions_;
};

}
