// Offscreen layout and menu checks for the Qt shell.
#pragma once
#include "ass_dialogue.h"
#include "../../src/subbl_qt/core_init.h"
#include "../../src/subbl_qt/document_model.h"
#include "../../src/subbl_qt/main_window.h"

#include <QAction>
#include <QFile>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QSlider>
#include <QTableView>
#include <QTemporaryDir>
#include <QToolBar>
#include <QtTest>

using subbl_qt::MainWindow;


static QString Plain(QString s) { return s.remove('&'); }

class ShellTest : public QObject {
	Q_OBJECT
private Q_SLOTS:
	void initTestCase() { subbl_qt::InitCore(); }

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
		QCOMPARE(w.grid()->model()->columnCount(), 3);
	}

	void exitCloses() {
		MainWindow w;
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		w.actionByName("app/exit")->trigger();
		QVERIFY(!w.isVisible());
	}

	static QString WriteAss(QTemporaryDir &dir) {
		QString path = dir.filePath("in.ass");
		QFile f(path);
		f.open(QIODevice::WriteOnly);
		f.write("[Script Info]\nScriptType: v4.00+\nPlayResX: 800\nPlayResY: 600\n\n"
		        "[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, "
		        "Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, "
		        "MarginL, MarginR, MarginV, Encoding\n"
		        "Style: Default,Arial,40,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,2,2,10,10,10,1\n\n"
		        "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
		        "Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 1,Hello\n"
		        "Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,bubble 2,World\n");
		return path;
	}

	void openAssFillsGrid() {
		QTemporaryDir dir;
		MainWindow w;
		QString err;
		QVERIFY2(w.OpenFile(WriteAss(dir), &err), qPrintable(err));
		QCOMPARE(w.grid()->model()->rowCount(), 2);
		QCOMPARE(w.grid()->model()->index(0, 2).data().toString(), QString("Hello"));
		QCOMPARE(w.grid()->model()->index(1, 1).data().toString(), QString("Default"));
		QCOMPARE(w.grid()->model()->index(1, 0).data().toInt(), 2);
		QVERIFY(w.filePath().isEmpty());   // an import has no project path yet
		QVERIFY(!w.document().IsModified());
		// The first line is selected and shown in the edit box.
		QCOMPARE(w.editBox()->toPlainText(), QString("Hello"));
	}

	void editBoxEditsDocumentAndUndoRestores() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		w.editBox()->setPlainText("Changed");
		QCOMPARE(QString::fromStdString(w.document().Line(0)->Text.get()), QString("Changed"));
		QCOMPARE(w.grid()->model()->index(0, 2).data().toString(), QString("Changed"));
		QVERIFY(w.document().IsModified());
		QVERIFY(w.actionByName("edit/undo")->isEnabled());
		w.actionByName("edit/undo")->trigger();
		QCOMPARE(w.grid()->model()->index(0, 2).data().toString(), QString("Hello"));
		QCOMPARE(w.editBox()->toPlainText(), QString("Hello"));
		QVERIFY(w.actionByName("edit/redo")->isEnabled());
		w.actionByName("edit/redo")->trigger();
		QCOMPARE(w.grid()->model()->index(0, 2).data().toString(), QString("Changed"));
	}

	void gridSelectionDrivesEditBox() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		w.grid()->selectRow(1);
		QCOMPARE(w.document().ActiveRow(), 1);
		QCOMPARE(w.editBox()->toPlainText(), QString("World"));
	}

	void enterMovesToNextLine() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QTest::keyClick(w.editBox(), Qt::Key_Return);
		QCOMPARE(w.document().ActiveRow(), 1);
		QCOMPARE(w.editBox()->toPlainText(), QString("World"));
		w.editBox()->moveCursor(QTextCursor::End);
		QTest::keyClick(w.editBox(), Qt::Key_Return, Qt::ShiftModifier);
		QCOMPARE(w.editBox()->toPlainText(), QString("World\\N"));
		QCOMPARE(QString::fromStdString(w.document().Line(1)->Text.get()), QString("World\\N"));
		QTest::keyClick(w.editBox(), Qt::Key_Return, Qt::ControlModifier);
		QCOMPARE(w.editBox()->toPlainText(), QString("World\\N\\n"));
	}

	void insertAndDeleteLines() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		w.actionByName("subtitle/insert/after")->trigger();
		QCOMPARE(w.grid()->model()->rowCount(), 3);
		QCOMPARE(w.document().ActiveRow(), 1);
		w.actionByName("edit/line/delete")->trigger();
		QCOMPARE(w.grid()->model()->rowCount(), 2);
		w.actionByName("edit/undo")->trigger();
		QCOMPARE(w.grid()->model()->rowCount(), 3);
	}

	void saveAndReopenProject() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		w.editBox()->setPlainText("Saved text");
		QString out = dir.filePath("out.subbl");
		QString err;
		QVERIFY2(w.SaveFile(out, &err), qPrintable(err));
		QVERIFY(!w.document().IsModified());
		QCOMPARE(w.filePath(), out);
		MainWindow w2;
		QVERIFY2(w2.OpenFile(out, &err), qPrintable(err));
		QCOMPARE(w2.grid()->model()->rowCount(), 2);
		QCOMPARE(w2.grid()->model()->index(0, 2).data().toString(), QString("Saved text"));
		QCOMPARE(w2.filePath(), out);
	}

	void badFileGivesError() {
		QTemporaryDir dir;
		QString path = dir.filePath("bad.subbl");
		QFile f(path);
		f.open(QIODevice::WriteOnly);
		f.write("not a zip");
		f.close();
		MainWindow w;
		QString err;
		QVERIFY(!w.OpenFile(path, &err));
		QVERIFY(!err.isEmpty());
		QVERIFY(!w.OpenFile(dir.filePath("missing.ass"), &err));
	}
};
