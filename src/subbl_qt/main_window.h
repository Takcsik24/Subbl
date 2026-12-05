// Subbl main window: the empty shell with every panel, the menus and the toolbar.
#pragma once
#include <QHash>
#include <QImage>
#include "subbl/document.h"
#include "subbl/page_renderer.h"

#include <QMainWindow>
#include <QString>
#include <QStringList>

class QAction;
class QLabel;
class QMenu;
class QPlainTextEdit;
class QSlider;
class QSplitter;
class QToolBar;
class QListWidget;
class QTableView;
class QCloseEvent;

namespace subbl_qt {

class DocumentModel;
class EditBox;
class ScreenWidget;

class MainWindow : public QMainWindow {
public:
	explicit MainWindow(QWidget *parent = nullptr);

	// Panels, exposed so tests can check the layout.
	QListWidget *pagesPanel() const { return pages_; }
	QToolBar *visualToolsBar() const { return visual_tools_; }
	ScreenWidget *screen() const { return screen_; }
	QSlider *seekBar() const { return seek_; }
	QPlainTextEdit *editBox() const;
	QTableView *grid() const { return grid_; }
	subbl::Document &document() { return doc_; }
	QString filePath() const { return path_; }

	// File operations (the menu actions ask for a path and then call these).
	bool OpenFile(QString const &path, QString *error = nullptr);   ///< .subbl or ASS text
	bool SaveFile(QString const &path, QString *error = nullptr);   ///< always a .subbl project
	bool NewDocument();
	/// Add image files as pages (embedded in the project), in natural file name order.
	bool OpenImages(QStringList const &paths, QString *error = nullptr);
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
	void RefreshPages();
	void RefreshOverlay();
	void FollowSelection();
	void OpenImagesDialog();
	void OpenDialog();
	void SaveDialog(bool force_ask);
	void closeEvent(QCloseEvent *event) override;

	subbl::Document doc_;
	QString path_;
	bool syncing_ = false;
	subbl::PageRenderer renderer_;
	QHash<QString, QImage> image_cache_;   ///< decoded page images by embedded name

	QListWidget *pages_ = nullptr;
	QToolBar *toolbar_ = nullptr;
	QToolBar *visual_tools_ = nullptr;
	ScreenWidget *screen_ = nullptr;
	QSlider *seek_ = nullptr;
	EditBox *edit_box_ = nullptr;
	QTableView *grid_ = nullptr;
	DocumentModel *model_ = nullptr;
	QSplitter *main_split_ = nullptr;
	QSplitter *right_split_ = nullptr;
	QHash<QString, QAction *> actions_;
};

}
