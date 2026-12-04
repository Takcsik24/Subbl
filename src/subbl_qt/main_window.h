// Subbl main window: the empty shell with every panel, the menus and the toolbar.
#pragma once
#include <QHash>
#include <QMainWindow>

class QAction;
class QLabel;
class QMenu;
class QPlainTextEdit;
class QScrollArea;
class QSlider;
class QSplitter;
class QTableWidget;
class QToolBar;
class QListWidget;

namespace subbl_qt {

class MainWindow : public QMainWindow {
public:
	explicit MainWindow(QWidget *parent = nullptr);

	// Panels, exposed so tests can check the layout.
	QListWidget *pagesPanel() const { return pages_; }
	QToolBar *visualToolsBar() const { return visual_tools_; }
	QScrollArea *screen() const { return screen_; }
	QSlider *seekBar() const { return seek_; }
	QPlainTextEdit *editBox() const { return edit_box_; }
	QTableWidget *grid() const { return grid_; }
	QToolBar *mainToolBar() const { return toolbar_; }
	QAction *actionByName(const QString &name) const;

private:
	QMenu *AddMenu(const QString &title);
	QAction *AddAction(QMenu *menu, const QString &name, const QString &text,
	                   const QKeySequence &shortcut = QKeySequence(), bool enabled = false);
	void BuildMenus();
	void BuildToolBar();
	void BuildCentral();

	QListWidget *pages_ = nullptr;
	QToolBar *toolbar_ = nullptr;
	QToolBar *visual_tools_ = nullptr;
	QScrollArea *screen_ = nullptr;
	QSlider *seek_ = nullptr;
	QPlainTextEdit *edit_box_ = nullptr;
	QTableWidget *grid_ = nullptr;
	QSplitter *main_split_ = nullptr;
	QSplitter *right_split_ = nullptr;
	QHash<QString, QAction *> actions_;
};

}
