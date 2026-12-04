// Offscreen layout and menu checks for the Qt shell.
#pragma once
#include "../../src/subbl_qt/main_window.h"

#include <QAction>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QSlider>
#include <QTableWidget>
#include <QToolBar>
#include <QtTest>

using subbl_qt::MainWindow;


static QString Plain(QString s) { return s.remove('&'); }

class ShellTest : public QObject {
	Q_OBJECT
private slots:
	void menuBarOrder() {
		MainWindow w;
		QStringList titles;
		for (QAction *a : w.menuBar()->actions()) titles << Plain(a->text());
		QCOMPARE(titles, (QStringList{"File", "Edit", "Subtitle", "Screen", "Automation", "View", "Help"}));
	}

	void fileMenu() {
		MainWindow w;
		QMenu *file = w.menuBar()->actions().at(0)->menu();
		QStringList items;
		for (QAction *a : file->actions()) if (!a->isSeparator()) items << Plain(a->text());
		QCOMPARE(items, (QStringList{
			"New Subtitles", "Open Subtitles...", "Open Subtitles with Charset...",
			"Open Autosaved Subtitles...", "Save Subtitles", "Save Subtitles as...",
			"Export Subtitles...", "Recent", "Script Properties...", "Attachments...",
			"Fonts Collector...", "New Window", "Exit"}));
	}

	void toolbarOrder() {
		MainWindow w;
		QStringList names;
		for (QAction *a : w.mainToolBar()->actions()) names << a->objectName();
		QCOMPARE(names, (QStringList{
			"subtitle/new", "subtitle/open", "subtitle/save", "screen/zoom/in", "screen/zoom/out",
			"tool/style/manager", "subtitle/properties", "tool/font_collector", "am/manager",
			"tool/style/assistant", "tool/translation_assistant", "subtitle/spellcheck",
			"app/options", "grid/tags/cycle"}));
	}

	void automationMenu() {
		MainWindow w;
		QMenu *am = w.menuBar()->actions().at(4)->menu();
		QCOMPARE(Plain(am->actions().at(0)->text()), QString("Automation Manager..."));
	}

	void toolbarFullyVisible() {
		MainWindow w;
		w.resize(1280, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QToolBar *tb = w.mainToolBar();
		for (QAction *a : tb->actions()) {
			QWidget *button = tb->widgetForAction(a);
			QVERIFY2(button && button->isVisible(), qPrintable(a->objectName()));
		}
		QCOMPARE(w.actionByName("grid/tags/cycle")->toolTip(), QString("Cycle through tag hiding modes"));
		QCOMPARE(w.actionByName("subtitle/properties")->toolTip(), QString("Script Properties"));
		QCOMPARE(w.actionByName("am/manager")->toolTip(), QString("Automation Manager"));
	}

	void noAudioVideoTime() {
		MainWindow w;
		for (QAction *a : w.menuBar()->actions()) {
			const QString t = Plain(a->text());
			QVERIFY(t != "Video" && t != "Audio" && t != "Timing");
		}
	}

	void panelGeometry() {
		MainWindow w;
		w.resize(1280, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		auto pos = [&](QWidget *x) { return x->mapTo(&w, QPoint(0, 0)); };
		// Left to right: pages panel, visual tools bar, screen.
		QVERIFY(pos(w.pagesPanel()).x() < pos(w.visualToolsBar()).x());
		QVERIFY(pos(w.visualToolsBar()).x() < pos(w.screen()).x());
		// Top to bottom: screen, seek bar, edit box, grid.
		QVERIFY(pos(w.screen()).y() < pos(w.seekBar()).y());
		QVERIFY(pos(w.seekBar()).y() < pos(w.editBox()).y());
		QVERIFY(pos(w.editBox()).y() < pos(w.grid()).y());
		// The pages panel is the left column over the full working height.
		QVERIFY(w.pagesPanel()->height() >= w.grid()->geometry().bottom() - w.screen()->geometry().top());
		QCOMPARE(w.grid()->columnCount(), 3);
	}

	void exitCloses() {
		MainWindow w;
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		w.actionByName("app/exit")->trigger();
		QVERIFY(!w.isVisible());
	}
};

