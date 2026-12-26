// Offscreen layout and menu checks for the Qt shell.
#pragma once
#include "ass_dialogue.h"
#include "ass_file.h"
#include "../../src/suble/perspective.h"
#include "../../src/suble_qt/core_init.h"
#include "../../src/suble_qt/about_dialog.h"
#include "../../src/suble_qt/attachments_dialog.h"
#include "../../src/suble_qt/autosave_dialog.h"
#include "../../src/suble_qt/fonts_collector_dialog.h"
#ifdef SUBLE_HUNSPELL
#include "../../src/suble_qt/spellcheck_dialog.h"
#include "../../src/suble_qt/custom_words_dialog.h"
#include "../../src/suble_qt/dictionary_dialog.h"
#include "../../src/suble_qt/spellcheck_service.h"
#endif
#include "../../src/suble_qt/document_model.h"
#include "../../src/suble/bubble.h"
#include "../../src/suble/bubble_lines.h"
#include "../../src/suble/shapes.h"
#include "../../src/suble_qt/edit_bar.h"
#include "../../src/suble_qt/edit_box.h"
#include "../../src/suble_qt/log_window.h"
#include "../../src/suble_qt/styling_assistant_dialog.h"
#include "../../src/suble_qt/translation_assistant_dialog.h"
#include "../../src/suble_qt/icons.h"
#include "../../src/suble_qt/main_window.h"
#include "../../src/suble_qt/automation.h"
#include "../../src/suble_qt/automation_dialog.h"
#include "../../src/suble_qt/progress_dialog.h"
#include "../../src/suble_qt/screen_widget.h"
#include "../../src/suble_qt/colours.h"
#include "../../src/suble_qt/grid_delegate.h"
#include "../../src/suble_qt/syntax_highlighter.h"
#include "../../src/suble_qt/theme.h"

#include <QAction>
#include <QComboBox>
#include <QTextLayout>
#include <QDir>
#include <QSettings>
#include <QStatusBar>
#include "../../src/suble_qt/options_dialog.h"
#include "../../src/suble_qt/paths.h"
#include "../../src/suble_qt/i18n.h"
#include "../../src/suble_qt/translations.h"
#include "../../src/suble_qt/export_dialog.h"
#include "../../src/suble_qt/paste_over_dialog.h"
#include "../../src/suble_qt/properties_dialog.h"
#include "../../src/suble_qt/color_picker_dialog.h"
#include "../../src/suble_qt/style_editor_dialog.h"
#include "../../src/suble_qt/style_manager_dialog.h"
#include "../../src/suble_qt/warnings_dialog.h"
#include "suble/warnings.h"

#include <QRegularExpression>

#include "../../src/suble_qt/search_dialog.h"
#include "../../src/suble_qt/select_lines_dialog.h"
#include <QClipboard>
#include <algorithm>
#include <cmath>
#include <QMessageBox>
#include <QGuiApplication>
#include "suble/export.h"
#include "suble/fit_text.h"
#include "suble/text_measure.h"
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QEnterEvent>
#include <QGroupBox>
#include <QPushButton>
#include <QScopeGuard>
#include <QScrollArea>
#include <QShortcut>
#include <QSplitter>
#include <QIcon>
#include <QLineEdit>
#include <QSpinBox>
#include <QWheelEvent>
#include <QFile>
#include <QTreeWidget>
#include <QFileInfo>
#include <QRadioButton>
#include <QTextEdit>
#include <QLabel>
#include <QTextCursor>
#include <QListWidget>
#include <QMenu>
#include <QTimer>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QImage>
#include <QScrollBar>
#include <QSlider>
#include <QStyleOptionSlider>
#include <QTableView>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QToolBar>
#include <QToolButton>
// qtest_widgets.h switches on QTest's widget helpers itself, where the
// build doesn't define QT_WIDGETS_LIB (meson's Qt frameworks on macOS).
#include <QtTest/qtest_widgets.h>
#include <QtTest>
#include <QApplication>
#include <QStyleFactory>
#include <QStyleHints>
#include <QScreen>
#include <QWindow>
#include <QLayout>
#include <QFontMetrics>

#include <optional>

using suble_qt::MainWindow;


static QString Plain(QString s) { return s.remove('&'); }

/// A widget's grab() is in device pixels, larger than the widget's own coordinates on a scaled
/// (high DPI) screen; this is the device-pixel rectangle of a rectangle given in widget coordinates.
/// The edge pixels are left out, as at a fractional scale they mix in what lies next to it.
static QRect DeviceRect(QRect const &logical, QImage const &grabbed) {
	const qreal dpr = grabbed.devicePixelRatio();
	if (dpr == 1.0) return logical.intersected(grabbed.rect());
	const QRect device = QRectF(logical.x() * dpr, logical.y() * dpr, logical.width() * dpr, logical.height() * dpr).toRect();
	return device.adjusted(1, 1, -1, -1).intersected(grabbed.rect());
}

class ShellTest : public QObject {
	Q_OBJECT
private Q_SLOTS:
	void initTestCase() {
		suble_qt::InitCore();
		QCoreApplication::setOrganizationName("SubleTest");
		QSettings().clear();
		QSettings().setValue("screen/fit_widest", false);   // the other tests set their own zoom; one test turns it on
		// Aegisub copies a file as it was when it opens it; the test that checks that turns it on.
		QSettings().setValue("autosave/backup", false);
		// Automation's errors and warnings come here instead of a message box that would wait for a click
		suble_qt::automation::SetMessageHandler([](QString const &message, bool error) {
			AutomationMessages() << (error ? "E " : "W ") + message;
		});
		// Aegisub's include files, which the scripts include, from the source tree
		QSettings().setValue("path/automation/include", QStringLiteral(SUBLE_SOURCE_ROOT "/automation/include/"));
	}

	/// After every test, whatever it did or where it stopped. A test that fails part way through never
	/// reaches its own tidying up, and a detached screen left switched on in the settings has every
	/// test after it open detached -- so one failure took others down with it, far from its cause.
	void cleanup() {
		QSettings().setValue("screen/detached/enabled", false);
		QSettings().setValue("screen/fit_widest", false);
		QSettings().remove("screen/detached/maximized");
		QSettings().remove("screen/detached/last_x");
		QSettings().remove("screen/detached/last_y");
	}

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
			"Export Subtitles...", "Recent", "Script Properties...", "Attachments...", "Image Connection Mode",
			"Fonts Collector...", "New Window", "Exit"}));
	}

	void toolbarOrder() {
		MainWindow w;
		QStringList names;
		// default_toolbar.json's order, a "|" where it has a separator ("") between groups Suble keeps
		for (QAction *a : w.mainToolBar()->actions())
			names << (a->objectName() == "toolbar/separator" ? "|" : a->objectName());
		QCOMPARE(names, (QStringList{
			"subtitle/new", "subtitle/open", "subtitle/save", "|",
			"screen/zoom/in", "screen/zoom/out", "|",
			"tool/style/manager", "subtitle/properties", "subtitle/attachment", "tool/font_collector", "|",
			"am/manager", "|",
			"tool/style/assistant", "tool/translation_assistant", "subtitle/spellcheck", "|",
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

	// What the panes came out at, for a failure message: the splitters' shares and the widths and
	// heights that went with them.
	static QByteArray panes(MainWindow &w) {
		return QString("window %1x%2, pages %3, top %4/%5 of %6, right %7/%8 of %9, "
		               "screen %10x%11, edit %12")
		    .arg(w.width()).arg(w.height())
		    .arg(w.pagesPanel()->width())
		    .arg(w.topSplitter()->sizes().value(0)).arg(w.topSplitter()->sizes().value(1))
		    .arg(w.topSplitter()->width())
		    .arg(w.rightSplitter()->sizes().value(0)).arg(w.rightSplitter()->sizes().value(1))
		    .arg(w.rightSplitter()->height())
		    .arg(w.screen()->width()).arg(w.screen()->height())
		    .arg(w.editBox()->width())
		    .toUtf8();
	}

	void panelGeometry() {
		MainWindow w;
		w.resize(1280, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		auto pos = [&](QWidget *x) { return x->mapTo(&w, QPoint(0, 0)); };
		// Left to right: pages panel, visual tools bar, screen, then the edit box beside the screen.
		QVERIFY(pos(w.pagesPanel()).x() < pos(w.visualToolsBar()).x());
		QVERIFY(pos(w.visualToolsBar()).x() < pos(w.screen()).x());
		QVERIFY2(pos(w.screen()).x() + w.screen()->width() <= pos(w.editBox()).x(),
		         qPrintable(QString("screen x=%1 w=%2, edit x=%3 w=%4, top %5/%6 of %7")
		                        .arg(pos(w.screen()).x()).arg(w.screen()->width())
		                        .arg(pos(w.editBox()).x()).arg(w.editBox()->width())
		                        .arg(w.topSplitter()->sizes().value(0)).arg(w.topSplitter()->sizes().value(1))
		                        .arg(w.topSplitter()->width())));
		// Under the screen, as in Aegisub: the page bar, then the row of controls with the zoom in it.
		QVERIFY(pos(w.screen()).y() < pos(w.seekBar()).y());
		QVERIFY(pos(w.seekBar()).y() < pos(w.zoomBox()).y());
		// the zoom sits at the right end of that row, as Aegisub's video_box has it
		QVERIFY(pos(w.zoomBox()).x() > pos(w.addBubbleButton()).x());
		QVERIFY(qAbs(pos(w.zoomBox()).y() - pos(w.addBubbleButton()).y()) < 40);
		// The edit box and its controls sit at the height of the screen, the grid is below all of them.
		QVERIFY(pos(w.pageSpin()).y() < pos(w.editBox()).y());
		QVERIFY(pos(w.pageSpin()).x() > pos(w.screen()).x() + w.screen()->width() - 1);
		QVERIFY(pos(w.editBox()).y() < pos(w.seekBar()).y());
		QVERIFY(pos(w.seekBar()).y() < pos(w.grid()).y());
		QVERIFY(pos(w.editBox()).y() + w.editBox()->height() <= pos(w.grid()).y());
		// The pages panel is the left column over the full working height.
		QVERIFY(w.pagesPanel()->height() >= w.grid()->geometry().bottom() - w.screen()->geometry().top());
		QCOMPARE(w.grid()->model()->columnCount(), int(suble_qt::DocumentModel::ColumnCount));
	}

	void exitCloses() {
		MainWindow w;
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		w.actionByName("app/exit")->trigger();
		QVERIFY(!w.isVisible());
	}

	static QString WriteAss(QTemporaryDir &dir, bool only_second = false) {
		QString path = dir.filePath("in.ass");
		QFile f(path);
		f.open(QIODevice::WriteOnly);
		f.write("[Script Info]\nScriptType: v4.00+\nPlayResX: 800\nPlayResY: 600\n\n"
		        "[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, "
		        "Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, "
		        "MarginL, MarginR, MarginV, Encoding\n"
		        "Style: Default,Arial,40,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,2,2,10,10,10,1\n\n"
		        "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
		        );
		if (!only_second)
			f.write("Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 1,Hello\n");
		f.write("Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,bubble 2,World\n");
		return path;
	}

	/// The text of dialogue line `row` as the saved script has it.
	static QString LineText(suble::Document const &doc, int row) {
		int seen = 0;
		for (QString const &line : QString::fromStdString(doc.ScriptText()).split('\n'))
			if (line.startsWith("Dialogue:") && seen++ == row) return line.section(',', 9);
		return {};
	}

	/// A script with two styles, Default and Shout.
	static QString WriteAssTwoStyles(QTemporaryDir &dir) {
		QString path = dir.filePath("styles.ass");
		QFile f(path);
		f.open(QIODevice::WriteOnly);
		f.write("[Script Info]\nScriptType: v4.00+\n\n[V4+ Styles]\n"
		        "Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, "
		        "Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, "
		        "Alignment, MarginL, MarginR, MarginV, Encoding\n"
		        "Style: Default,Arial,40,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,2,2,10,10,10,1\n"
		        "Style: Shout,Arial,60,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,1,0,0,0,100,100,0,0,1,2,2,2,10,10,10,1\n\n"
		        "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
		        "Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,Hello\n"
		        "Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,World\n");
		return path;
	}

	/// A script whose first line has override tag blocks.
	static QString WriteAssWithTags(QTemporaryDir &dir, QString const &text) {
		QString path = dir.filePath("tags.ass");
		QFile f(path);
		f.open(QIODevice::WriteOnly);
		f.write("[Script Info]\nScriptType: v4.00+\nPlayResX: 800\nPlayResY: 600\n\n"
		        "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n");
		f.write(("Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,," + text + "\n").toUtf8());
		return path;
	}

	void openAssFillsGrid() {
		QTemporaryDir dir;
		MainWindow w;
		QString err;
		QVERIFY2(w.OpenFile(WriteAss(dir), &err), qPrintable(err));
		QCOMPARE(w.grid()->model()->rowCount(), 2);
		QCOMPARE(w.grid()->model()->index(0, suble_qt::DocumentModel::Text).data().toString(), QString("Hello"));
		QCOMPARE(w.grid()->model()->index(1, suble_qt::DocumentModel::Style).data().toString(), QString("Default"));
		// the number stands on its own: the warning these two bubbles earn for having no text line yet
		// is drawn beside it, in room the grid keeps whether a line is warned about or not
		QCOMPARE(w.grid()->model()->index(1, suble_qt::DocumentModel::Number).data().toString(), QString("2"));
		QVERIFY(!w.grid()->model()->index(1, suble_qt::DocumentModel::Number)
		             .data(suble_qt::DocumentModel::WarningRole).toString().isEmpty());
		QVERIFY(w.filePath().isEmpty());   // an import has no project path yet
		QVERIFY(!w.document().IsModified());
		// The first line is selected and shown in the edit box.
		QCOMPARE(w.editBox()->toPlainText(), QString("Hello"));
	}

	/// A script whose first line carries every field the edit bar shows, with a second to select with it.
	static QString WriteAssFields(QTemporaryDir &dir) {
		QString path = dir.filePath("fields.ass");
		QFile f(path);
		f.open(QIODevice::WriteOnly);
		f.write("[Script Info]\nScriptType: v4.00+\n\n[V4+ Styles]\n"
		        "Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, "
		        "Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, "
		        "Alignment, MarginL, MarginR, MarginV, Encoding\n"
		        "Style: Default,Arial,40,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,2,2,10,10,10,1\n"
		        "Style: Shout,Arial,60,&H000000FF,&H000000FF,&H00000000,&H00000000,1,0,0,0,100,100,0,0,1,2,2,2,10,10,10,1\n\n"
		        "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
		        "Dialogue: 3,0:00:00.00,0:00:01.00,Shout,Alice,10,20,30,blur,Hello\n"
		        "Comment: 0,0:00:01.00,0:00:02.00,Default,Bob,0,0,0,,World\n");
		return path;
	}

	void coloursPageCreditsTheThemes() {
		suble_qt::OptionsDialog d(240, false);
		auto *thanks = d.findChild<QLabel *>("themeCredit");
		QVERIFY(thanks != nullptr);
		QCOMPARE(thanks->text(), suble_qt::T("Aegisub themes by sgt0, thanks to him!"));
		QVERIFY(d.themeCreditButton() != nullptr);
		QCOMPARE(d.themeCreditButton()->toolTip(),
		         QString(suble_qt::OptionsDialog::kThemesUrl));
		// the page keeps the dialog's own background, not a scroll area's lighter one
		auto *scroll = d.findChild<QScrollArea *>();
		QVERIFY(scroll != nullptr);
		QCOMPARE(scroll->viewport()->backgroundRole(), QPalette::Window);
		QCOMPARE(scroll->frameShape(), QFrame::NoFrame);
	}

	/// A script whose lines carry no serial, so the bubbles added in a test start at 1.
	static QString WriteAssNoBubbles(QTemporaryDir &dir) {
		QString path = dir.filePath("plain.ass");
		QFile f(path);
		f.open(QIODevice::WriteOnly);
		f.write("[Script Info]\nScriptType: v4.00+\nPlayResX: 800\nPlayResY: 600\n\n"
		        "[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, "
		        "BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, "
		        "Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
		        "Style: Default,Arial,40,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,2,2,10,10,10,1\n\n"
		        "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
		        "Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,Hello\n");
		return path;
	}

	void bubblesAreAddedWhereTheScreenIsClicked() {
		QSettings settings;
		const QVariant shape = settings.value("bubble/shape");
		auto restore = qScopeGuard([&] {
			if (shape.isValid()) settings.setValue("bubble/shape", shape);
			else settings.remove("bubble/shape");
		});
		settings.setValue("bubble/shape", "oval");

		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 400, 600)));
		const int lines = w.document().LineCount();

		// a double-click on empty space puts a bubble there, on the page that was clicked
		const QRect page = w.screen()->PageRect(0);
		const QPointF point(80, 120);
		w.screen()->on_double_click(0, point);
		QCOMPARE(w.document().LineCount(), lines + 1);
		const int row = w.document().ActiveRow();
		QCOMPARE(QString::fromStdString(w.document().Line(row)->Effect.get()), QString("bubble 1"));
		QCOMPARE(w.document().PageOfLine(row).value_or(99), size_t(0));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("add bubble"));
		auto box = suble::ReadBubble(*w.document().Line(row));
		QVERIFY(box.has_value());
		QCOMPARE(box->shape, suble::FindShape("oval"));    // the shape the picker is set to
		// \pos is in the script's coordinates, not page pixels: this script says PlayResX 800 and the
		// page is 400 wide, so a click at 80 px is 160 script units across
		const double units = suble::ScriptUnitsPerPixel(w.document().Ass(), 400);
		QCOMPARE(units, 2.0);
		QVERIFY(qAbs(box->x + box->width / 2 - point.x() * units) < 0.05);
		QVERIFY(qAbs(box->y + box->height / 2 - point.y() * units) < 0.05);
		// the number box is drawn where the bubble really is, in page pixels
		QVERIFY(qAbs(w.screen()->BubbleMarks().front().corner.x() - box->x / units) < 0.05);
		QVERIFY(page.isValid());

		// a double-click on that bubble gives it a text line, and again picks the same line
		w.screen()->on_double_click(0, point);
		QCOMPARE(w.document().LineCount(), lines + 2);
		const int text_row = w.document().ActiveRow();
		QCOMPARE(QString::fromStdString(w.document().Line(text_row)->Effect.get()), QString("text 1"));
		QCOMPARE(w.document().Line(text_row)->Layer, 1);
		w.document().SetSelection({0}, 0);
		w.screen()->on_double_click(0, point);
		QCOMPARE(w.document().LineCount(), lines + 2);
		QCOMPARE(w.document().ActiveRow(), text_row);

		// outside every bubble a second one is added, with the next number
		w.screen()->on_double_click(1, QPointF(200, 300));
		QCOMPARE(QString::fromStdString(w.document().Line(w.document().ActiveRow())->Effect.get()),
		         QString("bubble 2"));
		QCOMPARE(w.document().PageOfLine(w.document().ActiveRow()).value_or(99), size_t(1));

		// the number boxes follow the bubbles, and the toggle takes them away
		QCOMPARE(w.screen()->BubbleMarks().size(), size_t(2));
		QCOMPARE(w.screen()->BubbleMarks().front().number, 1);
		w.actionByName("bubble/numbers")->trigger();
		QVERIFY(w.screen()->BubbleMarks().empty());
		QVERIFY(!w.numbersBox()->isChecked());
		w.actionByName("bubble/numbers")->trigger();
		QCOMPARE(w.screen()->BubbleMarks().size(), size_t(2));

		// a snapshot never shows them: they are drawn on the screen, not into the page
		QImage snapshot = w.screen()->RenderPage(0);
		QCOMPARE(snapshot.size(), QSize(400, 600));
	}

	void undoInTheEditBoxUndoesTheDocument() {
		QTemporaryDir dir;
		MainWindow w;
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 400, 600)));
		const int lines = w.document().LineCount();

		// adding a bubble puts the caret in the edit box; Ctrl+Z there must still undo the document,
		// as it does in Aegisub, instead of being eaten by the text widget's own stack
		w.screen()->on_double_click(0, QPointF(100, 100));
		QCOMPARE(w.document().LineCount(), lines + 1);
		QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(w.editBox()));
		QTest::keyClick(w.editBox(), Qt::Key_Z, Qt::ControlModifier);
		QCOMPARE(w.document().LineCount(), lines);

		// and the same after a text line is added
		w.screen()->on_double_click(0, QPointF(100, 100));
		w.AddTextForBubble(w.document().ActiveRow());
		QCOMPARE(w.document().LineCount(), lines + 2);
		QTest::keyClick(w.editBox(), Qt::Key_Z, Qt::ControlModifier);
		QCOMPARE(w.document().LineCount(), lines + 1);
		QTest::keyClick(w.editBox(), Qt::Key_Y, Qt::ControlModifier);
		QCOMPARE(w.document().LineCount(), lines + 2);
	}

	void dragToolMovesABubbleWithItsText() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 400, 600)));
		// the tools Aegisub has, with its own names and shortcuts
		QCOMPARE(Plain(w.actionByName("visual/standard")->text()), QString("Standard"));
		// they are switches, not commands: nothing else enables them, so they must come up enabled
		for (const char *tool : {"visual/standard", "visual/drag", "visual/scale"})
			QVERIFY2(w.actionByName(tool)->isEnabled(), tool);
		QCOMPARE(w.actionByName("visual/standard")->shortcut(), QKeySequence("A"));
		QCOMPARE(w.actionByName("visual/drag")->shortcut(), QKeySequence("S"));
		QCOMPARE(w.actionByName("visual/scale")->shortcut(), QKeySequence("H"));
		QVERIFY(w.actionByName("visual/position") == nullptr);   // Aegisub has no such tool

		w.screen()->on_double_click(0, QPointF(100, 150));   // Standard: a bubble lands here
		const int bubble = w.document().ActiveRow();
		w.AddTextForBubble(bubble);
		const int text = w.document().ActiveRow();
		const double units = w.ScriptUnits(0);
		auto box = suble::ReadBubble(*w.document().Line(bubble));
		QVERIFY(box.has_value());
		const QString before = QString::fromStdString(w.document().Line(text)->Text.get());

		// the drag tool grabs the bubble and moves it; the text line comes along. The button is
		// clicked the way a person clicks it, not by setting the action.
		for (auto *child : w.visualToolsBar()->findChildren<QWidget *>())
			if (child->property("text").toString() == "Drag")
				QTest::mouseClick(child, Qt::LeftButton, Qt::NoModifier, child->rect().center());
		QVERIFY(w.actionByName("visual/drag")->isChecked());
		QVERIFY(w.visualTools().CurrentTool() == suble_qt::VisualTools::Tool::Drag);
		// Aegisub's position features: a square with a cross on every line that can be grabbed, and
		// the ones on selected lines are coloured apart
		QVERIFY(!w.screen()->CurrentToolMarks().empty());
		QVERIFY(w.screen()->CurrentToolMarks().front().handles.size() >= 2);
		QCOMPARE(w.screen()->CurrentToolMarks().front().selected.size(),
		         w.screen()->CurrentToolMarks().front().handles.size());
		// picking another line in the grid alone changes which feature that is
		const auto selected_before = w.screen()->CurrentToolMarks().front().selected;
		w.document().SetSelection({bubble}, bubble);
		QVERIFY(w.screen()->CurrentToolMarks().front().selected != selected_before);
		const QPointF grab(box->x / units + 10, box->y / units + 10);
		QVERIFY(w.screen()->on_press(0, grab, QPoint(0, 0)));
		w.screen()->on_drag(grab + QPointF(30, 20), QPoint(30, 20));
		w.screen()->on_release();

		auto moved = suble::ReadBubble(*w.document().Line(bubble));
		QVERIFY(moved.has_value());
		QVERIFY(qAbs(moved->x - (box->x + 30 * units)) < 0.05);
		QVERIFY(qAbs(moved->y - (box->y + 20 * units)) < 0.05);
		QVERIFY(QString::fromStdString(w.document().Line(text)->Text.get()) != before);
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("visual typesetting"));

		// one drag is one undo step, and it puts both lines back
		w.actionByName("edit/undo")->trigger();
		QCOMPARE(suble::ReadBubble(*w.document().Line(bubble))->x, box->x);
		QCOMPARE(QString::fromStdString(w.document().Line(text)->Text.get()), before);

		// with linked move off the text stays where it is
		w.SetLinkedMove(false);
		QVERIFY(w.screen()->on_press(0, grab, QPoint(0, 0)));
		w.screen()->on_drag(grab + QPointF(10, 0), QPoint(10, 0));
		w.screen()->on_release();
		QCOMPARE(QString::fromStdString(w.document().Line(text)->Text.get()), before);
		w.SetLinkedMove(true);
	}

	void scaleToolResizesTheBubble() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 400, 600)));
		w.AddBubble(*suble::FindShape("rectangle"));
		const int row = w.document().ActiveRow();
		const auto box = suble::ReadBubble(*w.document().Line(row));
		QVERIFY(box.has_value());

		// Aegisub's scale tool: the size follows the mouse, 1.25 percent to the pixel, up to the right
		w.actionByName("visual/scale")->setChecked(true);
		// the guides show the line that is selected now, and follow a change of selection on their own
		QVERIFY(!w.screen()->CurrentToolMarks().empty());
		QCOMPARE(w.screen()->CurrentToolMarks().front().scale_x, box->width);
		w.document().SetSelection({0}, 0);
		QVERIFY(w.screen()->CurrentToolMarks().empty() ||
		        w.screen()->CurrentToolMarks().front().scale_x != box->width);
		w.document().SetSelection({row}, row);
		QVERIFY(w.screen()->on_press(0, QPointF(10, 10), QPoint(100, 100)));
		w.screen()->on_drag(QPointF(50, 10), QPoint(140, 60));
		w.screen()->on_release();
		const auto bigger = suble::ReadBubble(*w.document().Line(row));
		QVERIFY(qAbs(bigger->width - (box->width + 40 * 1.25)) < 0.05);
		QVERIFY(qAbs(bigger->height - (box->height + 40 * 1.25)) < 0.05);
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("visual typesetting"));

		// a double-click in the Drag tool moves the selection so the active line lands there,
		// as Aegisub's VisualToolDrag::OnDoubleClick does
		w.actionByName("visual/drag")->setChecked(true);
		w.screen()->on_double_click(0, QPointF(60, 70));
		const auto moved = suble::ReadBubble(*w.document().Line(row));
		QCOMPARE(moved->x, 60 * w.ScriptUnits(0));
		QCOMPARE(moved->y, 70 * w.ScriptUnits(0));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("positioning"));
	}

	void bubblesAreRenumberedTogether() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 400, 600)));
		auto *shape = suble::FindShape("rectangle");
		QVERIFY(shape != nullptr);

		w.AddBubble(*shape);
		const int first = w.document().ActiveRow();
		w.AddTextForBubble(first);
		w.AddBubble(*shape);
		const int second = w.document().ActiveRow();
		w.AddTextForBubble(second);
		// the first bubble and its text go, so the numbers now start at 2
		w.document().DeleteLines({first, first + 1});
		QCOMPARE(QString::fromStdString(w.document().Line(w.document().LineCount() - 2)->Effect.get()),
		         QString("bubble 2"));

		w.RenumberBubbles();
		QCOMPARE(QString::fromStdString(w.document().Line(w.document().LineCount() - 2)->Effect.get()),
		         QString("bubble 1"));
		QCOMPARE(QString::fromStdString(w.document().Line(w.document().LineCount() - 1)->Effect.get()),
		         QString("text 1"));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("renumber bubbles"));
	}

	// A copied bubble is a bubble of its own: the copy takes the next free number as it is made, and
	// a file that already holds two bubbles of one number is put right by Renumber.
	void copiedBubblesGetNumbersOfTheirOwn() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 400, 600)));
		auto *shape = suble::FindShape("rectangle");
		QVERIFY(shape != nullptr);
		w.AddBubble(*shape);
		const int bubble = w.document().ActiveRow();
		w.AddTextForBubble(bubble);
		const int before = w.document().LineCount();
		auto effect = [&](int row) {
			return QString::fromStdString(w.document().Line(row)->Effect.get());
		};
		QCOMPARE(effect(bubble), QString("bubble 1"));
		QCOMPARE(effect(bubble + 1), QString("text 1"));

		// duplicating the pair makes a second bubble, not a second line of the first
		w.document().SetSelection({bubble, bubble + 1}, bubble);
		w.actionByName("edit/line/duplicate")->trigger();
		QCOMPARE(w.document().LineCount(), before + 2);
		QCOMPARE(effect(bubble + 2), QString("bubble 2"));
		QCOMPARE(effect(bubble + 3), QString("text 2"));

		// and so does pasting one
		w.document().SetSelection({bubble, bubble + 1}, bubble);
		w.actionByName("edit/line/copy")->trigger();
		const int last = w.document().LineCount() - 1;
		w.document().SetSelection({last}, last);
		w.actionByName("edit/line/paste")->trigger();
		QCOMPARE(w.document().LineCount(), before + 4);
		QStringList numbers;
		for (int r = 0; r < w.document().LineCount(); ++r) numbers << effect(r);
		QVERIFY2(numbers.count("bubble 3") == 1 && numbers.count("text 3") == 1,
		         qPrintable(numbers.join(" | ")));
		QVERIFY2(numbers.count("bubble 1") == 1, qPrintable(numbers.join(" | ")));

		// a file copied the old way, with two bubbles on one number, comes right again
		w.document().Edit();
		for (int r = 0; r < w.document().LineCount(); ++r) {
			if (effect(r) == "bubble 3") w.document().Line(r)->Effect = "bubble 1";
			if (effect(r) == "text 3") w.document().Line(r)->Effect = "text 1";
		}
		w.document().Commit("as an older copy left it", suble::DocumentChange::Kind::LineText);
		w.RenumberBubbles();
		QStringList fixed;
		for (int r = 0; r < w.document().LineCount(); ++r) fixed << effect(r);
		QCOMPARE(fixed.count("bubble 1"), 1);
		QCOMPARE(fixed.count("bubble 2"), 1);
		QCOMPARE(fixed.count("bubble 3"), 1);
	}

	// The shapes the owner asked for: the rectangle a quarter turn round, and two boxes joined at a
	// corner, 1.7 rectangles wide and 1.1 tall.
	void newShapesComeOutTheRightSize() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 800, 900)));
		auto box_of = [&](char const *id) {
			auto *shape = suble::FindShape(id);
			Q_ASSERT(shape);
			w.AddBubble(*shape);
			return suble::ReadBubble(*w.document().Line(w.document().ActiveRow()));
		};
		const auto flat = box_of("rectangle");
		const auto turned = box_of("rectangle90");
		const auto joined = box_of("connected");
		QVERIFY(flat && turned && joined);
		QVERIFY(flat->shape && turned->shape && joined->shape);
		// the drawing says which of the two rectangles it is, so a saved bubble reads back as itself
		QCOMPARE(QString::fromStdString(std::string(turned->shape->id)), QString("rectangle90"));
		QVERIFY(qAbs(turned->width - flat->height) < 0.01);
		QVERIFY(qAbs(turned->height - flat->width) < 0.01);
		// the pair is two turned rectangles stacked, stepped sideways: 1.4 of them across, 1.7 down
		QVERIFY(qAbs(joined->width - flat->height * 1.4) < 0.01);
		QVERIFY(qAbs(joined->height - flat->width * 1.7) < 0.01);
		QVERIFY(qAbs(joined->width * 0.715 - turned->width) < 0.5);    // each box is a turned rectangle
		QVERIFY(qAbs(joined->height * 0.588 - turned->height) < 0.5);
		// it holds a text line in each box, so it has an area for each
		QCOMPARE(joined->TextAreaCount(), size_t(2));
		const suble::ShapeRect upper = joined->TextArea(0), lower = joined->TextArea(1);
		QVERIFY(upper.width > joined->width * 0.6 && upper.height > joined->height * 0.45);
		QVERIFY(qAbs(upper.width - lower.width) < 0.01 && qAbs(upper.height - lower.height) < 0.01);
		QVERIFY(upper.x > lower.x && upper.y < lower.y);   // the upper box is the one stepped right
	}

	void vectorClipEditsTheShape() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 900);
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 400, 600)));
		auto *shape = suble::FindShape("rectangle");
		w.AddBubble(*shape);
		w.AddTextForBubble(w.document().ActiveRow());
		const int text = w.document().ActiveRow();
		const double units = w.ScriptUnits(0);   // two script units to the page pixel
		auto line_text = [&] { return QString::fromStdString(w.document().Line(text)->Text.get()); };
		w.document().SetLineText(text, "{\\an5\\pos(400,300)\\clip(m 100 100 l 300 100 l 300 500 l 100 500)}Clip");
		w.document().SetSelection({text}, text);

		// the tool's own bar comes with the tool and goes with it
		QVERIFY(!w.vectorClipBar()->isVisible() || !w.isVisible());
		QCOMPARE(w.vectorClipBar()->actions().size(), qsizetype(8));
		w.actionByName("visual/vector_clip")->setChecked(true);
		QVERIFY(w.visualTools().CurrentTool() == suble_qt::VisualTools::Tool::VectorClip);
		QVERIFY(w.visualTools().CurrentClipMode() == suble_qt::VisualTools::ClipMode::Drag);

		// the clip is read into the spline: a move and three lines, with a control point each
		QCOMPARE(w.visualTools().spline().size(), size_t(4));
		auto const &marks = w.screen()->CurrentToolMarks().front();
		QCOMPARE(marks.points.size(), size_t(4));
		bool shaded = false;
		for (auto const &drawn : marks.shapes)
			if (drawn.kind == suble_qt::VisualTools::Shape::Kind::Shade) shaded = true;
		QVERIFY(shaded);

		// dragging a control point moves it, and the clip is written again
		QVERIFY(w.screen()->on_press(0, QPointF(300 / units, 100 / units), QPoint(0, 0)));
		w.screen()->on_drag(QPointF(350 / units, 120 / units), QPoint(0, 0));
		w.screen()->on_release();
		QVERIFY2(line_text().contains("l 350 120"), qPrintable(line_text()));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("visual typesetting"));

		// Line mode appends a straight segment where it is clicked
		w.actionByName("visual/vclip/line")->setChecked(true);
		QVERIFY(w.visualTools().CurrentClipMode() == suble_qt::VisualTools::ClipMode::Line);
		QVERIFY(w.screen()->on_press(0, QPointF(20, 30), QPoint(0, 0)));
		w.screen()->on_release();
		QCOMPARE(w.visualTools().spline().size(), size_t(5));
		QVERIFY2(line_text().contains("40 60"), qPrintable(line_text()));

		// Bicubic appends a curve, which brings its two handles with it
		w.actionByName("visual/vclip/bicubic")->setChecked(true);
		QVERIFY(w.screen()->on_press(0, QPointF(60, 260), QPoint(0, 0)));
		w.screen()->on_drag(QPointF(80, 280), QPoint(0, 0));
		w.screen()->on_release();
		QVERIFY2(line_text().contains("b "), qPrintable(line_text()));
		const size_t curves = w.visualTools().spline().size();
		QCOMPARE(curves, size_t(6));
		// three features for a bezier: two square handles and the point it ends at
		int squares = 0;
		for (auto const &point : w.screen()->CurrentToolMarks().front().points)
			if (point.square) ++squares;
		QCOMPARE(squares, 2);

		// Convert turns that curve back into a line
		w.actionByName("visual/vclip/convert")->setChecked(true);
		QVERIFY(w.screen()->on_press(0, QPointF(80, 280), QPoint(0, 0)));
		w.screen()->on_release();
		squares = 0;
		for (auto const &point : w.screen()->CurrentToolMarks().front().points)
			if (point.square) ++squares;
		QCOMPARE(squares, 0);

		// Insert adds a control point on the shape, Remove takes one away again
		w.actionByName("visual/vclip/insert")->setChecked(true);
		QVERIFY(w.screen()->on_press(0, QPointF(100, 100), QPoint(0, 0)));
		w.screen()->on_release();
		QCOMPARE(w.visualTools().spline().size(), curves + 1);
		w.actionByName("visual/vclip/remove")->setChecked(true);
		QVERIFY(w.screen()->on_press(0, QPointF(350 / units, 120 / units), QPoint(0, 0)));
		w.screen()->on_release();
		QCOMPARE(w.visualTools().spline().size(), curves);

		// Freehand draws a chain of lines and hands the tool back to Drag when the button comes up
		w.actionByName("visual/vclip/freehand")->setChecked(true);
		QVERIFY(w.screen()->on_press(0, QPointF(20, 20), QPoint(0, 0)));
		for (int i = 1; i <= 6; ++i) w.screen()->on_drag(QPointF(20 + i * 60, 20 + i * 60), QPoint(0, 0));
		w.screen()->on_release();
		QVERIFY(w.visualTools().spline().size() > 3);
		QVERIFY(w.visualTools().CurrentClipMode() == suble_qt::VisualTools::ClipMode::Drag);
		QVERIFY(w.actionByName("visual/vclip/drag")->isChecked());
		QVERIFY2(line_text().contains("\\clip(m 40 40"), qPrintable(line_text()));   // page pixels are two script units here

		// A rectangle clip is read as the drawing of that rectangle, and an \iclip stays inverted
		w.document().SetLineText(text, "{\\an5\\pos(400,300)\\iclip(100,100,300,500)}Clip");
		w.document().SetSelection({text}, text);
		w.visualTools().RefreshSpline(true);
		w.RefreshToolMarks();
		QCOMPARE(w.visualTools().spline().size(), size_t(4));
		for (auto const &drawn : w.screen()->CurrentToolMarks().front().shapes)
			if (drawn.kind == suble_qt::VisualTools::Shape::Kind::Shade) QVERIFY(drawn.inverted);
		w.actionByName("visual/vclip/line")->setChecked(true);
		QVERIFY(w.screen()->on_press(0, QPointF(30, 30), QPoint(0, 0)));
		w.screen()->on_release();
		QVERIFY2(line_text().contains("\\iclip(m 100 100"), qPrintable(line_text()));
	}

	void rotationToolsTurnTheLine() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 400, 600)));
		auto *shape = suble::FindShape("rectangle");
		w.AddBubble(*shape);
		w.AddTextForBubble(w.document().ActiveRow());
		const int text = w.document().ActiveRow();
		const double units = w.ScriptUnits(0);   // 2 script units to the page pixel here
		w.document().SetLineText(text, "{\\an5\\pos(400,300)}Turn me");
		w.document().SetSelection({text}, text);

		// Rotate Z, with Aegisub's own shortcut
		QCOMPARE(w.actionByName("visual/rotate/z")->shortcut(), QKeySequence("D"));
		QCOMPARE(w.actionByName("visual/rotate/xy")->shortcut(), QKeySequence("F"));
		QCOMPARE(w.actionByName("visual/clip")->shortcut(), QKeySequence("J"));
		QCOMPARE(w.actionByName("visual/vector_clip")->shortcut(), QKeySequence("K"));
		w.actionByName("visual/rotate/z")->setChecked(true);
		QVERIFY(w.visualTools().CurrentTool() == suble_qt::VisualTools::Tool::RotateZ);

		// the ring, its six markers and the \org triangle are drawn for the active line
		QVERIFY(!w.screen()->CurrentToolMarks().empty());
		auto const &marks = w.screen()->CurrentToolMarks().front();
		QCOMPARE(marks.triangles.size(), size_t(1));
		int rings = 0;
		for (auto const &drawn : marks.shapes)
			if (drawn.kind == suble_qt::VisualTools::Shape::Kind::Ring) ++rings;
		QCOMPARE(rings, 7);   // the ring itself and the six markers around it

		// turning: the press takes the angle it started at, the move writes \frz
		const QPointF pivot(400 / units, 300 / units);
		QVERIFY(w.screen()->on_press(0, pivot + QPointF(40, 0), QPoint(0, 0)));
		w.screen()->on_drag(pivot + QPointF(0, -40), QPoint(0, 0));
		w.screen()->on_release();
		QString turned = QString::fromStdString(w.document().Line(text)->Text.get());
		QVERIFY2(turned.contains("\\frz90"), qPrintable(turned));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("visual typesetting"));

		// the \org feature moves the point it turns about, for the whole selection
		QVERIFY(w.screen()->on_press(0, pivot, QPoint(0, 0)));
		w.screen()->on_drag(pivot + QPointF(20, 10), QPoint(0, 0));
		w.screen()->on_release();
		turned = QString::fromStdString(w.document().Line(text)->Text.get());
		QVERIFY2(turned.contains("\\org(440,320)"), qPrintable(turned));

		// Rotate XY: the mouse step is doubled, down is positive X and right is positive Y
		w.document().SetLineText(text, "{\\an5\\pos(400,300)}Turn me");
		w.actionByName("visual/rotate/xy")->setChecked(true);
		QVERIFY(w.visualTools().CurrentTool() == suble_qt::VisualTools::Tool::RotateXY);
		QVERIFY(w.screen()->on_press(0, pivot + QPointF(60, 60), QPoint(100, 100)));
		w.screen()->on_drag(pivot + QPointF(70, 70), QPoint(110, 120));
		w.screen()->on_release();
		const QString rotated = QString::fromStdString(w.document().Line(text)->Text.get());
		QVERIFY2(rotated.contains("\\frx") && rotated.contains("\\fry"), qPrintable(rotated));
		// The grid is drawn as half-lines that fade out from the centre axes, as Aegisub's colour
		// array does, over the three axis vectors and their arrow tops.
		int halves = 0, solid = 0;
		double centre_alpha = 0, rim_alpha = 1;
		for (auto const &drawn : w.screen()->CurrentToolMarks().front().shapes) {
			if (drawn.kind != suble_qt::VisualTools::Shape::Kind::Line) continue;
			if (drawn.pen_alpha_end < 0) { ++solid; continue; }
			++halves;
			QCOMPARE(drawn.pen_alpha_end, 0.0);   // nothing at the far end
			centre_alpha = std::max(centre_alpha, drawn.pen_alpha);
			rim_alpha = std::min(rim_alpha, drawn.pen_alpha);
		}
		QCOMPARE(halves, 124);   // 31 lines each way, each in two halves
		QCOMPARE(solid, 12);     // three axes and three segments per arrow top
		QCOMPARE(centre_alpha, 1.0);              // the lines over the axes are full strength
		QCOMPARE(rim_alpha, 1 - 0.9);             // the outermost are dimmed by 0.9/radius a line
	}

	// The perspective tool, ported from arch1t3cht's Aegisub fork (requirements section 7).
	void perspectiveToolFitsTextIntoAQuad() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 800, 1000)));
		auto *shape = suble::FindShape("rectangle");
		w.AddBubble(*shape);
		w.AddTextForBubble(w.document().ActiveRow());
		const int text = w.document().ActiveRow();
		w.document().SetLineText(text, "{\\an5\\pos(400,400)}Perspective");
		w.document().SetSelection({text}, text);

		QCOMPARE(w.actionByName("visual/perspective")->shortcut(), QKeySequence("G"));
		w.actionByName("visual/perspective")->setChecked(true);
		QVERIFY(w.visualTools().CurrentTool() == suble_qt::VisualTools::Tool::Perspective);

		// The quad starts as the box the text covers: centred on \pos, since this line is \an5.
		std::vector<QPointF> quad = w.visualTools().PerspectiveQuad();
		QCOMPARE(quad.size(), size_t(4));
		QVERIFY(qAbs((quad[0].x() + quad[1].x()) / 2 - 400) < 0.5);
		QVERIFY(qAbs((quad[0].y() + quad[3].y()) / 2 - 400) < 0.5);
		QVERIFY(quad[1].x() > quad[0].x() && quad[3].y() > quad[0].y());
		// its own bar is shown with the tool, and nothing else's is
		QVERIFY(w.perspectiveBar()->isVisibleTo(&w));
		QVERIFY(!w.vectorClipBar()->isVisibleTo(&w));

		// Dragging a corner turns the line: the tags it writes draw that very quad again.
		QVERIFY(w.screen()->on_press(0, quad[1], QPoint(0, 0)));
		const QPointF moved = quad[1] + QPointF(60, -40);
		w.screen()->on_drag(moved, QPoint(0, 0));
		w.screen()->on_release();
		const QString turned = QString::fromStdString(w.document().Line(text)->Text.get());
		QVERIFY2(turned.contains("\\frx") || turned.contains("\\fry"), qPrintable(turned));
		QVERIFY2(turned.contains("\\org("), qPrintable(turned));
		std::vector<QPointF> after = w.visualTools().PerspectiveQuad();
		QVERIFY2(QLineF(after[1], moved).length() < 0.5,
		         qPrintable(QString("corner went to %1,%2 instead of %3,%4")
		                        .arg(after[1].x()).arg(after[1].y()).arg(moved.x()).arg(moved.y())));
		// the other three corners stayed where they were
		for (int i : {0, 2, 3}) QVERIFY(QLineF(after[i], quad[i]).length() < 0.5);

		// \org mode: the button cycles Center, No \fax, Keep, and Keep is the one with a feature of
		// its own on the \org point (two triangles: the middle of the quad and \org).
		QAction *org = w.actionByName("visual/persp/orgmode");
		QVERIFY(org->text().contains("Center"));
		org->trigger();
		QVERIFY2(org->text().contains("fax"), qPrintable(org->text()));
		org->trigger();
		QVERIFY(org->text().contains("Keep"));
		QCOMPARE(w.visualTools().PerspSettings() & suble_qt::VisualTools::PerspOrgMode,
		         int(suble_qt::VisualTools::PerspOrgKeep));
		QCOMPARE(w.screen()->CurrentToolMarks().front().triangles.size(), size_t(2));
		org->trigger();
		QVERIFY(org->text().contains("Center"));
		QCOMPARE(w.screen()->CurrentToolMarks().front().triangles.size(), size_t(1));

		// The surrounding plane: a second quad around the first, with a corner of its own, and the
		// lock button only means something while it is shown.
		QVERIFY(!w.actionByName("visual/persp/lock_outer")->isEnabled());
		w.actionByName("visual/persp/plane")->setChecked(true);
		QVERIFY(w.actionByName("visual/persp/lock_outer")->isEnabled());
		std::vector<QPointF> outer = w.visualTools().PerspectiveQuad(true);
		std::vector<QPointF> inner = w.visualTools().PerspectiveQuad();
		QVERIFY(outer[0].x() < inner[0].x() && outer[0].y() < inner[0].y());
		QVERIFY(outer[2].x() > inner[2].x() && outer[2].y() > inner[2].y());
		QCOMPARE(w.screen()->CurrentToolMarks().front().points.size(), size_t(8));

		// A drag with the plane shown saves it on the line, so it is the same plane next time.
		QVERIFY(w.screen()->on_press(0, outer[0], QPoint(0, 0)));
		w.screen()->on_drag(outer[0] + QPointF(-30, -20), QPoint(0, 0));
		w.screen()->on_release();
		bool saved = false;
		for (auto const &extra : w.document().Ass().GetExtradata(w.document().Line(text)->ExtradataIds.get()))
			saved = saved || extra.key == suble::kAmbientPlaneKey;
		QVERIFY(saved);
		const std::vector<QPointF> plane = w.visualTools().PerspectiveQuad(true);
		w.actionByName("visual/standard")->setChecked(true);
		w.actionByName("visual/perspective")->setChecked(true);
		const std::vector<QPointF> again = w.visualTools().PerspectiveQuad(true);
		for (int i = 0; i < 4; ++i) QVERIFY(QLineF(plane[i], again[i]).length() < 1);

		// The grid is the rotate X/Y one, drawn only when its button is on.
		auto fading = [&] {
			int lines = 0;
			for (auto const &drawn : w.screen()->CurrentToolMarks().front().shapes)
				if (drawn.pen_alpha_end >= 0) ++lines;
			return lines;
		};
		QCOMPARE(fading(), 0);
		w.actionByName("visual/persp/grid")->setChecked(true);
		QCOMPARE(fading(), 124);
	}

	// Aegisub's edit box squeezes nothing: its rows keep the size the controls were given, the boxes
	// with a proportion give way to nothing, and what is past the panel's edge is simply not drawn.
	// The one thing that moves is the button row (subs_edit_box.cpp OnSize).
	void editBarClipsWhatDoesNotFit() {
		suble_qt::EditBar bar;
		bar.resize(900, bar.sizeHint().height());
		bar.show();
		QVERIFY(QTest::qWaitForWindowExposed(&bar));
		auto *comment = bar.findChild<QCheckBox *>("commentBox");
		auto *effect = bar.findChild<QComboBox *>("effectBox");
		auto *layer = bar.findChild<QSpinBox *>("layerSpin");
		auto *bold = bar.findChild<QPushButton *>("boldButton");
		auto *show_original = bar.findChild<QCheckBox *>("showOriginalBox");
		QVERIFY(comment && effect && layer && bold && show_original);
		auto row_of = [&](QWidget *control) { return control->mapTo(&bar, QPoint(0, 0)).y(); };
		// controls of different heights are centred on their row, so a few pixels apart is one row
		auto same_row = [&](QWidget *a, QWidget *b) { return qAbs(row_of(a) - row_of(b)) < 10; };
		const int spin = layer->width(), button = bold->width();

		// Wide: the buttons sit on the fields' own row, with Show Original at their end
		QVERIFY(same_row(bold, layer));
		QVERIFY(same_row(show_original, bold));
		QVERIFY(!same_row(layer, comment));
		QVERIFY(effect->width() > 100);   // the stretched boxes take what the row has over
		const int two_rows = bar.sizeHint().height();

		// Narrow: the buttons drop to a row of their own, and that is the only row that moves
		bar.resize(240, bar.sizeHint().height());
		QApplication::processEvents();
		QVERIFY2(!same_row(bold, layer) && row_of(bold) > row_of(layer),
		         "the buttons should have dropped to their own row");
		QVERIFY(same_row(show_original, bold));   // Show Original goes with them
		QVERIFY(same_row(effect, comment));       // the actor and the effect do not move
		QVERIFY(bar.sizeHint().height() > two_rows);

		// Nothing is squeezed: the fixed controls keep their size, the stretched ones give way, and
		// what is left over the edge is cut off by the panel.
		QCOMPARE(layer->width(), spin);
		QCOMPARE(bold->width(), button);
		QVERIFY2(effect->width() < 60, qPrintable(QString("effect %1 wide").arg(effect->width())));
		QVERIFY2(bold->mapTo(&bar, QPoint(0, 0)).x() + bold->width() * 10 > bar.width(),
		         "the button row should run past the edge of the panel");

		// Narrower still: the same rows, still unsqueezed
		bar.resize(120, bar.sizeHint().height());
		QApplication::processEvents();
		QCOMPARE(layer->width(), spin);
		QCOMPARE(bold->width(), button);
		QVERIFY(same_row(effect, comment));
		// by now the stretched boxes have nothing left, and the fixed controls alone fill the row
		QVERIFY2(effect->width() < 15, qPrintable(QString("effect %1 wide").arg(effect->width())));

		// and the panel's minimum does not hold the window open: it may be made as narrow as it likes
		QCOMPARE(bar.minimumSizeHint().width(), 0);
	}

	// A bubble and its text belong on the same page, so the page spin takes the whole group with it.
	void thePageSpinMovesTheWholeBubble() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 4, 400, 600)));
		w.AddBubble(*suble::FindShape("rectangle"));
		const int bubble = w.document().ActiveRow();
		w.AddTextForBubble(bubble);
		const int text = w.document().ActiveRow();
		QCOMPARE(int(*w.document().PageOfLine(bubble)), 0);
		QCOMPARE(int(*w.document().PageOfLine(text)), 0);

		// picking the bubble alone and moving it takes its text along
		w.document().SetSelection({bubble}, bubble);
		w.pageSpin()->setValue(3);
		QCOMPARE(int(*w.document().PageOfLine(bubble)), 2);
		QCOMPARE(int(*w.document().PageOfLine(text)), 2);

		// and so does picking the text line
		w.document().SetSelection({text}, text);
		w.pageSpin()->setValue(2);
		QCOMPARE(int(*w.document().PageOfLine(bubble)), 1);
		QCOMPARE(int(*w.document().PageOfLine(text)), 1);

		// with linked move off, only what is picked moves, as dragging does
		w.actionByName("bubble/linked_move")->trigger();
		w.document().SetSelection({text}, text);
		w.pageSpin()->setValue(4);
		QCOMPARE(int(*w.document().PageOfLine(text)), 3);
		QCOMPARE(int(*w.document().PageOfLine(bubble)), 1);
		w.actionByName("bubble/linked_move")->trigger();
	}

	// A shape made of two boxes holds a text line in each, as the sample panel does: one per box,
	// each fitted to its own box.
	void connectedBubblesHoldATextLinePerBox() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 700, 900)));
		w.AddBubble(*suble::FindShape("connected"));
		const int bubble = w.document().ActiveRow();
		const auto box = suble::ReadBubble(*w.document().Line(bubble));
		QVERIFY(box);
		QCOMPARE(box->TextAreaCount(), size_t(2));

		w.AddTextForBubble(bubble);
		const int first = w.document().ActiveRow();
		w.AddTextForBubble(bubble);
		const int second = w.document().ActiveRow();
		QVERIFY2(second != first, "a second text line should have been added, for the second box");
		QCOMPARE(w.document().LineCount(), 4);
		QCOMPARE(QString::fromStdString(w.document().Line(first)->Effect.get()), QString("text 1"));
		QCOMPARE(QString::fromStdString(w.document().Line(second)->Effect.get()), QString("text 1"));
		// asking again picks the first one rather than adding a third
		w.AddTextForBubble(bubble);
		QCOMPARE(w.document().LineCount(), 4);
		QCOMPARE(w.document().ActiveRow(), first);

		// each sits in the middle of its own box: the upper one is the one stepped to the right
		auto centre = [&](int row) {
			const QString text = QString::fromStdString(w.document().Line(row)->Text.get());
			const QRegularExpression pos("\\\\pos\\(([-0-9.]+),([-0-9.]+)\\)");
			const auto found = pos.match(text);
			return found.hasMatch() ? QPointF(found.captured(1).toDouble(), found.captured(2).toDouble())
			                        : QPointF();
		};
		const QPointF top = centre(first), bottom = centre(second);
		QVERIFY2(top.x() > bottom.x(), qPrintable(QString("%1 vs %2").arg(top.x()).arg(bottom.x())));
		QVERIFY(top.y() < bottom.y());
		for (int i = 0; i < 2; ++i) {
			const suble::ShapeRect area = box->TextArea(size_t(i));
			const QPointF at = i == 0 ? top : bottom;
			QVERIFY(qAbs(at.x() - area.CentreX()) < 0.5 && qAbs(at.y() - area.CentreY()) < 0.5);
		}

		// fitting measures each line against its own box, not the other's
		w.document().SetLineText(first, w.document().Line(first)->Text.get() +
		                                    "BUT THAT'S EXACTLY WHY I'VE ALWAYS...");
		w.document().SetLineText(second, w.document().Line(second)->Text.get() + "LIVED IN RUA'S SHADOW.");
		w.document().SetSelection({first, second}, first);
		w.actionByName("bubble/fit")->trigger();
		for (int i = 0; i < 2; ++i) {
			const int row = i == 0 ? first : second;
			const suble::ShapeRect area = box->TextArea(size_t(i));
			const QPointF at = centre(row);
			QVERIFY(qAbs(at.x() - area.CentreX()) < 0.5);   // the fit left it in its own box
			QVERIFY(QString::fromStdString(w.document().Line(row)->Text.get()).contains("\\N"));
		}
		// two text lines for a two-box bubble are what it should have, so nothing is warned about
		for (auto const &warning : suble::CheckLines(w.document()))
			for (auto kind : warning.kinds)
				QVERIFY2(kind != suble::WarningKind::DuplicateSerial,
				         "a text line per box is not a duplicate");
	}

	// Aegisub's Edit menu holds the find tools and its Subtitle menu the sort, swap and select ones.
	void findAndSortSitWhereAegisubPutsThem() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		// which of the menus on the bar holds it, through any submenu of theirs
		std::function<bool(QMenu *, QAction *)> holds = [&](QMenu *menu, QAction *action) {
			for (QAction *entry : menu->actions()) {
				if (entry == action) return true;
				if (entry->menu() && holds(entry->menu(), action)) return true;
			}
			return false;
		};
		auto menu_of = [&](QString const &name) {
			QAction *action = w.actionByName(name);
			for (QAction *top : w.menuBar()->actions())
				if (top->menu() && holds(top->menu(), action)) return top->menu()->title();
			return QString();
		};
		QCOMPARE(menu_of("subtitle/find"), suble_qt::T("&Edit"));
		QCOMPARE(menu_of("subtitle/find/next"), suble_qt::T("&Edit"));
		QCOMPARE(menu_of("edit/find_replace"), suble_qt::T("&Edit"));
		QCOMPARE(menu_of("grid/swap"), suble_qt::T("&Subtitle"));
		QCOMPARE(menu_of("tool/line/select"), suble_qt::T("&Subtitle"));
		QCOMPARE(menu_of("subtitle/select/all"), suble_qt::T("&Subtitle"));
		for (char const *what : {"page", "style", "actor", "effect", "layer"}) {
			QCOMPARE(menu_of(QString("grid/sort/") + what), suble_qt::T("&Subtitle"));
			QCOMPARE(menu_of(QString("grid/sort/") + what + "/selected"), suble_qt::T("&Subtitle"));
		}
		// Aegisub's keys for them
		QCOMPARE(w.actionByName("subtitle/find")->shortcut(), QKeySequence::Find);
		QCOMPARE(w.actionByName("subtitle/find/next")->shortcut(), QKeySequence::FindNext);
		QCOMPARE(w.actionByName("edit/find_replace")->shortcut(),
		         QKeySequence(Qt::CTRL | Qt::Key_H));
	}

	// Sorting the lines, over the file or over what is picked (Aegisub's grid sort commands).
	void sortingPutsTheLinesInOrder() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 3, 200, 300)));
		auto &doc = w.document();
		doc.Edit();
		while (doc.LineCount() > 0) doc.DeleteLines({0});
		for (auto const &entry : {std::pair{2, "Chalk"}, std::pair{0, "Alpha"}, std::pair{1, "Beta"}}) {
			const int row = doc.InsertLine(doc.LineCount(), size_t(entry.first));
			doc.SetLineText(row, entry.second);
			doc.Edit();
			doc.Line(row)->Style = entry.second;   // the style sorts the other way round
			doc.Commit("set up", suble::DocumentChange::Kind::LineText);
		}
		auto order = [&] {
			QStringList texts;
			for (int r = 0; r < doc.LineCount(); ++r)
				texts << QString::fromStdString(doc.Line(r)->Text.get());
			return texts.join(",");
		};
		QCOMPARE(order(), QString("Chalk,Alpha,Beta"));

		w.actionByName("grid/sort/page")->trigger();   // the page is what Aegisub sorts by time
		QCOMPARE(order(), QString("Alpha,Beta,Chalk"));
		QCOMPARE(QString::fromStdString(doc.UndoDescription()), QString("sort"));

		w.actionByName("grid/sort/style")->trigger();
		QCOMPARE(order(), QString("Alpha,Beta,Chalk"));
		w.actionByName("edit/undo")->trigger();
		w.actionByName("edit/undo")->trigger();
		QCOMPARE(order(), QString("Chalk,Alpha,Beta"));

		// only the picked lines move, and they keep their place in the selection
		doc.SetSelection({1, 2}, 1);
		w.actionByName("grid/sort/page/selected")->trigger();
		QCOMPARE(order(), QString("Chalk,Alpha,Beta"));   // those two were already in order
		doc.SetSelection({0, 1}, 0);
		w.actionByName("grid/sort/page/selected")->trigger();
		QCOMPARE(order(), QString("Alpha,Chalk,Beta"));
		QCOMPARE(doc.Selection().size(), size_t(2));
	}

	// Select Lines, and Find and Replace, over the lines (Aegisub's two dialogs).
	void selectAndSearchWorkOverTheLines() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		auto &doc = w.document();
		doc.Edit();
		while (doc.LineCount() > 0) doc.DeleteLines({0});
		for (char const *text : {"the first line", "the second LINE", "nothing here"}) {
			const int row = doc.InsertLine(doc.LineCount());
			doc.SetLineText(row, text);
		}
		QCOMPARE(doc.LineCount(), 3);

		// Select Lines: the ones that contain "line"
		suble_qt::SelectLinesDialog select(doc, &w);
		select.findChild<QLineEdit *>("selectText")->setText("line");
		select.findChild<QComboBox *>("selectMode")->setCurrentIndex(1);    // contains
		select.findChild<QComboBox *>("selectField")->setCurrentIndex(0);   // text
		select.findChild<QComboBox *>("selectAction")->setCurrentIndex(0);  // set selection
		select.findChild<QCheckBox *>("selectMatchCase")->setChecked(false);
		QCOMPARE(select.Apply(), 2);
		QCOMPARE(doc.Selection(), std::vector<int>({0, 1}));
		// and the ones that do not
		select.findChild<QRadioButton *>("selectDoesNotMatch")->setChecked(true);
		QCOMPARE(select.Apply(), 1);
		QCOMPARE(doc.Selection(), std::vector<int>({2}));

		// Find: the dialog walks the lines from the one that is active
		doc.SetSelection({0}, 0);
		suble_qt::SearchDialog find(doc, w.searchEngine(), false, &w);
		// the window hands the dialog the caret of its edit box; here a plain pair of offsets does
		suble::SearchReplaceEngine::Caret caret;
		find.caret = [&] { return caret; };
		find.set_caret = [&](suble::SearchReplaceEngine::Caret at) { caret = at; };
		find.findChild<QComboBox *>("findText")->setCurrentText("line");
		find.FindNext();
		QCOMPARE(doc.ActiveRow(), 0);
		find.FindNext();
		QCOMPARE(doc.ActiveRow(), 1);

		// Replace all over the file
		suble_qt::SearchDialog replace(doc, w.searchEngine(), true, &w);
		replace.findChild<QComboBox *>("findText")->setCurrentText("line");
		replace.findChild<QComboBox *>("replaceText")->setCurrentText("row");
		QString said;
		replace.report = [&](QString const &message) { said = message; };
		replace.ReplaceAll();
		QCOMPARE(QString::fromStdString(doc.Line(0)->Text.get()), QString("the first row"));
		QCOMPARE(QString::fromStdString(doc.Line(1)->Text.get()), QString("the second row"));
		QVERIFY2(said.contains("2"), qPrintable(said));
		QCOMPARE(QString::fromStdString(doc.UndoDescription()), QString("replace"));
		// nothing to find says so
		replace.findChild<QComboBox *>("findText")->setCurrentText("elephant");
		replace.ReplaceAll();
		QCOMPARE(said, suble_qt::T("No matches found."));
	}

	// A handle dragged into the room around a page stays usable: Aegisub's display is the picture and
	// nothing else, so its tools own every pixel of it, and here they own the room around it too.
	void visualToolsReachOutsideThePage() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 300, 400)));
		const int row = w.document().ActiveRow();
		w.document().SetLineText(row, "{\\an5\\pos(150,200)}Out we go");
		w.document().SetSelection({row}, row);
		w.actionByName("visual/drag")->setChecked(true);
		QApplication::processEvents();

		// the page sits somewhere in the middle of the screen, with room around it
		const QRect page = w.screen()->PageRect(0);
		QVERIFY2(page.left() > 20, "this test needs room to the left of the page");
		// \pos is in script units; the screen hands the tools page pixels
		const double units = w.ScriptUnits(0);
		const QPointF handle(150 / units, 200 / units);
		const QPoint on_screen(page.left() + int(handle.x() * w.screen()->Scale()),
		                       page.top() + int(handle.y() * w.screen()->Scale()));

		// drag it off the left of the page
		QVERIFY(w.screen()->on_press(0, handle, on_screen));
		const QPoint outside(page.left() - 40, on_screen.y());
		w.screen()->on_drag(QPointF((outside.x() - page.left()) / w.screen()->Scale(),
		                            (outside.y() - page.top()) / w.screen()->Scale()),
		                    outside);
		w.screen()->on_release();
		const QString moved = QString::fromStdString(w.document().Line(row)->Text.get());
		QVERIFY2(moved.contains("\\pos(-"), qPrintable(moved));   // off the page, as Aegisub allows

		// and it can be taken hold of again out there, where no page is
		const auto where = w.screen()->PointForTools(outside);
		QCOMPARE(int(where.first), 0);                            // measured against that page
		QVERIFY(where.second.x() < 0);
		QVERIFY(w.screen()->on_press(where.first, where.second, outside));
		w.screen()->on_release();
	}

	// Select Lines stays open while the lines are looked over, as the Find window does.
	void selectLinesIsModeless() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		w.ShowSelectLines();
		auto *dialog = w.findChild<QDialog *>("selectLinesDialog");
		QVERIFY(dialog);
		QVERIFY(!dialog->isModal());
		QVERIFY(dialog->isVisible());
		// asking again brings the same one forward rather than opening a second
		w.ShowSelectLines();
		QCOMPARE(w.findChildren<QDialog *>("selectLinesDialog").size(), 1);
		dialog->close();
	}

	// Every line has a handle, tag or no tag: Aegisub's GetLinePosition falls back to where the
	// alignment and the margins put the text, and dragging such a line writes \pos.
	void linesWithoutPosHaveADragHandle() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 400, 600)));
		const int row = w.document().ActiveRow();
		w.document().SetLineText(row, "Just text, no tags");
		w.document().SetSelection({row}, row);
		w.actionByName("visual/drag")->setChecked(true);
		QApplication::processEvents();

		// the handle is where an \an2 line sits: at the bottom, centred between the margins
		const auto marks = w.screen()->CurrentToolMarks();
		QVERIFY(!marks.empty());
		QCOMPARE(marks.front().handles.size(), size_t(1));
		const QPointF handle = w.visualTools().LinePosition(*w.document().Line(row));
		const QPointF page = w.visualTools().PageSize();
		QVERIFY2(qAbs(handle.x() - page.x() / 2) < 1, qPrintable(QString("%1 of %2").arg(handle.x()).arg(page.x())));
		QVERIFY(handle.y() > page.y() / 2);   // near the bottom, as \an2 is

		// taking hold of it and moving it writes \pos where it landed
		const double units = w.ScriptUnits(0);
		QVERIFY(w.screen()->on_press(0, handle / units, QPoint(0, 0)));
		w.screen()->on_drag(QPointF((handle.x() + 30) / units, (handle.y() - 40) / units), QPoint(0, 0));
		w.screen()->on_release();
		const QString moved = QString::fromStdString(w.document().Line(row)->Text.get());
		QVERIFY2(moved.startsWith("{\\pos("), qPrintable(moved));
		const QPointF now = w.visualTools().LinePosition(*w.document().Line(row));
		QVERIFY(qAbs(now.x() - (handle.x() + 30)) < 1 && qAbs(now.y() - (handle.y() - 40)) < 1);
	}

	// The perspective tool's quad is never flat, even for a line with nothing in it: a quad with no
	// width has diagonals that never meet, and everything drawn from its middle came out as not a
	// number, which took the grid off the screen.
	void perspectiveGridSurvivesAnEmptyLine() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 800, 1000)));
		const int row = w.document().ActiveRow();
		w.document().SetSelection({row}, row);
		w.actionByName("visual/perspective")->setChecked(true);
		w.actionByName("visual/persp/plane")->setChecked(false);   // the quad alone, as it starts
		w.actionByName("visual/persp/grid")->setChecked(true);
		auto shapes = [&] {
			const auto marks = w.screen()->CurrentToolMarks();
			return marks.empty() ? 0 : int(marks.front().shapes.size());
		};
		auto quad_is_sound = [&] {
			for (QPointF corner : w.visualTools().PerspectiveQuad())
				if (!std::isfinite(corner.x()) || !std::isfinite(corner.y())) return false;
			return true;
		};

		for (char const *text : {"{\\an5\\pos(400,400)}Perspective text",
		                         "{\\an5\\pos(400,400)\\frx20\\fry25}Turned",
		                         "{\\an5\\pos(400,400)}",          // nothing typed yet
		                         "{\\an5\\pos(400,400)}i"}) {      // one thin letter
			w.document().SetLineText(row, text);
			QApplication::processEvents();
			QVERIFY2(quad_is_sound(), text);
			// four sides of the quad and the grid's 124 half lines
			QVERIFY2(shapes() == 128, qPrintable(QString("%1 shapes for %2").arg(shapes()).arg(text)));
		}

		// and with the grid off it is the quad alone
		w.actionByName("visual/persp/grid")->setChecked(false);
		QApplication::processEvents();
		QCOMPARE(shapes(), 4);
	}

	void perspectiveGridLiesInTheQuadsPlane() {
		// The grid is there to show the plane the text sits in, so it has to be the quad's own plane:
		// a pair of the quad's opposite sides meets at a vanishing point, and the grid's lines in that
		// direction have to run towards the very same point. Turning the grid the wrong way about Y
		// (the fork's `glRotatef(y, 0, -1, 0)`) left it crossing the quad instead of lying in it.
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1300, 900);
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 900, 650)));
		const int row = w.document().ActiveRow();
		w.document().SetSelection({row}, row);
		w.actionByName("visual/perspective")->setChecked(true);
		w.actionByName("visual/persp/plane")->setChecked(false);
		w.actionByName("visual/persp/grid")->setChecked(true);
		w.document().SetLineText(row, "{\\an5\\pos(450,350)\\fs60}asasas");
		QApplication::processEvents();

		// drag a corner well out, as the owner does when fitting the quad to a panel
		const double units = w.ScriptUnits(0);
		auto quad = w.visualTools().PerspectiveQuad();
		QVERIFY(w.screen()->on_press(0, quad[1] / units, QPoint(0, 0)));
		w.screen()->on_drag((quad[1] + QPointF(90, -70)) / units, QPoint(0, 0));
		w.screen()->on_release();
		QApplication::processEvents();

		// the tags the drag wrote stand for that very quad
		quad = w.visualTools().PerspectiveQuad();
		const auto from_tags = suble::QuadFromText(w.visualTools().PerspectiveGeometry());
		for (int i = 0; i < 4; ++i) {
			QVERIFY(std::abs(from_tags[i].X() - quad[i].x()) < 0.5);
			QVERIFY(std::abs(from_tags[i].Y() - quad[i].y()) < 0.5);
		}

		// where two opposite sides of the quad meet, in the page pixels the marks are drawn in
		auto meet = [&](int a1, int a2, int b1, int b2) {
			const QLineF one(quad[a1] / units, quad[a2] / units);
			const QLineF two(quad[b1] / units, quad[b2] / units);
			QPointF at;
			const bool crossed = one.intersects(two, &at) != QLineF::NoIntersection;
			return crossed ? std::optional<QPointF>(at) : std::nullopt;
		};
		const auto across = meet(0, 1, 3, 2);   // top side against bottom side
		const auto down = meet(0, 3, 1, 2);     // left side against right side
		QVERIFY(across && down);

		const auto marks = w.screen()->CurrentToolMarks().front();
		auto bearing = [](QPointF a, QPointF b) {   // the line's direction, which way round it does not matter
			double deg = std::atan2(b.y() - a.y(), b.x() - a.x()) * 180 / 3.14159265;
			while (deg < 0) deg += 180;
			return std::fmod(deg, 180.0);
		};
		auto apart = [](double one, double two) {
			const double d = std::fmod(std::abs(one - two), 180.0);
			return std::min(d, 180 - d);
		};
		const QPointF org = QPointF(w.visualTools().PerspectiveGeometry().org.X(),
		                            w.visualTools().PerspectiveGeometry().org.Y()) / units;
		bool towards_across = false, towards_down = false;
		int centre_lines = 0;
		for (auto const &shape : marks.shapes) {
			if (shape.pen_alpha_end < 0 || shape.pen_alpha < 0.99) continue;   // the centre lines alone
			++centre_lines;
			// each one starts where the grid is centred, which is `\org`, as the fork centres it
			QVERIFY(QLineF(shape.points[0], org).length() < 1);
			const double line = bearing(shape.points[0], shape.points[1]);
			if (apart(line, bearing(org, *across)) < 0.5) towards_across = true;
			if (apart(line, bearing(org, *down)) < 0.5) towards_down = true;
		}
		QCOMPARE(centre_lines, 4);     // two axes, two halves each
		QVERIFY(towards_across);
		QVERIFY(towards_down);
	}

	void clipToolShadesWhatIsCutAway() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 400, 600)));
		auto *shape = suble::FindShape("rectangle");
		w.AddBubble(*shape);
		w.AddTextForBubble(w.document().ActiveRow());
		const int text = w.document().ActiveRow();
		const double units = w.ScriptUnits(0);
		w.document().SetLineText(text, "{\\an5\\pos(400,300)}Clip me");
		w.document().SetSelection({text}, text);
		w.actionByName("visual/clip")->setChecked(true);

		// dragging out a rectangle writes it on the selected line
		QVERIFY(w.screen()->on_press(0, QPointF(50, 60), QPoint(0, 0)));
		w.screen()->on_drag(QPointF(150, 260), QPoint(0, 0));
		w.screen()->on_release();
		QString clipped = QString::fromStdString(w.document().Line(text)->Text.get());
		QVERIFY2(clipped.contains("\\clip(100,120,300,520)"), qPrintable(clipped));

		// the page outside it is shaded, the rectangle drawn, and every corner is a feature: Aegisub's
		// ClipCorner, a small circle (DRAG_SMALL_CIRCLE), not the drag tool's square
		auto const &marks = w.screen()->CurrentToolMarks().front();
		QCOMPARE(marks.small_circles.size(), size_t(4));
		QVERIFY(marks.handles.empty());
		QCOMPARE(marks.active_small_circle, size_t(-1));
		bool shaded = false, outlined = false;
		for (auto const &drawn : marks.shapes) {
			if (drawn.kind == suble_qt::VisualTools::Shape::Kind::Shade) shaded = !drawn.inverted;
			if (drawn.kind == suble_qt::VisualTools::Shape::Kind::Rect) outlined = true;
		}
		QVERIFY(shaded && outlined);

		// a corner drags on its own, with the one across from it staying put
		QVERIFY(w.screen()->on_press(0, QPointF(300 / units, 520 / units), QPoint(0, 0)));
		w.screen()->on_drag(QPointF(200, 300), QPoint(0, 0));
		{
			// while it is dragged it is Aegisub's active feature, in the brighter highlight
			auto const &dragged = w.screen()->CurrentToolMarks().front();
			QCOMPARE(dragged.active_small_circle, size_t(3));   // the bottom right one
		}
		w.screen()->on_release();
		clipped = QString::fromStdString(w.document().Line(text)->Text.get());
		QVERIFY2(clipped.contains("\\clip(100,120,400,600)"), qPrintable(clipped));

		// a line that was written with \iclip keeps it, and its shading is the other way round
		w.document().SetLineText(text, "{\\an5\\pos(400,300)\\iclip(10,10,20,20)}Clip me");
		QVERIFY(w.screen()->on_press(0, QPointF(50, 60), QPoint(0, 0)));
		w.screen()->on_drag(QPointF(150, 260), QPoint(0, 0));
		w.screen()->on_release();
		clipped = QString::fromStdString(w.document().Line(text)->Text.get());
		QVERIFY2(clipped.contains("\\iclip(100,120,300,520)"), qPrintable(clipped));
		QVERIFY2(!clipped.contains("\\clip("), qPrintable(clipped));
		for (auto const &drawn : w.screen()->CurrentToolMarks().front().shapes)
			if (drawn.kind == suble_qt::VisualTools::Shape::Kind::Shade) QVERIFY(drawn.inverted);
	}

	void visualToolColoursAndAlpha() {
		// Aegisub's Colour/Visual Tools group, and the shaded area alpha beside it
		auto restore = qScopeGuard([] {
			suble_qt::colours::Set("Visual Tools/Lines Primary", QColor());
			QSettings().remove("colour/visual_tools_shaded_area_alpha");
		});
		QCOMPARE(suble_qt::colours::Get("Visual Tools/Lines Primary"), QColor(187, 0, 0));
		QCOMPARE(suble_qt::colours::Get("Visual Tools/Lines Secondary"), QColor(106, 32, 19));
		QCOMPARE(suble_qt::colours::Get("Visual Tools/Highlight Primary"), QColor(255, 169, 40));
		QCOMPARE(suble_qt::colours::Get("Visual Tools/Highlight Secondary"), QColor(255, 253, 185));
		QCOMPARE(suble_qt::colours::ShadedAreaAlpha(), 0.5);

		suble_qt::OptionsDialog d(240);
		QVERIFY(d.findChild<QPushButton *>("colour:Visual Tools/Lines Primary") != nullptr);
		QVERIFY(d.findChild<QPushButton *>("colour:Visual Tools/Highlight Secondary") != nullptr);
		QCOMPARE(d.ShadedAreaAlpha(), 0.5);
		QCOMPARE(d.shadedAlphaSpin()->minimum(), 0.0);
		QCOMPARE(d.shadedAlphaSpin()->maximum(), 1.0);
		QCOMPARE(d.shadedAlphaSpin()->singleStep(), 0.1);
		d.SetShadedAreaAlpha(0.8);
		QCOMPARE(d.ShadedAreaAlpha(), 0.8);

		// what the window writes is what the tools then draw with
		suble_qt::colours::SetShadedAreaAlpha(0.8);
		QCOMPARE(suble_qt::colours::ShadedAreaAlpha(), 0.8);
		suble_qt::colours::Set("Visual Tools/Lines Primary", QColor(1, 2, 3));
		QCOMPARE(suble_qt::colours::Get("Visual Tools/Lines Primary"), QColor(1, 2, 3));
		suble_qt::colours::Set("Visual Tools/Lines Primary", QColor());
		QCOMPARE(suble_qt::colours::Get("Visual Tools/Lines Primary"), QColor(187, 0, 0));
	}

	/// Aegisub's subtitle/save is validated by IsModified(): its toolbar button is greyed out until
	/// there is something to save and again once it is saved, its menu entry with it, and Ctrl+S
	/// does nothing meanwhile.
	/// ?data is Aegisub's: an installed Linux copy has it in <prefix>/share/suble, where Aegisub has its
	/// P_DATA, and anything else (Windows, a portable copy, a build run from the source tree) the
	/// program's own folder.
	void theDataFolderIsTheInstalledOneWhereThereIsOne() {
		QTemporaryDir installed;
		QCOMPARE(suble_qt::paths::DataFolder("/the/program", QString()), QString("/the/program"));
		QCOMPARE(suble_qt::paths::DataFolder("/the/program", installed.filePath("not-there")),
		         QString("/the/program"));
		QCOMPARE(suble_qt::paths::DataFolder("/the/program", installed.path()), installed.path());
	}

	/// The files Suble is started with are opened as Aegisub's Project::LoadList opens its command line:
	/// the first subtitle file, and the images as pages (where Aegisub takes a video). This is what opens
	/// a .suble the shell hands the program on a double-click.
	void theFilesItIsStartedWithAreOpened() {
		QTemporaryDir dir;
		const QString script = WriteAss(dir);
		const QStringList pages = WriteImages(dir, 2, 300, 400);
		QVERIFY(QFile::copy(script, dir.filePath("second.ass")));   // a second script, which is passed over
		MainWindow w;
		w.ask_image_mode = [] { return std::optional<bool>(true); };   // link, as asked for any first pages
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));

		w.OpenFiles({dir.filePath("not-there.ass"), dir.filePath("notes.txt"), script, pages[0], pages[1],
		             dir.filePath("second.ass")});
		// the script, and only the first subtitle file: an ASS script opens as a new project, so it shows
		// as the newest recent file rather than as the file being edited
		const QStringList recent = MainWindow::RecentFiles("Subtitle");
		QVERIFY(!recent.isEmpty());
		QCOMPARE(QFileInfo(recent.front()).canonicalFilePath(), QFileInfo(script).canonicalFilePath());
		QVERIFY(!recent.contains(dir.filePath("second.ass")));
		// and the images, as pages
		QCOMPARE(w.screen()->PageCount(), size_t(2));
	}

	void saveIsThereOnlyWhileThereIsSomethingToSave() {
		QTemporaryDir dir;
		MainWindow w;
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QAction *save = w.actionByName("subtitle/save");
		QVERIFY(!save->isEnabled());                       // a new file has nothing to save

		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(!save->isEnabled());                       // nor does one just opened
		w.actionByName("subtitle/insert/after")->trigger();
		QVERIFY(w.document().IsModified());
		QVERIFY(save->isEnabled());                        // a change, and there is

		const QString path = dir.filePath("saved.suble");
		QVERIFY(w.SaveFile(path));
		QVERIFY(!save->isEnabled());                       // saved, and there is not again
	}

	void warningsMarkTheLinesAndStopASave() {
		QTemporaryDir dir;
		QString path = dir.filePath("warn.ass");
		{
			QFile f(path);
			f.open(QIODevice::WriteOnly);
			f.write("[Script Info]\nScriptType: v4.00+\nPlayResX: 800\nPlayResY: 600\n\n"
			        "[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, "
			        "BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, "
			        "Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
			        "Style: Default,Arial,40,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,2,2,10,10,10,1\n\n"
			        "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
			        "Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,bubble 1,{\\pos(10,10)\\p1}m 0 0 l 9 9\n"
			        "Dialogue: 1,0:00:00.00,0:00:01.00,Default,,0,0,0,text 1,{\\an5\\move(1,2,3,4)}moving\n"
			        "Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,plain line\n");
		}
		MainWindow w;
		QVERIFY(w.OpenFile(path));

		// the line that moves is the one warned about
		const auto warnings = w.Warnings();
		QCOMPARE(warnings.size(), size_t(1));
		QCOMPARE(warnings.front().row, 1);
		QCOMPARE(QString::fromStdString(warnings.front().tags.front()), QString("\\move"));

		// the grid marks it beside the line number, with the reasons as that cell's tooltip; the
		// number itself does not move, so it still reads as the number alone
		auto *model = w.grid()->model();
		QCOMPARE(model->data(model->index(1, 0), Qt::DisplayRole).toString(), QString("2"));
		QVERIFY(!model->data(model->index(1, 0), suble_qt::DocumentModel::WarningRole).toString().isEmpty());
		// and the room for it is kept on every line, so the numbers sit in the same place
		QVERIFY(suble_qt::GridDelegate::WarningRoom(w.grid()->font()) > 0);
		QCOMPARE(model->data(model->index(2, 0), suble_qt::DocumentModel::WarningRole).toString(), QString());
		QVERIFY(model->data(model->index(1, 0), Qt::ToolTipRole).toString().contains("Animated tags"));
		QVERIFY(model->data(model->index(1, 0), Qt::ToolTipRole).toString().contains("\\move"));
		// the lines with nothing wrong carry neither
		QCOMPARE(model->data(model->index(2, 0), Qt::DisplayRole).toString(), QString("3"));
		QVERIFY(!model->data(model->index(2, 0), Qt::ToolTipRole).isValid());

		// Saving asks first, and Cancel means no save: the file dialog never opens
		int asked = 0;
		size_t listed = 0;
		auto moment = suble_qt::WarningsDialog::Moment::Review;
		w.ask_warnings = [&](suble_qt::WarningsDialog::Moment at,
		                     std::vector<suble::LineWarning> const &list) -> bool {
			++asked;
			moment = at;
			listed = list.size();
			return false;
		};
		// (Save as, since nothing has changed yet: Aegisub's Save is there only while there is
		// something to save, and the warnings come before either of them)
		QVERIFY(!w.actionByName("subtitle/save")->isEnabled());
		w.actionByName("subtitle/save/as")->trigger();
		QCOMPARE(asked, 1);
		QCOMPARE(moment, suble_qt::WarningsDialog::Moment::Save);
		QCOMPARE(listed, size_t(1));
		w.actionByName("tool/export")->trigger();
		QCOMPARE(asked, 2);
		QCOMPARE(moment, suble_qt::WarningsDialog::Moment::Export);

		// Taking the tags off clears that warning. The text still spills out of its bubble, so the
		// line keeps its mark and says so instead (requirements section 11).
		QCOMPARE(suble::RemoveAnimatedTags(w.document(), {1}, "remove animated tags"), 1);
		const auto left = w.Warnings();
		QCOMPARE(left.size(), size_t(1));
		QCOMPARE(left.front().row, 1);
		QVERIFY(left.front().tags.empty());
		QCOMPARE(left.front().kinds.size(), size_t(1));
		QCOMPARE(left.front().kinds.front(), suble::WarningKind::DoesNotFit);
		QVERIFY(model->data(model->index(1, 0), Qt::ToolTipRole).toString().contains("does not fit"));
		// and with nothing left that a tag causes, a save is no longer interrupted
		int asked_again = 0;
		w.ask_warnings = [&](suble_qt::WarningsDialog::Moment,
		                     std::vector<suble::LineWarning> const &) -> bool { ++asked_again; return false; };
		QVERIFY(w.WarnAbout(suble_qt::WarningsDialog::Moment::Save));
		QCOMPARE(asked_again, 0);
	}

	void warningsDialogListsEveryLine() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));   // two bubbles, neither with a text line
		const auto warnings = w.Warnings();
		QCOMPARE(warnings.size(), size_t(2));

		// neither line carries a tag, so a save is not interrupted over them: the grid marks say it
		int asked = 0;
		w.ask_warnings = [&](suble_qt::WarningsDialog::Moment,
		                     std::vector<suble::LineWarning> const &) -> bool { ++asked; return false; };
		QVERIFY(w.WarnAbout(suble_qt::WarningsDialog::Moment::Save));
		QVERIFY(w.WarnAbout(suble_qt::WarningsDialog::Moment::Export));
		QCOMPARE(asked, 0);
		QVERIFY(w.grid()->model()->data(w.grid()->model()->index(0, 0), Qt::ToolTipRole)
		            .toString().contains("no text line"));

		suble_qt::WarningsDialog dialog(warnings, suble_qt::WarningsDialog::Moment::Save, &w);
		QCOMPARE(dialog.list()->topLevelItemCount(), 2);
		QCOMPARE(dialog.list()->topLevelItem(0)->text(0), QString("1"));   // the grid's line number
		QVERIFY(dialog.list()->topLevelItem(0)->text(2).contains("no text line"));
		QCOMPARE(dialog.continueButton()->text(), QString("Save anyway"));
		// nothing to take off these lines, so the button is there but does nothing
		QVERIFY(!dialog.removeButton()->isEnabled());
		QVERIFY(w.findChild<QDialog *>("warnings") != nullptr);

		// Go to line picks it in the grid
		int went_to = -1;
		dialog.OnGoToLine([&](int row) { went_to = row; });
		dialog.list()->setCurrentItem(dialog.list()->topLevelItem(1));
		dialog.goToButton()->click();
		QCOMPARE(went_to, 1);

		// the first button carries the save on, Cancel stops it
		dialog.continueButton()->click();
		QCOMPARE(dialog.result(), int(QDialog::Accepted));
		QVERIFY(!dialog.RemoveTags());

		// an export says so instead, and a fit has nothing to carry on with
		suble_qt::WarningsDialog as_export(warnings, suble_qt::WarningsDialog::Moment::Export, &w);
		QCOMPARE(as_export.continueButton()->text(), QString("Export anyway"));
		QVERIFY(as_export.findChild<QPushButton *>("warningsCancel") != nullptr);
		suble_qt::WarningsDialog as_review(warnings, suble_qt::WarningsDialog::Moment::Review, &w);
		QCOMPARE(as_review.continueButton()->text(), QString("Close"));
		QVERIFY(as_review.findChild<QPushButton *>("warningsCancel") == nullptr);

		// with tags to take off, that button closes the dialog asking for it
		std::vector<suble::LineWarning> with_tags = warnings;
		with_tags.front().tags.push_back("\\fad");
		with_tags.front().kinds.push_back(suble::WarningKind::AnimatedTags);
		suble_qt::WarningsDialog removable(with_tags, suble_qt::WarningsDialog::Moment::Save, &w);
		QVERIFY(removable.removeButton()->isEnabled());
		removable.removeButton()->click();
		QVERIFY(removable.RemoveTags());
		QCOMPARE(removable.result(), int(QDialog::Accepted));
	}

	void textIsFittedIntoItsBubble() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		QVERIFY(w.OpenFile(WriteAssNoBubbles(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 400, 600)));
		auto *shape = suble::FindShape("rectangle");
		QVERIFY(shape != nullptr);

		w.AddBubble(*shape);
		const int bubble = w.document().ActiveRow();
		w.AddTextForBubble(bubble);
		const int text = w.document().ActiveRow();
		QVERIFY(text > bubble);
		const std::string typed = w.document().Line(text)->Text.get() +
		                          std::string("The quick brown fox jumps over the lazy dog");
		w.document().SetLineText(text, typed);

		auto *fit = w.findChild<QPushButton *>("fitButton");
		auto *fit_all = w.findChild<QPushButton *>("fitAllButton");
		QVERIFY(fit && fit_all);
		// This project carries no animated tags, so a fit never opens the warnings dialog: what it
		// could not do is the status bar's and the grid mark's to say.
		int asked = 0;
		w.ask_warnings = [&](suble_qt::WarningsDialog::Moment,
		                     std::vector<suble::LineWarning> const &) -> bool {
			++asked;
			return true;
		};

		// nothing is selected but the text line: the button breaks and shrinks it, as one undo step
		w.document().SetSelection({text}, text);
		fit->click();
		const std::string fitted = w.document().Line(text)->Text.get();
		QVERIFY(fitted != typed);
		QVERIFY(QString::fromStdString(fitted).contains("\\N"));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("fit text"));
		// the line stays where it was put and keeps every word
		QVERIFY(QString::fromStdString(fitted).contains("\\pos("));
		QVERIFY(QString::fromStdString(fitted).contains("lazy dog"));
		// and it really is inside the bubble's text area now
		{
			suble::TextMeasure measure{w.document().ScriptText()};
			const auto area = suble::ReadBubble(*w.document().Line(bubble))->TextArea();
			const auto size = measure.Measure(w.document().Line(text)->Style, fitted);
			QVERIFY(size.ok);
			QVERIFY(size.width <= area.width && size.height <= area.height);
		}

		// one Ctrl+Z puts the text back
		w.document().Undo();
		QCOMPARE(QString::fromStdString(w.document().Line(text)->Text.get()), QString::fromStdString(typed));

		// Fit all finds the text lines itself, whatever is selected
		w.document().SetSelection({bubble}, bubble);
		fit_all->click();
		QCOMPARE(QString::fromStdString(w.document().Line(text)->Text.get()), QString::fromStdString(fitted));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("fit all text"));
		// nothing left to do the second time
		fit_all->click();
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("fit all text"));
		QVERIFY(w.statusBar()->currentMessage().contains("already fits"));

		// Fit with a bubble selected says what to select instead of changing anything
		w.document().SetSelection({bubble}, bubble);
		fit->click();
		QVERIFY(w.statusBar()->currentMessage().contains("text line"));

		// The minimum font size is a setting: this line fits at 32, so a minimum of 34 stops it
		{
			QSettings().setValue("fit/min_size", 34);
			auto restore = qScopeGuard([] { QSettings().remove("fit/min_size"); });
			w.document().Undo();
			QCOMPARE(QString::fromStdString(w.document().Line(text)->Text.get()),
			         QString::fromStdString(typed));
			w.document().SetSelection({text}, text);
			fit->click();
			QCOMPARE(QString::fromStdString(w.document().Line(text)->Text.get()),
			         QString::fromStdString(typed));
			QVERIFY(w.statusBar()->currentMessage().contains("minimum font size of 34"));
		}

		// A bubble too small for its text: the line is left alone and the row is named
		w.document().SetLineText(bubble, suble::BubbleLineText(*shape, {100, 100, 24, 16, shape}));
		w.document().SetSelection({text}, text);
		fit->click();
		QCOMPARE(QString::fromStdString(w.document().Line(text)->Text.get()), QString::fromStdString(typed));
		QVERIFY(w.statusBar()->currentMessage().contains("does not fit"));
		QVERIFY(w.statusBar()->currentMessage().contains(QString::number(text + 1)));
		// the line that would not fit is one of the warnings, with its mark in the grid, and no
		// dialog was opened over it
		QCOMPARE(asked, 0);
		const auto warnings = w.Warnings();
		QVERIFY(std::any_of(warnings.begin(), warnings.end(), [&](suble::LineWarning const &warning) {
			return warning.row == text &&
			       std::find(warning.kinds.begin(), warning.kinds.end(),
			                 suble::WarningKind::DoesNotFit) != warning.kinds.end();
		}));
		QVERIFY(w.grid()->model()->data(w.grid()->model()->index(text, 0), Qt::ToolTipRole)
		            .toString().contains("does not fit"));
		// the mark is a measurement, not a memory of the fit: a bubble big enough for the text
		// clears it without anyone pressing Fit again
		w.document().SetLineText(bubble, suble::BubbleLineText(*shape, {100, 100, 600, 400, shape}));
		w.document().SetLineText(text, "{\\an5\\pos(400,300)}short");
		QVERIFY(!w.grid()->model()->data(w.grid()->model()->index(text, 0), Qt::ToolTipRole)
		             .toString().contains("does not fit"));
	}

	void editBarShowsTheLinesFields() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssFields(dir)));
		auto *bar = w.editBar();
		QCOMPARE(bar->styleBox()->currentText(), QString("Shout"));
		QCOMPARE(bar->actorBox()->currentText(), QString("Alice"));
		QCOMPARE(bar->effectBox()->currentText(), QString("blur"));
		QCOMPARE(bar->layerSpin()->value(), 3);
		QCOMPARE(bar->marginSpin(0)->value(), 10);
		QCOMPARE(bar->marginSpin(1)->value(), 20);
		QCOMPARE(bar->marginSpin(2)->value(), 30);
		QVERIFY(!bar->commentBox()->isChecked());
		// the script's styles are what the box offers, and the actors and effects already used
		QStringList styles;
		for (int i = 0; i < bar->styleBox()->count(); ++i) styles << bar->styleBox()->itemText(i);
		QCOMPARE(styles, (QStringList{"Default", "Shout"}));
		QStringList actors;
		for (int i = 0; i < bar->actorBox()->count(); ++i) actors << bar->actorBox()->itemText(i);
		QCOMPARE(actors, (QStringList{"Alice", "Bob"}));
		// the second line is a comment, and the box follows
		w.document().SetSelection({1}, 1);
		QVERIFY(bar->commentBox()->isChecked());
		QCOMPARE(bar->styleBox()->currentText(), QString("Default"));
		QCOMPARE(bar->layerSpin()->value(), 0);
		// left out on the owner's list: the times, the Time/Frame choice and the character counter
		QVERIFY(bar->findChildren<QRadioButton *>().isEmpty());
		QCOMPARE(bar->findChildren<QSpinBox *>().size(), qsizetype(4));   // the layer and the three margins
	}

	void editBarEditButtonChangesTheStyleItself() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssFields(dir)));
		auto *bar = w.editBar();
		QCOMPARE(bar->styleBox()->currentText(), QString("Shout"));
		auto editors = [&] {
			QList<suble_qt::StyleEditorDialog *> open;
			for (auto *child : w.findChildren<QDialog *>())
				if (auto *editor = dynamic_cast<suble_qt::StyleEditorDialog *>(child)) open << editor;
			return open;
		};

		bar->styleEditButton()->click();
		bar->styleEditButton()->click();   // the second press raises the open one, it does not add another
		QCOMPARE(editors().size(), 1);
		auto *editor = editors().value(0);
		QVERIFY(!editor->isModal());
		QCOMPARE(editor->nameEdit()->text(), QString("Shout"));   // the style of the line being edited

		editor->fontSize()->setValue(99);
		editor->applyButton()->click();
		// the style's own line in the script carries the new size, so the pages render with it
		const QString script = QString::fromStdString(w.document().ScriptText());
		QVERIFY2(script.contains("Style: Shout,Arial,99,"), qPrintable(script));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("style change"));

		editor->okButton()->click();
		QVERIFY(!editor->isVisible());
		bar->styleEditButton()->click();   // closed, so the button opens a fresh one
		QCOMPARE(editors().size(), 1);
		editors().value(0)->okButton()->click();
	}

	void editBarAppliesToEverySelectedLine() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssFields(dir)));
		auto *bar = w.editBar();
		w.document().SetSelection({0, 1}, 0);

		bar->on_actor("Carol");
		QCOMPARE(QString::fromStdString(w.document().Line(0)->Actor.get()), QString("Carol"));
		QCOMPARE(QString::fromStdString(w.document().Line(1)->Actor.get()), QString("Carol"));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("actor change"));

		// the controls are wired to the same hooks: the spin box changes both lines too
		bar->layerSpin()->setValue(5);
		QCOMPARE(w.document().Line(0)->Layer, 5);
		QCOMPARE(w.document().Line(1)->Layer, 5);
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("layer change"));

		bar->on_margin(2, 40);
		QCOMPARE(w.document().Line(0)->Margin[2], 40);
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("vertical margin change"));

		bar->commentBox()->setChecked(true);
		QVERIFY(w.document().Line(0)->Comment);
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("comment change"));

		// Aegisub's tick button: on to the next line, and a new one after the last
		w.document().SetSelection({1}, 1);
		bar->nextLineButton()->click();
		QCOMPARE(w.document().LineCount(), 3);
		QCOMPARE(w.document().ActiveRow(), 2);
	}

	void editBarTogglesTagsAtTheCursor() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		auto *bar = w.editBar();
		QTextCursor cursor = w.editBox()->textCursor();
		cursor.setPosition(0);
		w.editBox()->setTextCursor(cursor);

		bar->styleButton(0)->click();   // bold
		QCOMPARE(QString::fromStdString(w.document().Line(0)->Text.get()), QString("{\\b1}Hello"));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("toggle bold"));
		// the cursor followed the text that was pushed along, as Aegisub moves it
		QCOMPARE(w.editBox()->textCursor().position(), 5);

		bar->styleButton(0)->click();   // the tag is there now, so it goes the other way
		QCOMPARE(QString::fromStdString(w.document().Line(0)->Text.get()), QString("{\\b0}Hello"));

		bar->styleButton(1)->click();   // italics, into the same block
		QCOMPARE(QString::fromStdString(w.document().Line(0)->Text.get()), QString("{\\b0\\i1}Hello"));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("toggle italic"));

		w.actionByName("edit/undo")->trigger();
		QCOMPARE(QString::fromStdString(w.document().Line(0)->Text.get()), QString("{\\b0}Hello"));

		// the font button writes the tags Aegisub's edit/font does, from a font instead of a dialog
		QCOMPARE(bar->fontButton()->toolTip(), suble_qt::T("Select a font face and size"));
		// Aegisub's only edit box hotkeys besides Enter: Alt+1 to Alt+4 for the colours
		QStringList keys;
		for (QShortcut *shortcut : w.editBox()->findChildren<QShortcut *>())
			keys << shortcut->key().toString();
		keys.sort();
		QCOMPARE(keys, (QStringList{"Alt+1", "Alt+2", "Alt+3", "Alt+4"}));
	}

	void editBarShowOriginalKeepsTheLineAsItWas() {
		QSettings settings;
		const QVariant kept = settings.value("subtitle/show_original");
		auto restore = qScopeGuard([&] {
			if (kept.isValid()) settings.setValue("subtitle/show_original", kept);
			else settings.remove("subtitle/show_original");
		});

		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		auto *bar = w.editBar();
		QVERIFY(w.originalBox()->isHidden());
		QVERIFY(bar->originalRow()->isHidden());

		bar->showOriginalBox()->setChecked(true);
		QVERIFY(!w.originalBox()->isHidden());
		QVERIFY(!bar->originalRow()->isHidden());
		QCOMPARE(w.originalBox()->toPlainText(), QString("Hello"));
		QVERIFY(settings.value("subtitle/show_original").toBool());

		// the box keeps the text the line had when it was picked, whatever is typed into the editor
		w.editBox()->setPlainText("Changed");
		QCOMPARE(w.originalBox()->toPlainText(), QString("Hello"));

		bar->revertButton()->click();
		QCOMPARE(w.editBox()->toPlainText(), QString("Hello"));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("revert line"));

		w.editBox()->setPlainText("{\\b1}Some text");
		bar->clearTextButton()->click();
		QCOMPARE(QString::fromStdString(w.document().Line(0)->Text.get()), QString("{\\b1}"));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("clear line"));

		bar->insertOriginalButton()->click();
		QCOMPARE(QString::fromStdString(w.document().Line(0)->Text.get()), QString("Hello{\\b1}"));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("insert original"));

		bar->clearButton()->click();
		QVERIFY(w.document().Line(0)->Text.get().empty());

		bar->showOriginalBox()->setChecked(false);
		QVERIFY(w.originalBox()->isHidden());
		QVERIFY(bar->originalRow()->isHidden());
		QVERIFY(!settings.value("subtitle/show_original").toBool());
	}

	void editBoxEditsDocumentAndUndoRestores() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		w.editBox()->setPlainText("Changed");
		QCOMPARE(QString::fromStdString(w.document().Line(0)->Text.get()), QString("Changed"));
		QCOMPARE(w.grid()->model()->index(0, suble_qt::DocumentModel::Text).data().toString(), QString("Changed"));
		QVERIFY(w.document().IsModified());
		QVERIFY(w.actionByName("edit/undo")->isEnabled());
		w.actionByName("edit/undo")->trigger();
		QCOMPARE(w.grid()->model()->index(0, suble_qt::DocumentModel::Text).data().toString(), QString("Hello"));
		QCOMPARE(w.editBox()->toPlainText(), QString("Hello"));
		QVERIFY(w.actionByName("edit/redo")->isEnabled());
		w.actionByName("edit/redo")->trigger();
		QCOMPARE(w.grid()->model()->index(0, suble_qt::DocumentModel::Text).data().toString(), QString("Changed"));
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
	}

	// The pages are a column of thumbnails of one width: there is no handle to drag beside them, and
	// room past the thumbnails is room taken from the picture (owner's note on the Windows build).
	void pagesPanelIsOnlyAsWideAsItsThumbnails() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1280, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 3, 400, 600)));
		QApplication::processEvents();

		// no splitter beside the panel: the pages sit in a plain row with the rest of the window
		QVERIFY(!qobject_cast<QSplitter *>(w.pagesPanel()->parentWidget()));

		QVERIFY(w.pagesPanel()->count() > 0);
		const int item = w.pagesPanel()->item(0)->sizeHint().width();
		const int slack = w.pagesPanel()->width() - item;
		// only the panel's own chrome: the spacing either side, the frame, and room for the scrollbar
		const int chrome = 2 * w.pagesPanel()->spacing() + 2 * w.pagesPanel()->frameWidth() +
		                   w.pagesPanel()->verticalScrollBar()->sizeHint().width();
		QVERIFY2(slack == chrome, qPrintable(QString("panel %1, item %2, chrome %3")
		                                         .arg(w.pagesPanel()->width()).arg(item).arg(chrome)));
		// and the width does not drift when the window does
		w.resize(1500, 900);
		QApplication::processEvents();
		QCOMPARE(w.pagesPanel()->width(), item + chrome);
	}

	void screenKeepsItsSizeWhenTheWindowResizes() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1100, 780);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 400, 400)));
		auto view = [&] { return w.screen()->viewport()->size(); };
		auto settle = [&] { QApplication::processEvents(); QApplication::processEvents(); };
		auto numbers = [&] {
			return (QString("viewport %1x%2, window %3x%4, top %5/%6")
			                      .arg(view().width()).arg(view().height()).arg(w.width()).arg(w.height())
			                      .arg(w.topSplitter()->sizes().value(0))
			                      .arg(w.topSplitter()->sizes().value(1))
			                  + " | " + w.LastPaneTrace().join(" ; "));
		};
		QByteArray message;
		auto say = [&] { message = numbers().toUtf8(); return message.constData(); };

		// A quarter of the Screen width and height options is 480x270, which any window this test
		// can ask for will hold. The picture is then exactly that, as Aegisub's docked video display
		// is its video's size at its zoom (video_display.cpp: SetMinClientSize == SetMaxClientSize).
		w.zoomBox()->setEditText("25%");
		QTest::keyClick(w.zoomBox()->lineEdit(), Qt::Key_Return);
		settle();
		QVERIFY2(view() == QSize(480, 270), say());

		// A bigger window gives the room to the panes around it, not to the picture
		const int grid_before = w.grid()->height();
		const int edit_before = w.topSplitter()->widget(1)->width();
		w.resize(w.width() + 200, w.height() + 150);
		settle();
		if (w.width() > 1100 + 100) {   // the runner's screen may refuse to make it bigger
			QVERIFY2(view() == QSize(480, 270), say());
			QVERIFY(w.grid()->height() > grid_before);                    // the height goes to the grid
			QVERIFY(w.topSplitter()->widget(1)->width() > edit_before);   // the width to the edit panel
		}

		// A smaller window takes it out of the panes first, and the picture keeps its size
		w.resize(900, 700);
		settle();
		QVERIFY2(view() == QSize(480, 270), say());
		QVERIFY(w.topSplitter()->widget(1)->width() < edit_before);

		// Only when there is nothing left to give does the picture lose any, and it is all given
		// back as soon as the room returns
		w.resize(600, 620);
		settle();
		QVERIFY2(view().width() < 480, say());
		QCOMPARE(w.topSplitter()->sizes().value(1), 0);
		w.resize(1100, 780);
		settle();
		QVERIFY2(view() == QSize(480, 270), say());
	}

	void windowZoomResizesPaneAndSqueezesTheEditBox() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1900, 900);   // a small runner screen clamps this, so the checks are relative
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 400, 400)));
		w.zoomBox()->setEditText("12.5%");
		QTest::keyClick(w.zoomBox()->lineEdit(), Qt::Key_Return);
		QApplication::processEvents();
		const int before = w.screen()->width();
		const int edit_before = w.editBox()->width();
		w.actionByName("screen/zoom/100")->trigger();   // like Aegisub Set Zoom: the pane follows the zoom
		QApplication::processEvents();
		QVERIFY(w.screen()->width() > before);
		QVERIFY(w.editBox()->width() < edit_before);
		// The picture area keeps the aspect ratio of the Screen width and Screen height options
		// (960:540). It is the viewport that is sized to them, as Aegisub sizes its video display;
		// the widget around it also holds a frame and whatever scroll bars the pages ask for, which
		// are worth different numbers of pixels on different systems.
		auto pane = [&] {
			QWidget *view = w.screen()->viewport();
			return double(view->width()) / view->height();
		};
		auto layout_numbers = [&] {
			QWidget *block = w.topSplitter()->widget(0);
			auto sizes = [](QSplitter *split) {
				QStringList out;
				for (int size : split->sizes()) out << QString::number(size);
				return out.join("/");
			};
			return QString("viewport %1x%2, widget %3x%4, window %5x%6, wanted %7x%8, "
			               "top %9, right %10, block min %11x%12, edit min %13, grid min %14, bars %15x%16")
			    .arg(w.screen()->viewport()->width()).arg(w.screen()->viewport()->height())
			    .arg(w.screen()->width()).arg(w.screen()->height())
			    .arg(w.width()).arg(w.height())
			    .arg(w.LastPaneWanted().width()).arg(w.LastPaneWanted().height())
			    .arg(sizes(w.topSplitter())).arg(sizes(w.rightSplitter()))
			    .arg(block->minimumSizeHint().width()).arg(block->minimumSizeHint().height())
			    .arg(w.topSplitter()->widget(1)->minimumSizeHint().width())
			    .arg(w.rightSplitter()->widget(1)->minimumSizeHint().height())
			    .arg(w.visualToolsBar()->width()).arg(w.visualToolsBar()->height())
			    + " | " + w.LastPaneTrace().join(" ; ");
		};
		// A zoom the window cannot hold is not made to fit: the picture takes every pixel there is
		// and the edit panel gives way, as Aegisub's edit box does beside its pinned video display.
		// What does not fit is reached with the scroll bars.
		QVERIFY2(w.topSplitter()->sizes().value(0) >= w.topSplitter()->width() - 10, qPrintable(layout_numbers()));
		QCOMPARE(w.topSplitter()->sizes().value(1), 0);
		w.zoomBox()->setEditText("1000%");
		QTest::keyClick(w.zoomBox()->lineEdit(), Qt::Key_Return);
		QApplication::processEvents();
		QCOMPARE(w.topSplitter()->sizes().value(1), 0);
		QVERIFY2(w.screen()->viewport()->width() > 0, qPrintable(layout_numbers()));

		// At a zoom it can hold, the picture is exactly the size the options give it
		w.zoomBox()->setEditText("25%");
		QTest::keyClick(w.zoomBox()->lineEdit(), Qt::Key_Return);
		QApplication::processEvents();
		QApplication::processEvents();
		QVERIFY2(qAbs(pane() - 960.0 / 540.0) < 0.06, qPrintable(layout_numbers()));
		QCOMPARE(w.screen()->viewport()->size(), QSize(480, 270));
		QVERIFY(w.editBox()->width() > 0);   // and the edit panel has its room back
	}

	void screenSizeOptionsAndResetScreenPan() {
		QTemporaryDir dir;
		MainWindow w;
		// A window both this machine and the CI runners can really have: asking for a bigger one
		// gets whatever the desktop allows, which made this test mean different things on each.
		w.resize(1028, 749);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QSettings().setValue("screen/width", 320);
		QSettings().setValue("screen/height", 200);
		auto restore = qScopeGuard([] {
			QSettings().remove("screen/width");
			QSettings().remove("screen/height");
		});
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 300, 1200)));
		QApplication::processEvents();
		// images open at the options' size at the 50% default zoom
		QVERIFY(qAbs(w.screen()->viewport()->width() - 320) <= 1);
		QVERIFY(qAbs(w.screen()->viewport()->height() - 200) <= 1);
		// drag the horizontal splitter (screen against grid): the width follows, the aspect ratio stays
		QSplitter *vertical = nullptr;
		for (auto *s : w.findChildren<QSplitter *>())
			if (s->orientation() == Qt::Vertical && s->count() == 2 && s->widget(1) == w.grid()) vertical = s;
		QVERIFY(vertical);
		const int all = vertical->height();
		vertical->setSizes({all / 2, all - all / 2});
		vertical->splitterMoved(all / 2, 1);
		QApplication::processEvents();
		// It grew well past the 200 it was given and kept its shape. How far it grew is the window's
		// business: this one is the size the smallest runner can give (its desktop is 1024x768), and
		// the chrome around the picture is a few pixels taller on Windows than here.
		QVERIFY2(w.screen()->height() > 200 + 20, panes(w).constData());
		QVERIFY(qAbs(double(w.screen()->width()) / w.screen()->height() - 320.0 / 200.0) < 0.05);
		// Reset Screen Pan puts the size from the options back (both splitters)
		w.actionByName("screen/reset_pan")->trigger();
		QApplication::processEvents();
		QVERIFY(qAbs(w.screen()->viewport()->width() - 320) <= 2);
		QVERIFY(qAbs(w.screen()->viewport()->height() - 200) <= 2);
		// a changed option applies on the next reset, again with its own aspect ratio
		QSettings().setValue("screen/width", 360);   // small enough for the narrow window of a CI runner
		QSettings().setValue("screen/height", 300);
		w.actionByName("screen/reset_pan")->trigger();
		QApplication::processEvents();
		QVERIFY(qAbs(w.screen()->viewport()->width() - 360) <= 2);
		QVERIFY(qAbs(w.screen()->viewport()->height() - 300) <= 2);
	}

	void currentPageIsTheOneFillingTheScreen() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1500, 900);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 3, 300, 2400)));
		auto *screen = w.screen();
		QCOMPARE(screen->CurrentPage(), size_t(0));

		// zoomed out, more than one page is on the screen at once
		screen->SetScale(0.25);
		QApplication::processEvents();
		// scroll until the second page fills it and only a little of the first shows at the top edge
		const QRect second = screen->PageRect(1);
		screen->verticalScrollBar()->setValue(second.top() + screen->verticalScrollBar()->value() - 40);
		QApplication::processEvents();

		QVERIFY(screen->PageRect(0).bottom() > 0);   // the first page is still there, as a sliver
		// it used to be the page under the top edge that counted, so the snapshot came from the first
		QCOMPARE(screen->PageAtView(), size_t(1));
		QCOMPARE(screen->CurrentPage(), size_t(1));
		QCOMPARE(w.seekBar()->value(), 1);           // the seek bar and the pages panel follow it
	}

	void pictureCanBeDraggedFreelyAndResetCentresIt() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1500, 900);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 300, 1200)));
		QWidget *vp = w.screen()->viewport();
		const int centred = w.screen()->PageRect(0).center().x();
		// a middle-button drag may take the picture far to the right, until a tenth of the pane still shows it
		QTest::mousePress(vp, Qt::MiddleButton, Qt::NoModifier, QPoint(50, 50));
		QTest::mouseMove(vp, QPoint(50 + vp->width() * 2, 50));
		QTest::mouseRelease(vp, Qt::MiddleButton, Qt::NoModifier, QPoint(50 + vp->width() * 2, 50));
		const QRect moved = w.screen()->PageRect(0);
		QVERIFY(moved.left() > vp->width() / 2);
		QVERIFY(moved.left() < vp->width());
		// and above the first page (black space)
		QTest::mousePress(vp, Qt::MiddleButton, Qt::NoModifier, QPoint(50, 50));
		QTest::mouseMove(vp, QPoint(50, 50 + vp->height() / 2));
		QTest::mouseRelease(vp, Qt::MiddleButton, Qt::NoModifier, QPoint(50, 50 + vp->height() / 2));
		QVERIFY(w.screen()->PageRect(0).top() > 0);
		w.actionByName("screen/reset_pan")->trigger();
		QCOMPARE(w.screen()->PageRect(0).center().x(), centred);
		QCOMPARE(w.screen()->PageRect(0).top(), 0);
	}

	void shiftWheelScrollsSideways() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1500, 900);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 2400, 400)));
		w.actionByName("screen/zoom/100")->trigger();
		QApplication::processEvents();
		QVERIFY(w.screen()->ContentWidth() > w.screen()->viewport()->width() + 600);
		auto restore = qScopeGuard([&] { w.SetWheelActions(7, 2, 8); });
		w.SetWheelActions(7, 2, 8);   // the default
		QWidget *vp = w.screen()->viewport();
		const int before = w.screen()->horizontalScrollBar()->value();
		QWheelEvent e(QPointF(50, 50), vp->mapToGlobal(QPointF(50, 50)), QPoint(), QPoint(0, -120),
		              Qt::NoButton, Qt::ShiftModifier, Qt::NoScrollPhase, false);
		QApplication::sendEvent(vp, &e);
		QCOMPARE(w.screen()->horizontalScrollBar()->value(), before + w.screen()->ScrollStep());
	}

	void wheelActionsFollowTheOptions() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1900, 900);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 3, 300, 1200)));
		w.actionByName("screen/zoom/100")->trigger();
		// the wheel settings are remembered, so always put the Suble default back
		auto restore = qScopeGuard([&] { w.SetWheelActions(7, 2, 8); });
		QWidget *vp = w.screen()->viewport();
		auto wheel = [&](int dy, Qt::KeyboardModifiers m) {
			QWheelEvent e(QPointF(50, 50), vp->mapToGlobal(QPointF(50, 50)), QPoint(), QPoint(0, dy),
			              Qt::NoButton, m, Qt::NoScrollPhase, false);
			QApplication::sendEvent(vp, &e);
		};
		// Aegisub's own defaults: plain wheel resizes the box, Shift pans 5 pixels per notch
		w.SetWheelActions(0, 2, 4);
		wheel(120, Qt::NoModifier);
		QCOMPARE(w.screen()->Scale(), 1.125);
		QCOMPARE(w.zoomBox()->currentText(), QString("112.5%"));
		w.screen()->verticalScrollBar()->setValue(500);
		wheel(120, Qt::ShiftModifier);
		QCOMPARE(w.screen()->verticalScrollBar()->value(), 495);
		// Ctrl+Shift does nothing
		wheel(120, Qt::ControlModifier | Qt::ShiftModifier);
		QCOMPARE(w.screen()->verticalScrollBar()->value(), 495);
		// Reversed resize
		w.SetWheelActions(1, 2, 4);
		wheel(120, Qt::NoModifier);
		QCOMPARE(w.screen()->Scale(), 1.0);
		// "Does nothing"
		w.SetWheelActions(6, 2, 4);
		const int kept = w.screen()->verticalScrollBar()->value();
		wheel(-120, Qt::NoModifier);
		QCOMPARE(w.screen()->Scale(), 1.0);
		QCOMPARE(w.screen()->verticalScrollBar()->value(), kept);
	}

	void enterOnTheLastLineCreatesALine() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		w.grid()->selectRow(1);
		QCOMPARE(w.document().LineCount(), 2);
		QTest::keyClick(w.editBox(), Qt::Key_Return);   // Aegisub grid/line/next/create
		QCOMPARE(w.document().LineCount(), 3);
		QCOMPARE(w.document().ActiveRow(), 2);
		QCOMPARE(w.editBox()->toPlainText(), QString());
		QCOMPARE(QString::fromStdString(w.document().Line(2)->Style.get()), QString("Default"));
	}

	void hardSpaceAndTab() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		w.editBox()->moveCursor(QTextCursor::End);
		QTest::keyClick(w.editBox(), Qt::Key_Space, Qt::ControlModifier | Qt::ShiftModifier);
#ifndef Q_OS_MACOS
		QVERIFY(w.editBox()->toPlainText().endsWith("\\h"));
#endif
		QVERIFY(w.editBox()->tabChangesFocus());   // Aegisub: Tab moves the focus
	}

	void gridWheelScrollsThreeRows() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1500, 900);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		for (int i = 0; i < 60; ++i) w.document().InsertLine(w.document().LineCount(), std::nullopt);
		QWidget *vp = w.grid()->viewport();
		w.grid()->verticalScrollBar()->setValue(0);
		QWheelEvent down(QPointF(50, 50), vp->mapToGlobal(QPointF(50, 50)), QPoint(), QPoint(0, -120),
		                 Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
		QApplication::sendEvent(vp, &down);
		QCOMPARE(w.grid()->verticalScrollBar()->value(), 3);   // Aegisub base_grid: 3 rows per notch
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
		QString out = dir.filePath("out.suble");
		QString err;
		QVERIFY2(w.SaveFile(out, &err), qPrintable(err));
		QVERIFY(!w.document().IsModified());
		QCOMPARE(w.filePath(), out);
		MainWindow w2;
		QVERIFY2(w2.OpenFile(out, &err), qPrintable(err));
		QCOMPARE(w2.grid()->model()->rowCount(), 2);
		QCOMPARE(w2.grid()->model()->index(0, suble_qt::DocumentModel::Text).data().toString(), QString("Saved text"));
		QCOMPARE(w2.filePath(), out);
	}

	void badFileGivesError() {
		QTemporaryDir dir;
		QString path = dir.filePath("bad.suble");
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

	static QStringList WriteImages(QTemporaryDir &dir, int count, int w = 800, int h = 1200) {
		QStringList paths;
		for (int i = 0; i < count; ++i) {
			QImage img(w, h, QImage::Format_RGB32);
			img.fill(Qt::white);
			QString path = dir.filePath(QString("page%1.png").arg(i + 1, 2, 10, QChar('0')));
			img.save(path);
			paths << path;
		}
		return paths;
	}

	void openImagesAddsPages() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QString err;
		// Given in reverse order: pages come out in natural file name order.
		QStringList paths = WriteImages(dir, 3);
		std::reverse(paths.begin(), paths.end());
		QVERIFY2(w.OpenImages(paths, &err), qPrintable(err));
		QCOMPARE(w.document().Proj().pages.size(), size_t(3));
		QCOMPARE(QString::fromStdString(w.document().Proj().pages[0].name), QString("page01.png"));
		QCOMPARE(w.pagesPanel()->count(), 3);
		QCOMPARE(w.seekBar()->maximum(), 2);
		QCOMPARE(int(w.screen()->PageCount()), 3);
		QVERIFY(w.document().IsModified());
		w.actionByName("edit/undo")->trigger();
		QCOMPARE(w.pagesPanel()->count(), 0);
		w.actionByName("edit/redo")->trigger();
		QCOMPARE(w.pagesPanel()->count(), 3);
		w.actionByName("screen/close")->trigger();
		QCOMPARE(w.pagesPanel()->count(), 0);
	}

	void badImageGivesError() {
		QTemporaryDir dir;
		QString path = dir.filePath("bad.png");
		QFile f(path);
		f.open(QIODevice::WriteOnly);
		f.write("not an image");
		f.close();
		MainWindow w;
		QString err;
		QVERIFY(!w.OpenImages({path}, &err));
		QVERIFY(!err.isEmpty());
		QCOMPARE(w.document().Proj().pages.size(), size_t(0));
	}

	void selectingLineScrollsToItsPage() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1280, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 3)));
		w.grid()->selectRow(1);   // "World" is on page 2 (second slot)
		QCOMPARE(int(w.screen()->CurrentPage()), 1);
		QCOMPARE(w.screen()->PageRect(1).top(), 0);
		QCOMPARE(w.pagesPanel()->currentRow(), 1);
		QCOMPARE(w.seekBar()->value(), 1);
		w.grid()->selectRow(0);
		QCOMPARE(int(w.screen()->CurrentPage()), 0);
		QCOMPARE(w.screen()->PageRect(0).top(), 0);
		QCOMPARE(w.seekBar()->value(), 0);
	}

	void panelAndSeekBarScrollScreen() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1280, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 3)));
		w.seekBar()->setValue(1);
		QCOMPARE(int(w.screen()->CurrentPage()), 1);
		QCOMPARE(w.pagesPanel()->currentRow(), 1);
		w.pagesPanel()->setCurrentRow(0);
		QCOMPARE(int(w.screen()->CurrentPage()), 0);
		QCOMPARE(w.seekBar()->value(), 0);
		// Scrolling the screen by hand moves the panel and the seek bar.
		w.screen()->verticalScrollBar()->setValue(w.screen()->PageRect(2).top() + w.screen()->verticalScrollBar()->value());
		QCOMPARE(int(w.screen()->CurrentPage()), 2);
		QCOMPARE(w.seekBar()->value(), 2);
		QCOMPARE(w.pagesPanel()->currentRow(), 2);
	}

	void overlayAppearsOnTheRightPage() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1280, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir, true)));   // one line, on page 2
		QVERIFY(w.OpenImages(WriteImages(dir, 3)));

		// Skip where libass finds no fonts (the rendering itself is covered by the core tests).
		suble::PageRenderer probe;
		probe.SetScript(w.document().ScriptText());
		if (probe.Render({800, 1200}, 1).images.empty()) QSKIP("libass produced no glyphs on this machine");

		auto non_white = [&](size_t page) {
			// The subtitle sits at the bottom of the page, so scroll until the page bottom is visible.
			w.screen()->ScrollToPage(page);
			auto *bar = w.screen()->verticalScrollBar();
			bar->setValue(bar->value() + w.screen()->PageRect(page).bottom() - w.screen()->viewport()->height() + 1);
			QCoreApplication::processEvents();
			QImage img = w.screen()->viewport()->grab().toImage().convertToFormat(QImage::Format_RGB32);
			QRect r = DeviceRect(w.screen()->PageRect(page), img);
			int count = 0;
			for (int y = r.top(); y <= r.bottom(); ++y)
				for (int x = r.left(); x <= r.right(); ++x)
					if ((img.pixel(x, y) & 0xFFFFFF) != 0xFFFFFF) ++count;
			return count;
		};
		QCOMPARE(non_white(0), 0);
		QVERIFY(non_white(1) > 50);
		QCOMPARE(non_white(2), 0);

		// Editing the text redraws the overlay.
		w.grid()->selectRow(0);
		w.editBox()->setPlainText("");
		QCOMPARE(non_white(1), 0);
	}

	void insertedLineGoesOnTheCurrentPage() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 3)));
		w.seekBar()->setValue(2);
		w.actionByName("subtitle/insert/after")->trigger();
		int row = w.document().ActiveRow();
		QVERIFY(w.document().PageOfLine(row).has_value());
		QCOMPARE(int(*w.document().PageOfLine(row)), 2);
	}

	void zoomActionsAndDropDown() {
		MainWindow w;
		QComboBox *box = w.zoomBox();
		QCOMPARE(box->count(), 24);
		QCOMPARE(box->itemText(0), QString("12.5%"));
		QCOMPARE(box->itemText(7), QString("100%"));
		QCOMPARE(box->itemText(23), QString("300%"));
		w.actionByName("screen/zoom/200")->trigger();
		QCOMPARE(w.screen()->Scale(), 2.0);
		QCOMPARE(box->currentText(), QString("200%"));
		w.actionByName("screen/zoom/in")->trigger();
		QCOMPARE(w.screen()->Scale(), 2.125);
		w.actionByName("screen/zoom/50")->trigger();
		QCOMPARE(box->currentText(), QString("50%"));
		w.actionByName("screen/zoom/out")->trigger();
		QCOMPARE(box->currentText(), QString("37.5%"));
		// Typing a value and choosing from the list both work.
		box->setEditText("150%");
		QTest::keyClick(box->lineEdit(), Qt::Key_Return);
		QCOMPARE(w.screen()->Scale(), 1.5);
		Q_EMIT box->activated(7);
		QCOMPARE(w.screen()->Scale(), 1.0);
		// Reset Screen Pan only resets the content zoom; the window zoom stays (Aegisub video/reset_pan).
		w.actionByName("screen/zoom/200")->trigger();
		w.actionByName("screen/reset_pan")->trigger();
		QCOMPARE(w.screen()->Scale(), 2.0);
		// Aegisub's zoom hotkeys: Ctrl+KP_Add and Ctrl+KP_Subtract
		QCOMPARE(w.actionByName("screen/zoom/in")->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_Plus));
		QCOMPARE(w.actionByName("screen/zoom/out")->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_Minus));
		// The window zoom goes up to 1000%
		box->setEditText("1000%");
		QTest::keyClick(box->lineEdit(), Qt::Key_Return);
		QCOMPARE(w.screen()->Scale(), 10.0);
	}

	void screenMenuEntries() {
		MainWindow w;
		QMenu *screen = w.menuBar()->actions().at(3)->menu();
		QStringList items;
		for (QAction *a : screen->actions()) if (!a->isSeparator()) items << Plain(a->text());
		QCOMPARE(items.mid(0, 4), (QStringList{"Add Image(s)...", "Remove Selected Image(s)", "Close Image(s)", "Recent"}));
		QMenu *pages_menu = w.BuildPagesMenu();
		QStringList ctx;
		for (QAction *a : pages_menu->actions()) ctx << Plain(a->text());
		QCOMPARE(ctx, (QStringList{"Add Image(s)...", "Remove Selected Image(s)"}));
		delete pages_menu;
	}

	void narrowStripStartsAtHundredPercent() {
		// A narrow, very long strip must not be zoomed up to fill the whole pane (it was 211% before).
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1028, 749);   // as above: the size the smallest runner can really give
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 300, 12000)));
		QCOMPARE(w.screen()->Scale(), 0.5);   // the default zoom is 50%
		QVERIFY2(w.editBox()->width() >= 240, panes(w).constData());
		// Wider than the room: it is fitted down (never up)
		MainWindow w2;
		w2.resize(1000, 800);
		w2.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w2));
		QVERIFY(w2.OpenImages(WriteImages(dir, 1, 3000, 4000)));
		QVERIFY(w2.screen()->Scale() < 1.0);
		QVERIFY(w2.screen()->Scale() >= 0.125);
		// Reset Screen Pan returns to the window zoom
		w.actionByName("screen/zoom/200")->trigger();
		QCOMPARE(w.screen()->Scale(), 2.0);
		w.actionByName("screen/reset_pan")->trigger();
		QCOMPARE(w.screen()->Scale(), 2.0);
	}

	void ctrlWheelZoomsAndMiddleDragPans() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1900, 900);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 3, 300, 1200)));
		// The default zoom is 50%, as the Default Zoom option says.
		QCOMPARE(w.screen()->Scale(), 0.5);
		QCOMPARE(w.zoomBox()->currentText(), QString("50%"));
		QCOMPARE(w.zoomBox()->currentIndex(), 3);   // the selected item follows, so the wheel over the box steps from here
		w.actionByName("screen/zoom/100")->trigger();
		QCOMPARE(w.zoomBox()->currentIndex(), 7);
		QWidget *vp = w.screen()->viewport();
		w.screen()->verticalScrollBar()->setValue(0);
		QWheelEvent plain(QPointF(50, 50), vp->mapToGlobal(QPointF(50, 50)), QPoint(), QPoint(0, 120),
		                  Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
		QApplication::sendEvent(vp, &plain);
		QCOMPARE(w.screen()->Scale(), 1.0);   // an ordinary wheel only scrolls
		const int pane_before = w.screen()->width();
		// Ctrl+wheel zooms the content by 12.5% per notch inside the pane (Aegisub ZOOM_VIDEO): the pane and the
		// drop-down (window zoom) do not change.
		QWheelEvent zoom(QPointF(50, 50), vp->mapToGlobal(QPointF(50, 50)), QPoint(), QPoint(0, 120),
		                 Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
		QApplication::sendEvent(vp, &zoom);
		QCOMPARE(w.screen()->Scale(), 1.125);
		QCOMPARE(w.zoomBox()->currentText(), QString("100%"));
		QApplication::sendEvent(vp, &zoom);
		QVERIFY(qAbs(w.screen()->Scale() - 1.125 * 1.125) < 1e-9);
		QWheelEvent zoom_out(QPointF(50, 50), vp->mapToGlobal(QPointF(50, 50)), QPoint(), QPoint(0, -120),
		                     Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
		QApplication::sendEvent(vp, &zoom_out);
		QVERIFY(qAbs(w.screen()->Scale() - 1.125 * 1.125 * (1 - 0.125)) < 1e-9);
		QCOMPARE(w.screen()->width(), pane_before);
		// Reset Screen Pan: content zoom back to 1, window zoom unchanged
		w.actionByName("screen/reset_pan")->trigger();
		QCOMPARE(w.screen()->Scale(), 1.0);
		// Middle button drag pans
		w.screen()->verticalScrollBar()->setValue(500);
		QTest::mousePress(vp, Qt::MiddleButton, Qt::NoModifier, QPoint(100, 100));
		QTest::mouseMove(vp, QPoint(100, 60));
		QTest::mouseRelease(vp, Qt::MiddleButton, Qt::NoModifier, QPoint(100, 60));
		QCOMPARE(w.screen()->verticalScrollBar()->value(), 540);
	}

	void removePagesWithCtrlAndShiftSelection() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 4)));
		// Ctrl+click style: rows 0 and 2
		w.pagesPanel()->clearSelection();
		w.pagesPanel()->item(0)->setSelected(true);
		w.pagesPanel()->item(2)->setSelected(true);
		QVERIFY(w.actionByName("screen/remove")->isEnabled());
		w.actionByName("screen/remove")->trigger();
		QCOMPARE(w.document().Proj().pages.size(), size_t(2));
		QCOMPARE(w.pagesPanel()->count(), 2);
		QCOMPARE(QString::fromStdString(w.document().Proj().pages[0].name), QString("page02.png"));
		// "World" was on page 2 (index 1) which stays, now index 0
		QCOMPARE(int(*w.document().PageOfLine(1)), 0);
		w.actionByName("edit/undo")->trigger();
		QCOMPARE(w.pagesPanel()->count(), 4);
		QCOMPARE(int(*w.document().PageOfLine(1)), 1);
		// A range, as Shift+click gives
		w.pagesPanel()->clearSelection();
		for (int i = 1; i <= 3; ++i) w.pagesPanel()->item(i)->setSelected(true);
		QVERIFY(w.RemoveSelectedPages());
		QCOMPARE(w.pagesPanel()->count(), 1);
	}

	void pageSpinSetsThePageOfSelectedLines() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(!w.pageSpin()->isEnabled());   // no pages yet
		QVERIFY(w.OpenImages(WriteImages(dir, 3)));
		QVERIFY(w.pageSpin()->isEnabled());
		QCOMPARE(w.pageSpin()->maximum(), 3);
		QCOMPARE(w.pageSpin()->value(), 1);   // "Hello" is on page 1
		w.grid()->selectRow(1);
		QCOMPARE(w.pageSpin()->value(), 2);
		w.pageSpin()->setValue(3);
		QCOMPARE(int(*w.document().PageOfLine(1)), 2);
		QCOMPARE(int(w.screen()->CurrentPage()), 2);
		// the panel and the seek bar come along with the screen
		QCOMPARE(w.pagesPanel()->currentRow(), 2);
		QVERIFY(w.pagesPanel()->item(2)->isSelected());
		QCOMPARE(w.seekBar()->value(), 2);
		w.actionByName("edit/undo")->trigger();
		QCOMPARE(int(*w.document().PageOfLine(1)), 1);
		// Undo restores the selection of that undo point; the spin shows the active line's page.
		QCOMPARE(w.pageSpin()->value(), int(*w.document().PageOfLine(w.document().ActiveRow())) + 1);
		// Several selected lines move together
		w.grid()->selectAll();
		w.pageSpin()->setValue(3);
		QCOMPARE(int(*w.document().PageOfLine(0)), 2);
		QCOMPARE(int(*w.document().PageOfLine(1)), 2);
	}

	void pageSpacingIsAppliedSavedAndRestored() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1280, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 3)));
		auto gap = [&] { return w.screen()->PageRect(1).top() - w.screen()->PageRect(0).bottom() - 1; };
		QCOMPARE(w.document().PageSpacing(), 20);   // the default is 20 px
		QCOMPARE(w.spacingSpin()->value(), 20);
		w.screen()->SetScale(1.0);
		QVERIFY(qAbs(gap() - 20) <= 1);
		w.spacingSpin()->setValue(50);
		QCOMPARE(w.document().PageSpacing(), 50);
		QCOMPARE(w.screen()->PageSpacing(), 50);
		QVERIFY(qAbs(gap() - 50) <= 1);
		QString out = dir.filePath("spacing.suble");
		QString err;
		QVERIFY2(w.SaveFile(out, &err), qPrintable(err));
		MainWindow w2;
		QVERIFY2(w2.OpenFile(out, &err), qPrintable(err));
		QCOMPARE(w2.spacingSpin()->value(), 50);
		QCOMPARE(w2.screen()->PageSpacing(), 50);
		w.actionByName("edit/undo")->trigger();
		QCOMPARE(w.spacingSpin()->value(), 20);
		QCOMPARE(w.screen()->PageSpacing(), 20);
	}

	void tallPagesGetReadableThumbnails() {
		QTemporaryDir dir;
		QImage tall(800, 20000, QImage::Format_RGB32);
		tall.fill(Qt::white);
		QString path = dir.filePath("strip.png");
		QVERIFY(tall.save(path));
		MainWindow w;
		QVERIFY(w.OpenImages({path}));
		QIcon icon = w.pagesPanel()->item(0)->icon();
		QVERIFY(!icon.availableSizes().isEmpty());
		QSize size = icon.availableSizes().first();
		QCOMPARE(size.width(), 120);
		QCOMPARE(size.height(), 480);   // a long preview of the top of the strip, not a thin sliver
	}

	void reopeningAnotherProjectWithSameNamesShowsItsOwnImages() {
		QTemporaryDir dir;
		QImage red(100, 100, QImage::Format_RGB32), blue(100, 100, QImage::Format_RGB32);
		red.fill(Qt::red);
		blue.fill(Qt::blue);
		QDir().mkpath(dir.filePath("one"));
		QDir().mkpath(dir.filePath("two"));
		QString a = dir.filePath("one/page.png"), b = dir.filePath("two/page.png");
		QVERIFY(red.save(a));
		QVERIFY(blue.save(b));
		QString err, pa = dir.filePath("a.suble"), pb = dir.filePath("b.suble");
		{
			MainWindow x;
			QVERIFY(x.OpenImages({a}));
			QVERIFY(x.SaveFile(pa, &err));
		}
		{
			MainWindow x;
			QVERIFY(x.OpenImages({b}));
			QVERIFY(x.SaveFile(pb, &err));
		}
		MainWindow w;
		w.resize(900, 700);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(pa, &err));
		auto center_color = [&] {
			QImage img = w.screen()->viewport()->grab().toImage().convertToFormat(QImage::Format_RGB32);
			QRect r = DeviceRect(w.screen()->PageRect(0), img);
			return img.pixel(r.center().x(), r.center().y()) & 0xFFFFFF;
		};
		QCOMPARE(center_color(), 0xFF0000u);
		QVERIFY(w.OpenFile(pb, &err));
		QCOMPARE(center_color(), 0x0000FFu);
	}

	void scrollSpeedIsFasterAndConfigurable() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1280, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.screen()->ScrollStep() >= 200);   // far above Qt's default of 60 pixels per step
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 3)));
		w.SetScrollStep(300);
		QCOMPARE(w.screen()->ScrollStep(), 300);
		w.screen()->verticalScrollBar()->setValue(0);
		QWidget *vp = w.screen()->viewport();
		QWheelEvent down(QPointF(50, 50), vp->mapToGlobal(QPointF(50, 50)), QPoint(), QPoint(0, -120),
		                 Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
		QApplication::sendEvent(vp, &down);
		QCOMPARE(w.screen()->verticalScrollBar()->value(), 300);
		QWheelEvent up(QPointF(50, 50), vp->mapToGlobal(QPointF(50, 50)), QPoint(), QPoint(0, 120),
		               Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
		QApplication::sendEvent(vp, &up);
		QCOMPARE(w.screen()->verticalScrollBar()->value(), 0);
		// The setting is remembered for the next window.
		MainWindow w2;
		QCOMPARE(w2.screen()->ScrollStep(), 300);
	}

	void optionsDialogChangesScrollSpeed() {
		MainWindow w;
		QVERIFY(w.actionByName("app/options")->isEnabled());
		suble_qt::OptionsDialog d(240);
		QCOMPARE(d.scrollSpin()->value(), 240);
		d.scrollSpin()->setValue(500);
		QCOMPARE(d.ScrollStep(), 500);
		// Aegisub's page order without the audio pages
		QStringList page_titles;
		for (int i = 0; i < d.findChild<QListWidget *>("optionsPages")->count(); ++i)
			page_titles << d.findChild<QListWidget *>("optionsPages")->item(i)->text();
		QCOMPARE(page_titles, (QStringList{"General", "Screen", "Interface", "Colors", "Backup"}));
		QCOMPARE(d.DefaultZoomIndex(), 3);   // 50%
		QCOMPARE(d.WheelAction(0), 7);   // plain wheel scrolls the pages
		QCOMPARE(d.WheelAction(1), 2);   // Ctrl zooms, as in Aegisub
		QCOMPARE(d.WheelAction(2), 8);   // Shift scrolls sideways
		d.SetWheelAction(2, 4);
		QCOMPARE(d.WheelAction(2), 4);   // "Pans the screen" stays a choice
		QCOMPARE(d.ScreenWidth(), 960);    // Aegisub's 1920x1080 video at 50%
		QCOMPARE(d.ScreenHeight(), 540);
		d.screenWidthSpin()->setValue(1234);
		d.screenHeightSpin()->setValue(777);
		d.screenWidthReset()->click();     // each value has a reset button
		QCOMPARE(d.ScreenWidth(), 960);
		QCOMPARE(d.ScreenHeight(), 777);
		d.screenHeightReset()->click();
		QCOMPARE(d.ScreenHeight(), 540);
		d.SetWheelAction(0, 0);
		QCOMPARE(d.WheelAction(0), 0);
		QCOMPARE(d.defaultZoomBox()->itemText(7), QString("100%"));
	}

	void screenPageOptions() {
		// Aegisub's Video page on the Screen page, as far as requirements section 13 keeps it
		suble_qt::OptionsDialog d(240);
		QCOMPARE(d.showPagesBox()->text(), QString("Show pages in slider"));
		QVERIFY(d.ShowPagesInSlider());        // Aegisub's "Show keyframes in slider" is on by default
		QCOMPARE(d.autohideBox()->text(), QString("Only show visual tools when mouse is over screen"));
		QVERIFY(!d.VisualToolsAutohide());     // Aegisub Tool/Visual/Autohide: off
		QCOMPARE(d.ScreenshotPath(), QString("?pages"));
		QCOMPARE(d.screenshotBox()->count(), 3);
		QCOMPARE(d.screenshotBox()->itemText(1), QString("?script"));
		QCOMPARE(d.screenshotBox()->itemText(2), QString("."));
		d.SetScreenshotPath(".");
		QCOMPARE(d.ScreenshotPath(), QString("."));
		// the options requirements section 13 removes are not on the page
		QStringList texts;
		for (auto *box : d.findChildren<QCheckBox *>()) texts << box->text();
		for (auto *label : d.findChildren<QLabel *>()) texts << label->text();
		for (auto *group : d.findChildren<QGroupBox *>()) texts << group->title();
		for (QString const &text : texts) {
			QVERIFY2(!text.contains("audio", Qt::CaseInsensitive), qPrintable(text));
			QVERIFY2(!text.contains("Fast jump"), qPrintable(text));
			QVERIFY2(!text.contains("Script Resolution"), qPrintable(text));
			QVERIFY2(!text.contains("Seek video"), qPrintable(text));
			// the renderer drops LayoutResX/Y and images carry no colour matrix: both sections are gone
			QVERIFY2(!text.contains("Layout Resolution"), qPrintable(text));
			QVERIFY2(!text.contains("YCbCr"), qPrintable(text));
		}
	}

	void generalPageOptions() {
		// Aegisub's General page, as far as requirements section 13 keeps it
		suble_qt::OptionsDialog d(240);
		QCOMPARE(d.showToolbarBox()->text(), QString("Show main toolbar"));
		QVERIFY(d.ShowToolbar());
		QCOMPARE(d.loadLinkedBox()->count(), 3);
		QCOMPARE(d.loadLinkedBox()->itemText(0), QString("Never"));
		QCOMPARE(d.LoadLinkedFiles(), 1);   // Always: the linked files are the pages themselves
		d.SetLoadLinkedFiles(2);
		QCOMPARE(d.LoadLinkedFiles(), 2);
		QCOMPARE(d.UndoLevels(), 50);       // Aegisub's Limits/Undo Levels
		QCOMPARE(d.undoLevelsSpin()->minimum(), 2);
		QCOMPARE(d.undoLevelsSpin()->maximum(), 10000);
		QCOMPARE(d.FitMinSize(), 8);        // Suble's own: the smallest size Fit text may use
		QCOMPARE(d.fitMinSizeSpin()->minimum(), 1);
		d.SetFitMinSize(24);
		QCOMPARE(d.FitMinSize(), 24);
		QCOMPARE(d.MruFiles(), 16);         // Aegisub's Limits/MRU
		QCOMPARE(d.mruFilesSpin()->maximum(), 16);
		d.SetMruFiles(3);
		QCOMPARE(d.MruFiles(), 3);
	}

	void interfacePageOptions() {
		// Aegisub's Interface page, in its groups
		suble_qt::OptionsDialog d(240);
		QStringList groups;
		for (auto *group : d.findChildren<QGroupBox *>()) groups << group->title();
		QVERIFY(groups.contains("Edit Box"));
		QVERIFY(groups.contains("Grid"));
		QVERIFY(groups.contains("Translation Assistant"));
		QVERIFY(!d.CallTips());               // Aegisub "App/Call Tips": off
		QCOMPARE(d.callTipsBox()->text(), QString("Enable call tips"));
		QVERIFY(d.SyntaxHighlighting());      // Aegisub: on
		QCOMPARE(d.syntaxBox()->text(), QString("Enable syntax highlighting"));
		QVERIFY(d.FocusGridOnClick());        // Aegisub "Subtitle/Grid/Focus Allow": on
		QVERIFY(d.SkipWhitespace());          // Aegisub's Translation Assistant option: on
		d.SetSyntaxHighlighting(false);
		QVERIFY(!d.SyntaxHighlighting());
		// the two fonts are shown as "face, size" and come back the same
		QFont font("Courier New");
		font.setPointSize(13);
		d.SetEditBoxFont(font);
		QCOMPARE(d.EditBoxFont().family(), QString("Courier New"));
		QCOMPARE(d.EditBoxFont().pointSize(), 13);
		QVERIFY(d.editFontEdit()->text().contains("13"));
		d.SetGridFont(font);
		QCOMPARE(d.GridFont().pointSize(), 13);
		// Aegisub's character counter options are not here: Suble has no counter and no seconds
		for (QString const &title : groups) QVERIFY2(!title.contains("Character"), qPrintable(title));
	}

	void syntaxColoursFollowAegisub() {
		// the defaults are Aegisub's, from its default_config.json
		QCOMPARE(suble_qt::colours::Get("Subtitle/Syntax/Tags"), QColor(90, 90, 90));
		QCOMPARE(suble_qt::colours::Get("Subtitle/Syntax/Brackets"), QColor(20, 50, 255));
		QCOMPARE(suble_qt::colours::Get("Subtitle Grid/Background/Selection"), QColor(206, 255, 231));
		QVERIFY(suble_qt::colours::Bold("Subtitle/Syntax/Tags"));
		QVERIFY(!suble_qt::colours::Bold("Subtitle/Syntax/Normal"));
		QVERIFY(!suble_qt::colours::Get("No Such Colour").isValid());
		// a colour of one's own, and back to Aegisub's
		suble_qt::colours::Set("Subtitle/Syntax/Tags", QColor(1, 2, 3));
		QCOMPARE(suble_qt::colours::Get("Subtitle/Syntax/Tags"), QColor(1, 2, 3));
		QCOMPARE(suble_qt::colours::Default("Subtitle/Syntax/Tags"), QColor(90, 90, 90));
		suble_qt::colours::Set("Subtitle/Syntax/Tags", QColor());
		QCOMPARE(suble_qt::colours::Get("Subtitle/Syntax/Tags"), QColor(90, 90, 90));
	}

	void editBoxHighlightsTags() {
		suble_qt::EditBox box;
		box.setPlainText("{\\b1}Hello");
		auto formats = box.document()->firstBlock().layout()->formats();
		QVERIFY(!formats.isEmpty());
		auto colour_at = [&](int index) {
			QColor found;
			for (auto const &range : formats)
				if (index >= range.start && index < range.start + range.length) found = range.format.foreground().color();
			return found;
		};
		// {  the brace, \  the slash, b1 the tag, } the brace again, then plain text
		QCOMPARE(colour_at(0), suble_qt::colours::Get("Subtitle/Syntax/Brackets"));
		QCOMPARE(colour_at(1), suble_qt::colours::Get("Subtitle/Syntax/Slashes"));
		QCOMPARE(colour_at(2), suble_qt::colours::Get("Subtitle/Syntax/Tags"));
		QCOMPARE(colour_at(6), suble_qt::colours::Get("Subtitle/Syntax/Normal"));
		// switched off, the text is painted no more
		suble_qt::SyntaxHighlighter::SetEnabled(false);
		auto restore = qScopeGuard([] { suble_qt::SyntaxHighlighter::SetEnabled(true); });
		box.ReloadStyle();
		QVERIFY(box.document()->firstBlock().layout()->formats().isEmpty());
	}

	void editBoxCallTips() {
		suble_qt::EditBox box;
		QVERIFY(!suble_qt::EditBox::CallTipsEnabled());   // off, as in Aegisub
		suble_qt::EditBox::SetCallTipsEnabled(true);
		auto restore = qScopeGuard([] { QSettings().remove("app/call_tips"); });
		// Aegisub shows the arguments of the tag the caret is in (libaegisub calltip_provider)
		box.setPlainText("{\\pos(10,");
		QTextCursor cursor = box.textCursor();
		cursor.setPosition(9);
		box.setTextCursor(cursor);
		box.UpdateCallTip();
		QCOMPARE(box.CallTipText(), QString("\\pos(X,Y)"));
		// outside a tag there is nothing to say
		cursor.setPosition(0);
		box.setTextCursor(cursor);
		box.UpdateCallTip();
		QVERIFY(box.CallTipText().isEmpty());
		// and the option turns it off
		cursor.setPosition(9);
		box.setTextCursor(cursor);
		suble_qt::EditBox::SetCallTipsEnabled(false);
		box.UpdateCallTip();
		QVERIFY(box.CallTipText().isEmpty());
	}

	void gridColumnsFollowAegisub() {
		QTemporaryDir dir;
		MainWindow w;
		auto restore = qScopeGuard([] { QSettings().remove("grid/hidden_columns"); });
		QVERIFY(w.OpenFile(WriteAss(dir)));
		using suble_qt::DocumentModel;
		// Aegisub's columns, without the ones that need timings
		QStringList headers;
		for (int c = 0; c < DocumentModel::ColumnCount; ++c)
			headers << w.grid()->model()->headerData(c, Qt::Horizontal).toString();
		QCOMPARE(headers, (QStringList{"#", "Layer", "Style", "Actor", "Effect", "Left", "Right", "Vert", "Text"}));
		// a column nobody has filled takes no room, as in Aegisub, once there are lines to look at
		QVERIFY(w.grid()->isColumnHidden(DocumentModel::Actor));
		QVERIFY(w.grid()->isColumnHidden(DocumentModel::MarginLeft));
		QVERIFY(!w.grid()->isColumnHidden(DocumentModel::Style));
		QVERIFY(!w.grid()->isColumnHidden(DocumentModel::Text));
		// a script whose lines name an actor shows the column
		const QString with_actor = dir.filePath("actor.ass");
		{
			QFile f(with_actor);
			QVERIFY(f.open(QIODevice::WriteOnly));
			f.write("[Script Info]\nScriptType: v4.00+\nPlayResX: 800\nPlayResY: 600\n\n"
			        "[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, "
			        "BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, "
			        "Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
			        "Style: Default,Arial,40,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,2,2,10,10,10,1\n\n"
			        "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
			        "Dialogue: 0,0:00:00.00,0:00:01.00,Default,Yuki,0,0,0,,Hello\n");
		}
		QVERIFY(w.OpenFile(with_actor));
		QVERIFY(!w.grid()->isColumnHidden(DocumentModel::Actor));
		QCOMPARE(w.grid()->model()->index(0, DocumentModel::Actor).data().toString(), QString("Yuki"));
		// the header menu hides it again and remembers
		QMenu *menu = w.BuildGridHeaderMenu();
		QStringList items;
		for (QAction *a : menu->actions()) items << Plain(a->text());
		QCOMPARE(items, (QStringList{"Layer", "Style", "Actor", "Effect", "Left", "Right", "Vert"}));
		for (QAction *a : menu->actions())
			if (Plain(a->text()) == "Actor") a->trigger();
		delete menu;
		QVERIFY(w.grid()->isColumnHidden(DocumentModel::Actor));
		QVERIFY(QSettings().value("grid/hidden_columns").toStringList()
		        .contains(QString::number(DocumentModel::Actor)));
		// the line numbers get room for the warnings to come
		QVERIFY(w.grid()->columnWidth(DocumentModel::Number) > w.grid()->fontMetrics().height() * 2);
	}

	void gridRightClickMenu() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QMenu *menu = w.BuildGridMenu();
		QStringList items;
		for (QAction *a : menu->actions()) if (!a->isSeparator()) items << Plain(a->text());
		// Aegisub's grid_context without what needs video, audio or time (requirements section 6)
		QCOMPARE(items, (QStringList{"Insert (before)", "Insert (after)", "Duplicate Lines", "Swap Lines",
		                             "Join (concatenate)", "Cut Lines", "Copy Lines", "Paste Lines",
		                             "Paste Lines Over...", "Delete Lines"}));
		// the entries set off the commands of the menu bar
		const int before = w.document().LineCount();
		for (QAction *a : menu->actions())
			if (Plain(a->text()) == "Duplicate Lines") a->trigger();
		QCOMPARE(w.document().LineCount(), before + 1);
		delete menu;
	}

	void emptyScriptShowsNumberStyleAndText() {
		// an empty script shows what it always had: the number, the style and the text
		MainWindow w;
		using suble_qt::DocumentModel;
		QCOMPARE(w.document().LineCount(), 0);
		QStringList shown;
		for (int c = 0; c < DocumentModel::ColumnCount; ++c)
			if (!w.grid()->isColumnHidden(c)) shown << w.grid()->model()->headerData(c, Qt::Horizontal).toString();
		QCOMPARE(shown, (QStringList{"#", "Style", "Text"}));
		// the headings sit over their text, not in the middle of the column
		using suble_qt::DocumentModel;
		auto heading = [&](int column) {
			return w.grid()->model()->headerData(column, Qt::Horizontal, Qt::TextAlignmentRole).toInt();
		};
		QCOMPARE(heading(DocumentModel::Text) & Qt::AlignHorizontal_Mask, int(Qt::AlignLeft));
		QCOMPARE(heading(DocumentModel::Style) & Qt::AlignHorizontal_Mask, int(Qt::AlignLeft));
		QCOMPARE(heading(DocumentModel::Number) & Qt::AlignHorizontal_Mask, int(Qt::AlignHCenter));
	}

	void colourThemesLoadFromFiles() {
		QTemporaryDir home;
		QDir(home.path()).mkpath("themes");
		QFile file(QDir(home.path()).filePath("themes/midnight.json"));
		QVERIFY(file.open(QIODevice::WriteOnly));
		// no raw string here: moc cannot parse one and then builds no metaobject for this class
		file.write("{\"name\": \"Midnight\", \"colours\": {\"Subtitle/Syntax/Tags\": \"#112233\"}}");
		file.close();
		suble_qt::paths::SetUserFolderOverride(home.path());
		suble_qt::colours::ReloadThemes();
		auto restore = qScopeGuard([] {
			QSettings().remove("colour/theme");
			suble_qt::paths::SetUserFolderOverride(QString());
			suble_qt::colours::ReloadThemes();
		});
		// Factory is Aegisub's own set and always first
		QVERIFY(suble_qt::colours::Themes().startsWith("Factory"));
		QVERIFY(suble_qt::colours::Themes().contains("Midnight"));
		suble_qt::colours::SetTheme("Midnight");
		QCOMPARE(suble_qt::colours::CurrentTheme(), QString("Midnight"));
		// the theme says what a colour is, and what it leaves out stays Aegisub's
		QCOMPARE(suble_qt::colours::Get("Subtitle/Syntax/Tags"), QColor(0x11, 0x22, 0x33));
		QCOMPARE(suble_qt::colours::Get("Subtitle/Syntax/Brackets"), QColor(20, 50, 255));
		// a colour of one's own wins until it is reset
		suble_qt::colours::Set("Subtitle/Syntax/Tags", QColor(1, 2, 3));
		QCOMPARE(suble_qt::colours::Get("Subtitle/Syntax/Tags"), QColor(1, 2, 3));
		suble_qt::colours::ResetToTheme();
		QCOMPARE(suble_qt::colours::Get("Subtitle/Syntax/Tags"), QColor(0x11, 0x22, 0x33));
		// and an unknown theme falls back to Factory
		suble_qt::colours::SetTheme("No Such Theme");
		QCOMPARE(suble_qt::colours::CurrentTheme(), QString("Factory"));
		QCOMPARE(suble_qt::colours::Get("Subtitle/Syntax/Tags"), QColor(90, 90, 90));
	}

	void dialogsWearAegisubsIcons() {
		// Aegisub's dialogs that set an icon (SetIcons(GETICONS(...))) wear their toolbar or menu
		// picture
		auto same = [](QWidget const &d, const char *name) {
			return d.windowIcon().cacheKey() == suble_qt::Icon(name).cacheKey() && !d.windowIcon().isNull();
		};
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		suble::Document &doc = w.document();
		QVERIFY(same(suble_qt::AttachmentsDialog(doc), "attach_button"));
		QVERIFY(same(suble_qt::AutosaveDialog(), "open_toolbutton"));
		QVERIFY(same(suble_qt::FontsCollectorDialog(doc, dir.path()), "font_collector_button"));
		QVERIFY(same(suble_qt::ExportDialog("", "UTF-8", suble::ExportFormat::Ass), "export_menu"));
		QVERIFY(same(suble_qt::OptionsDialog(3), "options_button"));
#ifdef SUBLE_HUNSPELL
		QVERIFY(same(suble_qt::SpellcheckDialog(doc), "spellcheck_toolbutton"));
#endif
		QVERIFY(same(suble_qt::StyleManagerDialog(doc, {}), "style_toolbutton"));
		QVERIFY(same(suble_qt::StyleEditorDialog(AssStyle(), {}), "style_toolbutton"));
		QVERIFY(same(suble_qt::PropertiesDialog(doc.Ass()), "properties_toolbutton"));
		QVERIFY(same(suble_qt::SelectLinesDialog(doc), "select_lines_button"));
		QVERIFY(same(suble_qt::StylingAssistantDialog(doc), "styling_toolbutton"));
		QVERIFY(same(suble_qt::TranslationAssistantDialog(doc), "translation_toolbutton"));

		// the others keep the program's icon, as Qt gives it; Aegisub's show none there on Windows,
		// which Qt can only reach by working round its own window icons, so Suble differs here
		QVERIFY(!suble_qt::ColorPickerDialog(agi::Color(255, 255, 255), false).testAttribute(Qt::WA_SetWindowIcon));
	}

	void disabledMenuItemsHaveNoWhiteShadowInTheDarkTheme() {
		// Fusion etches greyed-out text with the palette's Light; Suble's dark palette must have a dark
		// one, or every disabled item in a menu has a white copy behind it
		if (QApplication::style()->name().compare("fusion", Qt::CaseInsensitive) != 0)
			QSKIP("the etched disabled text is Fusion's");
		auto restore = qScopeGuard([] {
			QSettings().remove("interface/theme");
			suble_qt::theme::Apply();
		});
		suble_qt::theme::SetCurrent(suble_qt::theme::Mode::Dark);
		suble_qt::theme::Apply();
		QMenu menu;
		menu.addAction("Paste Lines")->setEnabled(false);
		menu.ensurePolished();
		menu.adjustSize();
		const QImage img = menu.grab().toImage().convertToFormat(QImage::Format_RGB32);
		int bright = 0;
		for (int y = 0; y < img.height(); ++y)
			for (int x = 0; x < img.width(); ++x)
				if (img.pixelColor(x, y).lightness() > 200) ++bright;
		QCOMPARE(bright, 0);
	}

	void thePageSliderTicksAreInTheTextColour() {
		// Qt's Windows 11 style draws a slider's ticks in the palette's text colour; Fusion draws them in
		// a shade darker than the window, which a dark window hides, and in the highlight's outline while
		// the slider has the keyboard's focus. Suble gives Fusion's the text colour; other styles keep
		// their own (Windows Vista's, on Windows Server, draws the system's grey ones).
		if (QApplication::style()->name().compare("fusion", Qt::CaseInsensitive) != 0)
			QSKIP("Suble changes only Fusion's slider ticks");
		auto restore = qScopeGuard([] {
			QSettings().remove("interface/theme");
			suble_qt::theme::Apply();
		});
		for (auto mode : {suble_qt::theme::Mode::Dark, suble_qt::theme::Mode::Light}) {
			suble_qt::theme::SetCurrent(mode);
			suble_qt::theme::Apply();
			QTemporaryDir dir;
			MainWindow w;
			w.resize(1000, 700);
			w.show();
			QVERIFY(QTest::qWaitForWindowExposed(&w));
			QVERIFY(w.OpenFile(WriteAss(dir)));
			QString err;
			QVERIFY2(w.OpenImages(WriteImages(dir, 5, 80, 120), &err), qPrintable(err));
			QSlider *slider = w.seekBar();
			QCOMPARE(slider->tickPosition(), QSlider::TicksBelow);
			for (bool keyboard_focus : {false, true}) {
				if (keyboard_focus) {
					slider->setFocus(Qt::TabFocusReason);
					QCoreApplication::processEvents();
				}
				const QImage img = slider->grab().toImage().convertToFormat(QImage::Format_RGB32);
				QStyleOptionSlider opt;
				opt.initFrom(slider);
				opt.orientation = Qt::Horizontal;
				opt.minimum = slider->minimum();
				opt.maximum = slider->maximum();
				opt.tickPosition = slider->tickPosition();
				const QRect handle = slider->style()->subControlRect(QStyle::CC_Slider, &opt,
				                                                     QStyle::SC_SliderHandle, slider);
				// the ticks are under the handle; the colour nearest the text's among the pixels there
				const QColor text = slider->palette().color(QPalette::Text);
				const qreal dpr = img.devicePixelRatio();
				int nearest = 1000;
				for (int y = int((handle.bottom() + 1) * dpr); y < img.height(); ++y)
					for (int x = 0; x < img.width(); ++x) {
						const QColor c = img.pixelColor(x, y);
						nearest = std::min(nearest, std::abs(c.lightness() - text.lightness()));
					}
				// Fusion's own would be the window's colour, 40% darker, or the highlight's outline
				QVERIFY2(nearest < 80, qPrintable(QString("mode %1, focus %2: no tick near the text colour (%3 off)")
				                                      .arg(int(mode)).arg(keyboard_focus).arg(nearest)));
			}
		}
	}

	void themeModeIsDarkByDefault() {
		auto restore = qScopeGuard([] {
			QSettings().remove("interface/theme");
			suble_qt::theme::Apply();
		});
		QSettings().remove("interface/theme");
		QCOMPARE(suble_qt::theme::Current(), suble_qt::theme::Mode::Dark);
		suble_qt::theme::Apply();
		QVERIFY(QApplication::palette().color(QPalette::Window).lightness() < 128);
		suble_qt::theme::SetCurrent(suble_qt::theme::Mode::Light);
		suble_qt::theme::Apply();
		QCOMPARE(suble_qt::theme::Current(), suble_qt::theme::Mode::Light);
		QVERIFY(QApplication::palette().color(QPalette::Window).lightness() > 128);
		// and the Options window offers both, dark first
		suble_qt::OptionsDialog d(240);
		QCOMPARE(d.themeBox()->count(), 2);
		QCOMPARE(d.themeBox()->itemText(0), QString("Dark"));
		d.SetThemeMode(suble_qt::theme::Mode::Dark);
		QCOMPARE(d.ThemeMode(), suble_qt::theme::Mode::Dark);
	}

	void coloursPageFollowsAegisub() {
		suble_qt::OptionsDialog d(240);
		QStringList pages;
		auto *list = d.findChild<QListWidget *>("optionsPages");
		for (int i = 0; i < list->count(); ++i) pages << list->item(i)->text();
		QCOMPARE(pages, (QStringList{"General", "Screen", "Interface", "Colors", "Backup"}));
		// Aegisub's syntax and grid colours are all there, with its own values
		QCOMPARE(d.Colour("Subtitle/Syntax/Tags"), QColor(90, 90, 90));
		QCOMPARE(d.Colour("Subtitle Grid/Header"), QColor(165, 207, 231));
		QVERIFY(d.colourButton("Subtitle/Syntax/Tags"));
		QVERIFY(d.ColourNames().contains("Subtitle Grid/Active Border"));
		// and the audio ones are not, Suble having no audio
		for (QString const &name : d.ColourNames()) QVERIFY2(!name.contains("Audio"), qPrintable(name));
		d.SetColour("Subtitle/Syntax/Tags", QColor(10, 20, 30));
		QCOMPARE(d.Colour("Subtitle/Syntax/Tags"), QColor(10, 20, 30));
		QVERIFY(d.colourButton("Subtitle/Syntax/Tags")->text().contains("0a141e"));
		QVERIFY(d.HighlightCurrentPage());
	}

	void gridPaintsInAegisubColours() {
		suble_qt::GridDelegate delegate;
		delegate.Reload();
		using suble_qt::DocumentModel;
		auto bg = [&](bool comment, bool page, int column, bool selected) {
			return delegate.ColoursOf(comment, page, column, selected).first;
		};
		QCOMPARE(bg(false, false, DocumentModel::Text, false), QColor(255, 255, 255));   // standard
		QCOMPARE(bg(false, false, DocumentModel::Text, true), QColor(206, 255, 231));    // selection
		QCOMPARE(bg(true, false, DocumentModel::Text, false), QColor(216, 222, 245));    // comment
		QCOMPARE(bg(true, false, DocumentModel::Text, true), QColor(211, 238, 238));     // selected comment
		QCOMPARE(bg(false, true, DocumentModel::Text, false), QColor(255, 253, 234));    // page on the screen
		QCOMPARE(bg(false, false, DocumentModel::Number, false), QColor(196, 236, 201)); // the line numbers
		// the text colours: Aegisub's standard and selection foregrounds
		QCOMPARE(delegate.ColoursOf(false, false, DocumentModel::Text, false).second, QColor(0, 0, 0));
		// with the highlight off, a line of the page on the screen looks like any other
		suble_qt::GridDelegate::SetHighlightsCurrentPage(false);
		auto restore = qScopeGuard([] { suble_qt::GridDelegate::SetHighlightsCurrentPage(true); });
		QCOMPARE(bg(false, true, DocumentModel::Text, false), QColor(255, 255, 255));
	}

	void dictionaryPathOption() {
		// Aegisub keeps "Path/Dictionary" on the Interface page, beside the edit box options
		suble_qt::OptionsDialog d(240);
		QCOMPARE(d.DictionaryPath(), QString("?user/dictionaries"));
		QVERIFY(d.dictionaryPathBrowse());
		d.SetDictionaryPath("/tmp/words");
		QCOMPARE(d.DictionaryPath(), QString("/tmp/words"));
		// the folder the option names is where the person's own dictionaries are looked for
		QTemporaryDir own;
		QSettings().setValue("path/dictionary", own.path());
		auto restore = qScopeGuard([] { QSettings().remove("path/dictionary"); });
		// the path comes back in the platform's own spelling, so both sides are read the same way
		auto as_path = [](agi::fs::path const &path) {
			return QDir::fromNativeSeparators(QString::fromStdString(path.string()));
		};
		QCOMPARE(as_path(suble_qt::paths::UserDictionaryFolder()), QDir::fromNativeSeparators(own.path()));
		QVERIFY(!suble_qt::paths::DictionaryFolders().empty());
		QCOMPARE(as_path(suble_qt::paths::DictionaryFolders().front()), QDir::fromNativeSeparators(own.path()));
	}

	void backupPageOptions() {
		suble_qt::OptionsDialog d(240);
		// Aegisub's Backup page: Automatic Save and Automatic Backup
		QVERIFY(d.autosaveEnableBox()->isChecked());
		QCOMPARE(d.AutosaveSeconds(), 60);              // App/Auto/Save Every Seconds
		QCOMPARE(d.autosaveBox()->minimum(), 1);
		QCOMPARE(d.AutosavePath(), QString("?user/autosave"));
		QVERIFY(!d.AutosaveEveryChange());
		QVERIFY(d.BackupOnOpen());
		QCOMPARE(d.BackupPath(), QString("?user/autoback"));
		// the interval and the path follow the Enable box; "after every change" does not, as in Aegisub
		QVERIFY(d.autosaveBox()->isEnabled());
		QVERIFY(d.autosavePathEdit()->isEnabled());
		d.autosaveEnableBox()->setChecked(false);
		QVERIFY(!d.autosaveBox()->isEnabled());
		QVERIFY(!d.autosavePathEdit()->isEnabled());
		QVERIFY(!d.autosavePathBrowse()->isEnabled());
		QVERIFY(d.autosaveEveryChangeBox()->isEnabled());
		QCOMPARE(d.AutosaveSeconds(), 0);               // off, as the old single setting expressed it
		d.SetAutosaveSeconds(120);
		QVERIFY(d.autosaveEnableBox()->isChecked());
		QCOMPARE(d.AutosaveSeconds(), 120);
		d.SetAutosaveSeconds(0);
		QVERIFY(!d.autosaveEnableBox()->isChecked());
		// the backup path follows its own Enable box
		d.backupEnableBox()->setChecked(false);
		QVERIFY(!d.backupPathEdit()->isEnabled());
		d.SetBackupPath("/tmp/backups");
		QCOMPARE(d.BackupPath(), QString("/tmp/backups"));
	}

	void showToolbarOption() {
		MainWindow w;
		auto restore = qScopeGuard([] { QSettings().remove("app/show_toolbar"); });
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(!w.mainToolBar()->isHidden());
		w.SetShowToolbar(false);
		QVERIFY(w.mainToolBar()->isHidden());
		w.SetShowToolbar(true);
		QVERIFY(!w.mainToolBar()->isHidden());
	}

	void undoLevelsOption() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		// Aegisub keeps max(Limits/Undo Levels, 2) states, the state the file opened in among them
		w.document().SetUndoLevels(3);
		QCOMPARE(w.document().UndoLevels(), size_t(3));
		for (int i = 0; i < 8; ++i) {
			w.document().SetLineText(0, QString("line %1").arg(i).toStdString(), QString("step%1").arg(i).toStdString());
		}
		int steps = 0;
		while (w.document().CanUndo()) {
			w.document().Undo();
			++steps;
		}
		QCOMPARE(steps, 2);   // three states: two undo steps
		w.document().SetUndoLevels(1);
		QCOMPARE(w.document().UndoLevels(), size_t(2));   // never below two
	}

	void recentListLimitOption() {
		QTemporaryDir dir;
		QSettings().remove("mru/subtitle");
		QSettings().setValue("limits/mru", 2);
		auto restore = qScopeGuard([] {
			QSettings().remove("limits/mru");
			QSettings().remove("mru/subtitle");
		});
		QCOMPARE(MainWindow::MruLimit(), 2);
		for (int i = 0; i < 4; ++i) MainWindow::RecentAdd("Subtitle", dir.filePath(QString("f%1.suble").arg(i)));
		QCOMPARE(MainWindow::RecentFiles("Subtitle").size(), 2);
		// newest first, as in Aegisub's MRU
		QVERIFY(MainWindow::RecentFiles("Subtitle").first().endsWith("f3.suble"));
	}

	void loadLinkedImagesOption() {
		QTemporaryDir dir;
		auto restore = qScopeGuard([] { QSettings().remove("app/load_linked_files"); });
		// a project with linked (not embedded) images
		QString project;
		{
			MainWindow maker;
			QVERIFY(maker.OpenFile(WriteAss(dir)));
			QVERIFY(maker.SetImageMode(true, dir.path()));
			QVERIFY(maker.OpenImages(WriteImages(dir, 2, 100, 140)));
			project = dir.filePath("linked.suble");
			QVERIFY(maker.SaveFile(project));
		}
		// Always (the Suble default): the images are read
		QSettings().setValue("app/load_linked_files", 1);
		{
			MainWindow w;
			QVERIFY(w.OpenFile(project));
			QVERIFY(w.LoadsLinkedImages());
			QCOMPARE(w.screen()->PageCount(), size_t(2));
			QVERIFY(!w.screen()->RenderPage(0, true).isNull());
		}
		// Never: the pages are there, the images are not read
		QSettings().setValue("app/load_linked_files", 0);
		{
			MainWindow w;
			QVERIFY(w.OpenFile(project));
			QVERIFY(!w.LoadsLinkedImages());
			QCOMPARE(w.screen()->PageCount(), size_t(2));
			// and they are not reported as missing, because nobody looked for them
			QVERIFY(!w.statusBar()->currentMessage().contains("not found"));
			w.SetLoadsLinkedImages(true);   // reading them later shows them
			QVERIFY(w.LoadsLinkedImages());
		}
		// Ask: the answer decides
		QSettings().setValue("app/load_linked_files", 2);
		{
			MainWindow w;
			int asked = 0;
			w.ask_load_linked = [&](int count) { asked = count; return false; };
			QVERIFY(w.OpenFile(project));
			QCOMPARE(asked, 2);
			QVERIFY(!w.LoadsLinkedImages());
		}
	}

	void backupOnOpenOption() {
		QTemporaryDir dir;
		QTemporaryDir backups;
		QString project;
		{
			MainWindow maker;
			QVERIFY(maker.OpenFile(WriteAss(dir)));
			project = dir.filePath("work.suble");
			QVERIFY(maker.SaveFile(project));
		}
		QSettings().setValue("autosave/backup", true);
		QSettings().setValue("path/backup", backups.path());
		auto restore = qScopeGuard([] {
			QSettings().setValue("autosave/backup", false);   // off again for the other tests
			QSettings().remove("path/backup");
		});
		MainWindow w;
		QVERIFY(w.OpenFile(project));
		// Aegisub copies the file as it was to <name>.ORIGINAL.<ext> in the backup folder
		const QString copy = QDir(backups.path()).filePath("work.ORIGINAL.suble");
		QVERIFY2(QFileInfo::exists(copy), qPrintable(copy));
		QCOMPARE(QFileInfo(copy).size(), QFileInfo(project).size());
		// off: nothing is copied
		QFile::remove(copy);
		QSettings().setValue("autosave/backup", false);
		MainWindow other;
		QVERIFY(other.OpenFile(project));
		QVERIFY(!QFileInfo::exists(copy));
	}

	void pageSliderTicksOption() {
		QTemporaryDir dir;
		MainWindow w;
		auto restore = qScopeGuard([] { QSettings().remove("screen/slider_show_pages"); });
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 3, 200, 300)));
		// Aegisub marks the keyframes on the video slider; here every page gets a tick
		QCOMPARE(w.seekBar()->tickPosition(), QSlider::TicksBelow);
		QCOMPARE(w.seekBar()->tickInterval(), 1);
		w.SetShowPagesInSlider(false);
		QCOMPARE(w.seekBar()->tickPosition(), QSlider::NoTicks);
		w.SetShowPagesInSlider(true);
		QCOMPARE(w.seekBar()->tickPosition(), QSlider::TicksBelow);
	}

	void visualToolsAutohideOption() {
		MainWindow w;
		auto restore = qScopeGuard([] { QSettings().remove("tool/visual_autohide"); });
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(!w.visualToolsBar()->isHidden());
		w.SetVisualToolsAutohide(true);
		QVERIFY(w.VisualToolsAutohide());
		QVERIFY(w.visualToolsBar()->isHidden());
		// they come back while the mouse is over the screen, and go away again when it leaves
		QEnterEvent enter(QPointF(1, 1), QPointF(1, 1), QPointF(1, 1));
		QApplication::sendEvent(w.screen()->viewport(), &enter);
		QVERIFY(!w.visualToolsBar()->isHidden());
		QEvent leave(QEvent::Leave);
		QApplication::sendEvent(w.screen()->viewport(), &leave);
		QVERIFY(w.visualToolsBar()->isHidden());
		w.SetVisualToolsAutohide(false);
		QVERIFY(!w.visualToolsBar()->isHidden());
	}

	void screenSnapshots() {
		QTemporaryDir dir;
		QTemporaryDir shots;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 120, 160)));

		// Aegisub's video_context menu, without Copy coordinates to Clipboard, with the two bubble
		// entries the owner's list puts first (requirements section 6)
		QMenu *menu = w.BuildScreenMenu();
		QStringList items;
		for (QAction *a : menu->actions()) if (!a->isSeparator()) items << Plain(a->text());
		QCOMPARE(items, (QStringList{"Add bubble", "Add text for bubble", "Fit text to bubble",
		                             "Save PNG snapshot", "Copy image to Clipboard",
		                             "Save PNG snapshot (no subtitles)", "Copy image to Clipboard (no subtitles)",
		                             "Save PNG snapshot (only subtitles)", "Copy image to Clipboard (only subtitles)",
		                             "Reset Screen Pan"}));
		delete menu;
		QVERIFY(w.actionByName("screen/frame/save")->isEnabled());

		QSettings().setValue("path/screenshot", shots.path());
		auto restore = qScopeGuard([] { QSettings().remove("path/screenshot"); });
		const QString saved = w.SaveSnapshot();
		QVERIFY(!saved.isEmpty());
		QVERIFY(QFileInfo::exists(saved));
		// Aegisub names it <page>_<counter>_<number>.png, counting from 1 in each run
		QVERIFY2(QFileInfo(saved).fileName().contains("_001_0."), qPrintable(saved));
		QCOMPARE(QImage(saved).size(), QSize(120, 160));
		const QString second = w.SaveSnapshot(true);
		QVERIFY2(QFileInfo(second).fileName().contains("_002_0."), qPrintable(second));

		// only the subtitles: a transparent picture of the page's size
		const QString subs = w.SaveSnapshot(false, true);
		QImage only(subs);
		QCOMPARE(only.size(), QSize(120, 160));
		QVERIFY(only.hasAlphaChannel());
		QCOMPARE(qAlpha(only.pixel(0, 0)), 0);

		QVERIFY(w.CopyImageToClipboard());
		QCOMPARE(QGuiApplication::clipboard()->image().size(), QSize(120, 160));
	}

	void softLineBreakOption() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		suble_qt::OptionsDialog d(240, true);
		QVERIFY(d.softBreakBox()->isChecked());
		QCOMPARE(d.SoftLineBreak(), true);
		w.editBox()->moveCursor(QTextCursor::End);
		QTest::keyClick(w.editBox(), Qt::Key_Return, Qt::ShiftModifier);
		QVERIFY(w.editBox()->toPlainText().endsWith("\\N"));
		w.SetSoftLineBreak(true);
		QTest::keyClick(w.editBox(), Qt::Key_Return, Qt::ShiftModifier);
		QVERIFY(w.editBox()->toPlainText().endsWith("\\N\\n"));
		w.SetSoftLineBreak(false);
	}

	void exportDialogAndFile() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.actionByName("tool/export")->isEnabled());

		// The dialog: format, filters, encoding as in Aegisub's Export dialog
		suble_qt::ExportDialog d("Fix Styles", "", suble::ExportFormat::Ass);
		QCOMPARE(d.windowTitle(), QString("Export"));
		QCOMPARE(d.formatBox()->count(), 2);
		QCOMPARE(d.encodingBox()->currentText(), QString("Unicode (UTF-8)"));
		QCOMPARE(d.filterList()->count(), 2);
		QCOMPARE(d.filterList()->item(0)->text(), QString("Clean Tags"));
		QCOMPARE(d.filterList()->item(1)->text(), QString("Fix Styles"));
		QCOMPARE(d.SelectedFiltersText(), std::string("Fix Styles"));
		d.selectNoneButton()->click();
		QCOMPARE(d.SelectedFiltersText(), std::string());
		d.selectAllButton()->click();
		QCOMPARE(d.SelectedFiltersText(), std::string("Fix Styles"));   // Clean Tags is not available yet
		d.filterList()->setCurrentRow(1);
		QVERIFY(d.descriptionBox()->toPlainText().contains("Fixes styles"));
		d.moveUpButton()->click();
		QCOMPARE(d.filterList()->item(0)->text(), QString("Fix Styles"));
		QVERIFY(d.filterList()->isEnabled());
		d.formatBox()->setCurrentIndex(1);
		QVERIFY(!d.filterList()->isEnabled());
		QVERIFY(d.encodingBox()->isEnabled());
		QVERIFY(d.Format() == suble::ExportFormat::Txt);
		d.formatBox()->setCurrentIndex(0);
		d.encodingBox()->setCurrentText("Unicode (UTF-16LE)");
		QCOMPARE(d.Encoding(), std::string("Unicode (UTF-16LE)"));

		// The files: same bytes as the core functions
		std::string bytes, err;
		QString path = dir.filePath("out.ass"), qerr;
		QVERIFY2(w.ExportFile(path, suble::ExportFormat::Ass, {}, "Unicode (UTF-8)", &qerr), qPrintable(qerr));
		QVERIFY(suble::ExportBytes(w.document(), suble::ExportFormat::Ass, {}, "Unicode (UTF-8)", bytes, err));
		QFile f(path);
		QVERIFY(f.open(QIODevice::ReadOnly));
		QCOMPARE(f.readAll(), QByteArray::fromStdString(bytes));
		f.close();

		QString txt = dir.filePath("out.txt");
		QVERIFY2(w.ExportFile(txt, suble::ExportFormat::Txt, {}, "Unicode (UTF-8)", &qerr), qPrintable(qerr));
		QVERIFY(suble::ExportBytes(w.document(), suble::ExportFormat::Txt, {}, "Unicode (UTF-8)", bytes, err));
		QFile g(txt);
		QVERIFY(g.open(QIODevice::ReadOnly));
		QCOMPARE(g.readAll(), QByteArray::fromStdString(bytes));
		QVERIFY(!w.document().IsModified());
	}

	void widestImageFitsTheScreenAutomatically() {
		QSettings().setValue("screen/fit_widest", true);
		auto restore = qScopeGuard([] { QSettings().setValue("screen/fit_widest", false); });
		suble_qt::OptionsDialog od(240);
		QVERIFY(od.fitWidestBox()->isChecked());   // on by default
		QCOMPARE(od.fitWidestBox()->text(), QString("Aligning the widest image to the screen automatically"));
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1500, 900);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 1600, 300)));
		QApplication::processEvents();
		auto fits = [&] {
			return qAbs(w.screen()->PageRect(0).width() - w.screen()->viewport()->width()) <= 2;
		};
		QVERIFY2(fits(), qPrintable(QString("page %1 viewport %2").arg(w.screen()->PageRect(0).width()).arg(w.screen()->viewport()->width())));
		// A zoom that is asked for is not pulled back to the pane: the pane takes what room there is
		// and the picture keeps the zoom, part of it out of view, as it is in Aegisub once the pane
		// has all the room there is.
		w.actionByName("screen/zoom/100")->trigger();
		QApplication::processEvents();
		QCOMPARE(w.screen()->Scale(), 1.0);
		QCOMPARE(w.screen()->PageRect(0).width(), 1600);
		QVERIFY(!fits());
		// and coming back down to a zoom the pane can hold fits the widest page to it again
		w.actionByName("screen/zoom/50")->trigger();
		QApplication::processEvents();
		QVERIFY(fits());
		// a manual zoom pauses it until Reset Screen Pan
		w.screen()->on_zoom_wheel(2, QPoint(10, 10));
		QApplication::processEvents();
		QVERIFY(!fits());
		w.actionByName("screen/reset_pan")->trigger();
		QApplication::processEvents();
		QVERIFY(fits());
	}

	void zoomDropDownWheelStepsFromTheRealZoom() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1500, 900);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 400, 400)));
		w.zoomBox()->setEditText("35.5%");   // a zoom that is not on the 12.5% grid, no item selected
		QTest::keyClick(w.zoomBox()->lineEdit(), Qt::Key_Return);
		QApplication::processEvents();
		QCOMPARE(w.zoomBox()->currentIndex(), -1);
		auto wheel = [&](int dy) {
			QWheelEvent e(QPointF(5, 5), w.zoomBox()->mapToGlobal(QPointF(5, 5)), QPoint(), QPoint(0, dy),
			              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
			QApplication::sendEvent(w.zoomBox(), &e);
			QApplication::processEvents();
		};
		// The zoom follows the wheel, as Aegisub's does over the picture (SCALE_VIDEO), and as Suble's
		// does over the screen: up is larger, down is smaller.
		wheel(120);    // up: the next larger value
		QCOMPARE(w.zoomBox()->currentText(), QString("37.5%"));
		wheel(-120);   // down: the next smaller value
		QCOMPARE(w.zoomBox()->currentText(), QString("25%"));
		wheel(-120);
		QCOMPARE(w.zoomBox()->currentText(), QString("12.5%"));
		wheel(120);
		QCOMPARE(w.zoomBox()->currentText(), QString("25%"));
	}

	void startsAtDefaultZoomAndSetZoomShowsIt() {
		QSettings().setValue("screen/fit_widest", true);
		auto restore = qScopeGuard([] { QSettings().setValue("screen/fit_widest", false); });
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1500, 900);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QCOMPARE(w.zoomBox()->currentText(), QString("50%"));   // the Default Zoom option, before any image
		QVERIFY(w.actionByName("screen/zoom/50")->isChecked());
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 3000, 400)));   // wider than the pane
		QApplication::processEvents();
		// the window zoom stays 50% (the images are fitted by the content zoom, not by changing the drop-down)
		QCOMPARE(w.zoomBox()->currentText(), QString("50%"));
		w.actionByName("screen/zoom/100")->trigger();
		QApplication::processEvents();
		QVERIFY(w.actionByName("screen/zoom/100")->isChecked());
		QVERIFY(!w.actionByName("screen/zoom/50")->isChecked());
		w.zoomBox()->setEditText("62.5%");
		QTest::keyClick(w.zoomBox()->lineEdit(), Qt::Key_Return);
		QApplication::processEvents();
		QVERIFY(!w.actionByName("screen/zoom/50")->isChecked());
		QVERIFY(!w.actionByName("screen/zoom/100")->isChecked());
		QVERIFY(!w.actionByName("screen/zoom/200")->isChecked());
	}

	void emptyScreenStartsAtTheConfiguredSize() {
		QSettings().setValue("screen/width", 320);
		QSettings().setValue("screen/height", 200);
		auto restore = qScopeGuard([] {
			QSettings().remove("screen/width");
			QSettings().remove("screen/height");
		});
		MainWindow w;
		w.resize(1900, 1000);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QApplication::processEvents();
		QApplication::processEvents();
		// 50% default zoom: the options' size, before any image is added
		// the picture area (viewport) is exactly the configured size
		QVERIFY2(qAbs(w.screen()->viewport()->width() - 320) <= 1, qPrintable(QString::number(w.screen()->viewport()->width())));
		QVERIFY2(qAbs(w.screen()->viewport()->height() - 200) <= 1, qPrintable(QString::number(w.screen()->viewport()->height())));
		const QSize started = w.screen()->viewport()->size();
		// the window gets its real size only after it is shown (Windows): the pane keeps the configured size
		w.resize(1500, 900);
		QApplication::processEvents();
		QApplication::processEvents();
		QVERIFY2(qAbs(w.screen()->viewport()->width() - 320) <= 1 && qAbs(w.screen()->viewport()->height() - 200) <= 1,
		         qPrintable(QString("%1x%2 after resize").arg(w.screen()->viewport()->width()).arg(w.screen()->viewport()->height())));
		// Reset Screen Pan gives the same size as the start
		w.actionByName("screen/reset_pan")->trigger();
		QApplication::processEvents();
		const QSize reset = w.screen()->viewport()->size();
		QVERIFY2(qAbs(reset.width() - started.width()) <= 1 && qAbs(reset.height() - started.height()) <= 1,
		         qPrintable(QString("%1x%2 vs %3x%4").arg(started.width()).arg(started.height())
		                    .arg(reset.width()).arg(reset.height())));
	}

	void lineActionsFollowAegisub() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		auto act = [&](const char *n) { return w.actionByName(n); };
		// validators: copy/cut/duplicate need a selection, join two, swap exactly two
		w.document().SetSelection({0}, 0);
		QApplication::processEvents();
		QVERIFY(act("edit/line/copy")->isEnabled());
		QVERIFY(act("edit/line/duplicate")->isEnabled());
		QVERIFY(!act("edit/line/join/concatenate")->isEnabled());
		QVERIFY(!act("grid/swap")->isEnabled());
		w.document().SetSelection({0, 1}, 0);
		QApplication::processEvents();
		QVERIFY(act("edit/line/join/concatenate")->isEnabled());
		QVERIFY(act("grid/swap")->isEnabled());
		// Aegisub default hotkeys
		QCOMPARE(act("edit/line/copy")->shortcut(), QKeySequence(QKeySequence::Copy));
		QCOMPARE(act("edit/line/paste/over")->shortcut(), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_V));
		QCOMPARE(act("edit/line/delete")->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_Delete));

		// copy -> clipboard text is the ASS lines; paste inserts them before the active line
		w.grid()->setFocus();
		w.document().SetSelection({1}, 1);
		act("edit/line/copy")->trigger();
		QCOMPARE(QGuiApplication::clipboard()->text(), QString::fromStdString(w.document().Line(1)->GetEntryData()));
		w.document().SetSelection({0}, 0);
		act("edit/line/paste")->trigger();
		QCOMPARE(w.document().LineCount(), 3);
		QCOMPARE(w.document().Line(0)->Text.get(), std::string("World"));
		// cut removes and copies
		w.document().SetSelection({0}, 0);
		act("edit/line/cut")->trigger();
		QCOMPARE(w.document().LineCount(), 2);
		QVERIFY(QGuiApplication::clipboard()->text().contains("World"));
		// duplicate, join, swap
		w.document().SetSelection({0}, 0);
		act("edit/line/duplicate")->trigger();
		QCOMPARE(w.document().LineCount(), 3);
		w.document().SetSelection({0, 1}, 0);
		act("edit/line/join/concatenate")->trigger();
		QCOMPARE(w.document().LineCount(), 2);
		QCOMPARE(w.document().Line(0)->Text.get(), std::string("Hello Hello"));
		w.document().SetSelection({0, 1}, 0);
		act("grid/swap")->trigger();
		QCOMPARE(w.document().Line(1)->Text.get(), std::string("Hello Hello"));

		// pasting ASS lines into the edit box pastes lines (Aegisub try_paste_lines); other text is typed
		QGuiApplication::clipboard()->setText(QString::fromStdString(w.document().Line(0)->GetEntryData()));
		w.document().SetSelection({0}, 0);
		w.editBox()->setFocus();
		w.editBox()->paste();
		QCOMPARE(w.document().LineCount(), 3);
		QGuiApplication::clipboard()->setText("plain");
		w.document().SetSelection({0}, 0);
		w.editBox()->selectAll();
		w.editBox()->paste();
		QCOMPARE(w.document().LineCount(), 3);
		QCOMPARE(w.editBox()->toPlainText(), QString("plain"));
	}

	void pasteOverDialogMatchesAegisub() {
		auto d0 = suble_qt::PasteOverDialog::Defaults();
		QVERIFY(d0[suble::kText] && !d0[suble::kEffect] && !d0[suble::kPage]);   // the stored default list: only the last entry
		suble_qt::PasteOverDialog d(d0);
		QCOMPARE(d.windowTitle(), QString("Select Fields to Paste Over"));
		QCOMPARE(d.list()->count(), 10);
		QCOMPARE(d.list()->item(2)->text(), QString("Page number"));
		d.findChild<QPushButton *>("pasteOverPage")->click();
		auto f = d.Fields();
		QVERIFY(f[suble::kPage] && !f[suble::kText] && !f[suble::kEffect]);
		d.findChild<QPushButton *>("pasteOverText")->click();
		f = d.Fields();
		QVERIFY(f[suble::kText] && !f[suble::kPage]);
		d.findChild<QPushButton *>("pasteOverAll")->click();
		f = d.Fields();
		QVERIFY(f[suble::kComment] && f[suble::kMarginV]);
		d.findChild<QPushButton *>("pasteOverNone")->click();
		f = d.Fields();
		QVERIFY(!f[suble::kComment] && !f[suble::kText]);
	}

	void recentMenusFollowAegisub() {
		QSettings().remove("mru");
		QTemporaryDir dir;
		MainWindow w;
		QMenu *menu = w.findChild<QMenu *>("recent/subtitle");
		QVERIFY(menu);
		QCOMPARE(menu->actions().size(), 1);          // "Empty", disabled
		QCOMPARE(menu->actions()[0]->text(), QString("Empty"));
		QVERIFY(!menu->actions()[0]->isEnabled());
		// every opened or saved file goes to the top, once
		QString a = WriteAss(dir);
		QVERIFY(w.OpenFile(a));
		QString b = dir.filePath("two.suble");
		QVERIFY(w.SaveFile(b));
		QVERIFY(w.OpenFile(a));
		w.RefreshRecentMenus();
		QCOMPARE(menu->actions().size(), 2);
		QCOMPARE(menu->actions()[0]->text(), QString("&1 in.ass"));   // filename only, "&1" like Aegisub
		QCOMPARE(menu->actions()[1]->text(), QString("&2 two.suble"));
		QCOMPARE(MainWindow::RecentFiles("Subtitle").size(), 2);
		// at most 16 entries; the 10th and later have no mnemonic
		for (int i = 0; i < 20; ++i) MainWindow::RecentAdd("Subtitle", dir.filePath(QString("f%1.ass").arg(i)));
		w.RefreshRecentMenus();
		QCOMPARE(menu->actions().size(), 16);
		QCOMPARE(menu->actions()[0]->text(), QString("&1 f19.ass"));
		QCOMPARE(menu->actions()[9]->text(), QString("10 f10.ass"));
		MainWindow::RecentRemove("Subtitle", dir.filePath("f19.ass"));
		QCOMPARE(MainWindow::RecentFiles("Subtitle").size(), 15);
		// choosing an entry opens that file (nothing unsaved here, so no question)
		MainWindow::RecentAdd("Subtitle", b);
		w.RefreshRecentMenus();
		QVERIFY(w.OpenFile(a));
		w.RefreshRecentMenus();
		QVERIFY(w.actionByName("recent/subtitle/1"));
		w.actionByName("recent/subtitle/1")->trigger();   // a is on top now, b second
		QCOMPARE(w.filePath(), b);
		// images: Screen > Recent lists the added image files
		QMenu *images = w.findChild<QMenu *>("recent/images");
		QVERIFY(images);
		QStringList files = WriteImages(dir, 2, 50, 50);
		QVERIFY(w.OpenImages(files));
		w.RefreshRecentMenus();
		QCOMPARE(images->actions().size(), 2);
		QVERIFY(images->actions()[0]->text().startsWith("&1 "));
	}

	void styleEditorDialog() {
		AssStyle style;
		style.name = "Narrator";
		style.font = "Arial";
		style.fontsize = 36;
		style.bold = true;
		style.alignment = 8;
		style.borderstyle = 3;
		style.outline_w = 3;
		style.Margin = {{5, 6, 7}};
		suble_qt::StyleEditorDialog d(style, QStringList{"Arial", "Verdana"});
		QCOMPARE(d.windowTitle().startsWith("Style Editor"), true);
		QCOMPARE(d.nameEdit()->text(), QString("Narrator"));
		QVERIFY(d.bold()->isChecked());
		QVERIFY(!d.italic()->isChecked());
		QCOMPARE(d.margin(0)->value(), 5);
		QCOMPARE(d.margin(2)->value(), 7);
		AssStyle back = d.Style();
		QCOMPARE(QString::fromStdString(back.name), QString("Narrator"));
		QCOMPARE(back.alignment, 8);
		QCOMPARE(back.borderstyle, 3);
		QCOMPARE(back.fontsize, 36.0);
		QVERIFY(back.bold);
		// Aegisub's control order: numpad 7 8 9 / 4 5 6 / 1 2 3 on a 3x3 grid
		for (int n = 1; n <= 9; ++n)
			QCOMPARE(suble_qt::StyleEditorDialog::ControlToAlign(suble_qt::StyleEditorDialog::AlignToControl(n)), n);
		QCOMPARE(suble_qt::StyleEditorDialog::AlignToControl(7), 0);
		QCOMPARE(suble_qt::StyleEditorDialog::AlignToControl(3), 8);
		QCOMPARE(suble_qt::StyleEditorDialog::BorderStyleToControl(1), 0);
		QCOMPARE(suble_qt::StyleEditorDialog::ControlToBorderStyle(suble_qt::StyleEditorDialog::BorderStyleToControl(3)), 3);
		// edit and apply: the dialog stays open on Apply, a refusal keeps it open on OK too
		d.nameEdit()->setText("Shout");
		d.fontSize()->setValue(50);
		d.italic()->setChecked(true);
		d.colorButton(0)->pick = [](agi::Color &c) { c = agi::Color(10, 20, 30, 40); return true; };
		d.colorButton(0)->click();
		int applied = 0;
		bool accept = false;
		d.on_apply = [&](AssStyle const &edited) { ++applied; return accept && edited.name == "Shout"; };
		d.applyButton()->click();
		QCOMPARE(applied, 1);
		d.okButton()->click();
		QCOMPARE(applied, 2);
		QVERIFY(d.isVisible() == false);
		QCOMPARE(d.result(), 0);   // refused: not accepted
		accept = true;
		d.okButton()->click();
		QCOMPARE(d.result(), static_cast<int>(QDialog::Accepted));
		AssStyle edited = d.Style();
		QCOMPARE(QString::fromStdString(edited.name), QString("Shout"));
		QCOMPARE(edited.fontsize, 50.0);
		QVERIFY(edited.italic);
		QCOMPARE(int(edited.primary.r), 10);
		QCOMPARE(int(edited.primary.a), 40);
		// the preview is drawn by libass, not blank
		d.preview()->resize(300, 120);
		d.preview()->SetBackground(QColor(125, 153, 176));
		QImage img = d.preview()->Render();
		QVERIFY(!img.isNull());
		// in device pixels: 300x120 at 100%, 450x180 at 150%
		const qreal dpr = d.preview()->devicePixelRatioF();
		QCOMPARE(img.size(), QSize(int(std::lround(300 * dpr)), int(std::lround(120 * dpr))));
		QCOMPARE(img.pixelColor(0, 0), QColor(125, 153, 176));   // the background colour (text needs fonts, so it is not checked)
	}

	void stylesManagerFollowsAegisub() {
		QTemporaryDir dir, store;
		suble_qt::StyleManagerDialog::SetUserDir(store.path());
		auto restore_user_dir = qScopeGuard([] { suble_qt::StyleManagerDialog::SetUserDir(QString()); });
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.actionByName("tool/style/manager")->isEnabled());
		suble::Document &doc = w.document();
		auto names = [&] {
			QStringList l;
			for (QString const &line : QString::fromStdString(doc.ScriptText()).split('\n'))
				if (line.startsWith("Style: ")) l << line.mid(7).section(',', 0, 0);
			return l;
		};
		auto items = [](QListWidget *list) {
			QStringList l;
			for (int i = 0; i < list->count(); ++i) l << list->item(i)->text();
			return l;
		};
		suble_qt::StyleManagerDialog m(doc, QStringList{"Arial"});
		bool yes = true;
		m.confirm = [&](QString const &, QString const &) { return yes; };
		m.ask_rename = [&](QString const &, QString const &) { return static_cast<int>(QMessageBox::No); };
		m.warn = [](QString const &, QString const &) {};
		QCOMPARE(m.windowTitle(), QString("Styles Manager"));
		// a first start creates the Default catalog with one default style
		QCOMPARE(m.catalogBox()->count(), 1);
		QCOMPARE(m.catalogBox()->currentText(), QString("Default"));
		QCOMPARE(items(m.storageList()).size(), 1);
		QVERIFY(!m.button("catalog.delete")->isEnabled());
		QCOMPARE(items(m.currentList()), names());
		// buttons follow the selection
		m.currentList()->clearSelection();
		QVERIFY(!m.button("current.edit")->isEnabled());
		QVERIFY(!m.button("current.delete")->isEnabled());
		m.currentList()->item(0)->setSelected(true);
		QVERIFY(m.button("current.edit")->isEnabled());
		QVERIFY(m.button("current.move")->isEnabled());
		// new style through the editor, and the name conflict
		auto edit_with = [&](std::function<void(AssStyle &)> change) {
			m.run_editor = [change](AssStyle const &initial, std::function<bool(AssStyle const &)> apply) {
				AssStyle s = initial;
				change(s);
				apply(s);
			};
		};
		edit_with([](AssStyle &s) { s.name = "Shout"; });
		const int before = names().size();
		m.CurrentNew();
		QCOMPARE(names().size(), before + 1);
		QVERIFY(names().contains("Shout"));
		QCOMPARE(QString::fromStdString(doc.UndoDescription()), QString("style change"));
		QCOMPARE(items(m.currentList()), names());
		edit_with([](AssStyle &s) { s.name = "shout"; });
		m.CurrentNew();   // same name: refused
		QCOMPARE(names().size(), before + 1);
		// copy gets a unique name: "Shout - Copy", then "Shout - Copy (2)"
		edit_with([](AssStyle &) {});
		m.currentList()->clearSelection();
		m.currentList()->findItems("Shout", Qt::MatchExactly).first()->setSelected(true);
		m.CurrentCopy();
		QVERIFY(names().contains("Shout - Copy"));
		m.currentList()->clearSelection();
		m.currentList()->findItems("Shout", Qt::MatchExactly).first()->setSelected(true);
		m.CurrentCopy();
		QVERIFY(names().contains("Shout - Copy (2)"));
		// copy to storage, overwrite question, copy back
		m.currentList()->clearSelection();
		m.currentList()->findItems("Shout", Qt::MatchExactly).first()->setSelected(true);
		m.CopyToStorage();
		QVERIFY(items(m.storageList()).contains("Shout"));
		const int stored = m.storageList()->count();
		yes = false;
		m.CopyToStorage();   // collision, declined
		QCOMPARE(m.storageList()->count(), stored);
		yes = true;
		m.storageList()->clearSelection();
		m.storageList()->findItems("Shout", Qt::MatchExactly).first()->setSelected(true);
		m.CopyToCurrent();   // collision, accepted: overwritten, no new style
		QCOMPARE(QString::fromStdString(doc.UndoDescription()), QString("style copy"));
		QCOMPARE(names().count("Shout"), 1);
		// move: up/top/down/bottom/sort follow Aegisub's enabled states
		m.currentList()->clearSelection();
		m.currentList()->item(0)->setSelected(true);
		QVERIFY(!m.button("current.up")->isEnabled());
		QVERIFY(m.button("current.down")->isEnabled());
		const QString first = names().first();
		m.Move(false, 2);
		QCOMPARE(names().at(1), first);
		QCOMPARE(QString::fromStdString(doc.UndoDescription()), QString("style move"));
		m.Move(false, 3);
		QCOMPARE(names().last(), first);
		m.Move(false, 1);
		QCOMPARE(names().first(), first);
		m.Move(false, 4);
		QStringList sorted = names();
		QVERIFY(std::is_sorted(sorted.begin(), sorted.end()));
		// delete asks, one undo step
		m.currentList()->clearSelection();
		m.currentList()->findItems("Shout - Copy", Qt::MatchExactly).first()->setSelected(true);
		yes = false;
		m.CurrentDelete();
		QVERIFY(names().contains("Shout - Copy"));
		yes = true;
		m.CurrentDelete();
		QVERIFY(!names().contains("Shout - Copy"));
		QCOMPARE(QString::fromStdString(doc.UndoDescription()), QString("style delete"));
		// clipboard: copy writes the style lines, paste adds them under unique names
		m.currentList()->clearSelection();
		m.currentList()->findItems("Shout", Qt::MatchExactly).first()->setSelected(true);
		// The clipboard is the desktop's, shared with every other program, and on a desktop in use
		// another one -- Windows' clipboard history, a clipboard manager -- can hold it open for a
		// moment. Qt's write is then refused with no more than a warning and the old text stays, as
		// wxTheClipboard->Open() fails quietly for Aegisub. So the copy is tried again for a while
		// before it counts as failed, and a failure says what the clipboard held instead.
		bool copied = false;
		for (int tries = 0; tries < 20 && !copied; ++tries) {
			m.ClipboardCopy(false);
			copied = QGuiApplication::clipboard()->text().startsWith("Style: Shout,");
			if (!copied) QTest::qWait(50);
		}
		QVERIFY2(copied, qPrintable(QString("after a second of tries the clipboard holds \"%1\" -- is "
		                                    "another program holding it?")
		                                .arg(QGuiApplication::clipboard()->text().left(60))));
		m.ClipboardPaste(false);
		QVERIFY(names().contains("Shout - Copy"));
		QCOMPARE(QString::fromStdString(doc.UndoDescription()), QString("style paste"));
		// catalogs: new, name conflict, delete
		m.ask_name = [](QString const &, QString const &) { return QString("Comics"); };
		m.CatalogNew();
		QCOMPARE(m.catalogBox()->count(), 2);
		QCOMPARE(m.catalogBox()->currentText(), QString("Comics"));
		QCOMPARE(m.storageList()->count(), 0);
		QVERIFY(m.button("catalog.delete")->isEnabled());
		QVERIFY(QFile::exists(store.path() + "/catalog/Default.sty"));
		m.CatalogNew();   // already there
		QCOMPARE(m.catalogBox()->count(), 2);
		m.CatalogDelete();
		QCOMPARE(m.catalogBox()->count(), 1);
		// the current storage is remembered in the script
		QVERIFY(QString::fromStdString(doc.ScriptText()).contains("Last Style Storage: Default"));
		// import: styles of another script, collisions ask
		QString other = WriteAss(dir);
		m.pick_file = [&] { return other; };
		m.pick_styles = [](QStringList const &n) { return n; };
		m.CurrentImport();
		QCOMPARE(QString::fromStdString(doc.UndoDescription()).startsWith("style"), true);
		// the storage list and the file agree
		QVERIFY(m.storageList()->count() >= 1);
	}

	void colorPickerFollowsAegisub() {
		using suble_qt::ColorPickerDialog;
		QSettings().remove("colorpicker");
		agi::Color seen;
		int changes = 0;
		bool finished = false, finished_ok = false;
		ColorPickerDialog d(agi::Color(255, 255, 255, 0), true);
		d.on_change = [&](agi::Color c) { seen = c; ++changes; };
		d.on_finished = [&](bool ok, agi::Color) { finished = true; finished_ok = ok; };
		QCOMPARE(d.windowTitle(), QString("Select Color"));
		QVERIFY(!d.isModal());
		// spectrum modes in Aegisub's order, HSV/H the default
		QCOMPARE(d.modeBox()->count(), 5);
		QCOMPARE(d.modeBox()->itemText(0), QString("RGB/R"));
		QCOMPARE(d.modeBox()->itemText(4), QString("HSV/H"));
		QCOMPARE(d.modeBox()->currentIndex(), 4);
		// the parametric inputs of all four colour spaces agree (white)
		for (int i = 0; i < 3; ++i) QCOMPARE(d.rgb(i)->value(), 255);
		QCOMPARE(d.hsl(0)->value(), 0);
		QCOMPARE(d.hsl(1)->value(), 0);
		QCOMPARE(d.hsl(2)->value(), 255);
		QCOMPARE(d.hsv(2)->value(), 255);
		QCOMPARE(d.assEdit()->text(), QString("&HFFFFFF&"));
		QCOMPARE(d.htmlEdit()->text(), QString("#FFFFFF"));
		QCOMPARE(d.alphaBox()->value(), 0);
		// editing one space updates the others, the texts and the callback
		changes = 0;
		d.rgb(0)->setValue(0);
		QCOMPARE(d.assEdit()->text(), QString("&HFFFF00&"));
		QCOMPARE(int(seen.r), 0);
		QVERIFY(changes > 0);
		d.htmlEdit()->setText("#102030");
		QCOMPARE(d.rgb(0)->value(), 16);
		QCOMPARE(d.rgb(2)->value(), 48);
		QCOMPARE(d.assEdit()->text(), QString("&H302010&"));
		d.assEdit()->setText("&H0000FF&");
		QCOMPARE(d.rgb(0)->value(), 255);
		QCOMPARE(d.rgb(1)->value(), 0);
		QCOMPARE(d.hsv(0)->value(), 0);
		QCOMPARE(d.hsv(1)->value(), 255);
		QCOMPARE(d.hsv(2)->value(), 255);
		d.hsv(2)->setValue(128);
		QVERIFY(d.rgb(0)->value() < 255);
		d.hsl(2)->setValue(255);   // Lum 255: white
		QCOMPARE(d.rgb(1)->value(), 255);
		d.alphaBox()->setValue(128);
		QCOMPARE(int(seen.a), 128);
		QCOMPARE(d.alphaSlider()->Y(), 128);
		// spectrum (HSV mode: x = sat, y = value) and the hue slider
		d.SetColor(agi::Color(255, 0, 0, 0));
		QTest::mouseClick(d.spectrum(), Qt::LeftButton, Qt::NoModifier, QPoint(1 + 100, 1 + 50));
		QCOMPARE(d.hsv(1)->value(), 100);
		QCOMPARE(d.hsv(2)->value(), 50);
		QTest::mouseClick(d.slider(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 1 + 85));
		QCOMPARE(d.hsv(0)->value(), 85);
		// RGB/R mode: slider = red, spectrum x = blue, y = green
		d.modeBox()->setCurrentIndex(0);
		QCOMPARE(QSettings().value("colorpicker/mode").toInt(), 0);
		QTest::mouseClick(d.slider(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 1 + 200));
		QCOMPARE(d.rgb(0)->value(), 200);
		QTest::mouseClick(d.spectrum(), Qt::LeftButton, Qt::NoModifier, QPoint(1 + 30, 1 + 60));
		QCOMPARE(d.rgb(2)->value(), 30);
		QCOMPARE(d.rgb(1)->value(), 60);
		// the lists: 32 recent colours, basic and custom colours, all clickable; alpha is kept
		QCOMPARE(int(d.recent()->Colors().size()), 32);
		QCOMPARE(int(d.basic()->Colors().size()), 48);
		QCOMPARE(int(d.custom()->Colors().size()), 48);   // as many as the basic colours
		QCOMPARE(d.recent()->Used(), 8);                  // the others are empty slots
		d.alphaBox()->setValue(7);
		QTest::mouseClick(d.recent(), Qt::LeftButton, Qt::NoModifier, d.recent()->CellRect(1).center());   // red
		QCOMPARE(d.rgb(0)->value(), 255);
		QCOMPARE(d.rgb(1)->value(), 0);
		QCOMPARE(int(d.color().a), 7);
		// only the clicked cell is marked, in that list alone (not every cell of the same colour)
		QCOMPARE(d.recent()->Selected(), 1);
		QCOMPARE(d.basic()->Selected(), -1);
		QCOMPARE(d.custom()->Selected(), -1);
		QTest::mouseClick(d.recent(), Qt::LeftButton, Qt::NoModifier, d.recent()->CellRect(20).center());   // empty slot
		QCOMPARE(d.recent()->Selected(), 1);
		d.rgb(0)->setValue(3);   // another way to change the colour clears the marks
		QCOMPARE(d.recent()->Selected(), -1);
		QTest::mouseClick(d.recent(), Qt::LeftButton, Qt::NoModifier, d.recent()->CellRect(1).center());
		agi::Color basic = d.basic()->Colors()[5];
		QTest::mouseClick(d.basic(), Qt::LeftButton, Qt::NoModifier, d.basic()->CellRect(5).center());
		QCOMPARE(d.rgb(1)->value(), int(basic.g));
		d.addCustomButton()->click();
		QCOMPARE(int(d.custom()->Colors()[0].g), int(basic.g));
		QCOMPARE(QSettings().value("colorpicker/custom").toStringList().size(), 48);
		// Escape interrupts the pipette and leaves the dialog open
		d.show();
		QTest::mousePress(d.eyedropper(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
		QVERIFY(d.eyedropper()->Grabbed());
		QTest::keyClick(d.eyedropper(), Qt::Key_Escape);
		QVERIFY(!d.eyedropper()->Grabbed());
		QVERIFY(d.isVisible());
		// the screenshot picker: click a pixel of the mini screenshot
		QImage shot(88, 88, QImage::Format_RGB32);
		shot.fill(QColor(0, 128, 255));
		d.dropper()->SetCapture(shot);
		QTest::mouseClick(d.dropper(), Qt::LeftButton, Qt::NoModifier, QPoint(10, 10));
		QCOMPARE(d.rgb(0)->value(), 0);
		QCOMPARE(d.rgb(1)->value(), 128);
		QCOMPARE(d.rgb(2)->value(), 255);
		QCOMPARE(d.dropper()->width(), d.dropper()->height());   // square
		QVERIFY(d.dropper()->width() > 56);
		// OK stores the colour first in the recent list
		d.show();
		d.okButton()->click();
		QVERIFY(finished && finished_ok);
		QVERIFY(!d.isVisible());
		ColorPickerDialog again(agi::Color(), true);
		QCOMPARE(int(again.recent()->Colors()[0].g), 128);
		QCOMPARE(int(again.recent()->Colors()[0].b), 255);
		// Cancel gives the original colour back through the callback
		agi::Color given_back(1, 2, 3, 4);
		ColorPickerDialog cancel(agi::Color(10, 20, 30, 0), true);
		cancel.on_change = [&](agi::Color c) { given_back = c; };
		cancel.rgb(0)->setValue(99);
		QCOMPARE(int(given_back.r), 99);
		cancel.cancelButton()->click();
		QCOMPARE(int(given_back.r), 10);
		QCOMPARE(int(given_back.g), 20);
		// without alpha the alpha controls are hidden
		ColorPickerDialog opaque(agi::Color(), false);
		QVERIFY(opaque.alphaBox()->isHidden());
		QVERIFY(opaque.alphaSlider()->isHidden());
		// the buttons are regular push buttons
		QVERIFY(!d.okButton()->autoDefault());
	}

	void colorButtonOpensAModelessPicker() {
		QWidget host;
		auto *b = new suble_qt::ColorButton(agi::Color(10, 20, 30, 0), &host);
		int changed = 0;
		b->on_changed = [&] { ++changed; };
		b->click();
		auto *picker = dynamic_cast<suble_qt::ColorPickerDialog *>(b->picker());
		QVERIFY(picker != nullptr);
		QVERIFY(!picker->isModal());
		QVERIFY(picker->isVisible());
		picker->rgb(0)->setValue(200);          // live
		QCOMPARE(int(b->color().r), 200);
		QVERIFY(changed > 0);
		b->click();                              // a second click raises, no second dialog
		QCOMPARE(b->picker(), static_cast<QDialog *>(picker));
		picker->cancelButton()->click();         // original back
		QCOMPARE(int(b->color().r), 10);
		QTest::qWait(10);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		b->click();
		picker = dynamic_cast<suble_qt::ColorPickerDialog *>(b->picker());
		picker->rgb(1)->setValue(77);
		picker->okButton()->click();
		QCOMPARE(int(b->color().g), 77);
	}

	void styleEditorIsModeless() {
		QTemporaryDir dir, store;
		suble_qt::StyleManagerDialog::SetUserDir(store.path());
		auto restore_user_dir = qScopeGuard([] { suble_qt::StyleManagerDialog::SetUserDir(QString()); });
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		suble::Document &doc = w.document();
		suble_qt::StyleManagerDialog m(doc, QStringList{"Arial"});
		m.warn = [](QString const &, QString const &) {};
		m.CurrentNew();   // the real editor, shown modeless
		auto editors = [&] {
			QList<suble_qt::StyleEditorDialog *> l;
			for (auto *c : m.findChildren<QDialog *>())
				if (auto *e = dynamic_cast<suble_qt::StyleEditorDialog *>(c)) l << e;
			return l;
		};
		auto *editor = editors().value(0);
		QVERIFY(editor != nullptr);
		QVERIFY(!editor->isModal());
		QVERIFY(editor->isVisible());
		m.StorageNew();                       // a second editor next to it
		QCOMPARE(editors().size(), 2);
		editor->nameEdit()->setText("Modeless");
		editor->applyButton()->click();       // Apply keeps the editor open
		QVERIFY(editor->isVisible());
		QVERIFY(QString::fromStdString(doc.ScriptText()).contains("Style: Modeless,"));
		QVERIFY(m.currentList()->findItems("Modeless", Qt::MatchExactly).size() == 1);
		editor->nameEdit()->setText("Renamed");
		editor->applyButton()->click();       // edits the same style, not a new one
		QVERIFY(QString::fromStdString(doc.ScriptText()).contains("Style: Renamed,"));
		QVERIFY(!QString::fromStdString(doc.ScriptText()).contains("Style: Modeless,"));
		editor->okButton()->click();
		QVERIFY(!editor->isVisible());
	}

	void shiftWheelMovesEvenWhenThePagesFitTheScreen() {
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1500, 900);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 300, 1200)));
		QApplication::processEvents();
		auto restore = qScopeGuard([&] { w.SetWheelActions(7, 2, 8); });
		w.SetWheelActions(7, 2, 8);   // the default
		// the option's default is "Scrolls the pages horizontally"
		QCOMPARE(suble_qt::OptionsDialog::kDefaultWheel[2], 8);
		suble_qt::OptionsDialog options(suble_qt::OptionsDialog::kDefaultScrollStep);
		QCOMPARE(options.wheelBox(2)->currentIndex(), 8);
		QCOMPARE(options.wheelBox(2)->currentText(), QString("Scrolls the pages horizontally"));

		QWidget *vp = w.screen()->viewport();
		QScrollBar *bar = w.screen()->horizontalScrollBar();
		QVERIFY(w.screen()->ContentWidth() < vp->width());   // the pages fit: nothing is hidden sideways
		auto send = [&](QPoint delta, Qt::KeyboardModifiers mods = Qt::ShiftModifier) {
			QWheelEvent e(QPointF(50, 50), vp->mapToGlobal(QPointF(50, 50)), QPoint(), delta,
			              Qt::NoButton, mods, Qt::NoScrollPhase, false);
			QApplication::sendEvent(vp, &e);
			QApplication::processEvents();
		};
		// it still moves sideways, as far as dragging goes
		bar->setValue(0);
		send(QPoint(0, -120));
		const int right = bar->value();
		QVERIFY2(right > 0, qPrintable(QString::number(right)));
		bar->setValue(0);
		send(QPoint(0, 120));
		QCOMPARE(bar->value(), -right);
		// Windows sends Shift+wheel as a horizontal wheel: the same movement
		bar->setValue(0);
		send(QPoint(-120, 0));
		QCOMPARE(bar->value(), right);
		// it does not scroll up and down, and does not zoom
		const double scale = w.screen()->Scale();
		const int vertical = w.screen()->verticalScrollBar()->value();
		send(QPoint(0, -120));
		QCOMPARE(w.screen()->Scale(), scale);
		QCOMPARE(w.screen()->verticalScrollBar()->value(), vertical);
		// Ctrl+Shift does nothing, as in Aegisub
		const int sideways = bar->value();
		send(QPoint(0, -120), Qt::ControlModifier | Qt::ShiftModifier);
		QCOMPARE(bar->value(), sideways);
		QCOMPARE(w.screen()->Scale(), scale);
	}

	void tagHidingFollowsAegisub() {
		QSettings().remove("grid/hide_overrides");
		QSettings().remove("grid/hide_overrides_char");
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssWithTags(dir, "{\\b1}Bold{\\b0} and {\\i1}italic")));
		QApplication::processEvents();
		auto shown = [&] {
			return w.grid()->model()->index(0, suble_qt::DocumentModel::Text).data().toString();
		};
		const QString sun = QString::fromUtf8(suble_qt::DocumentModel::kDefaultHideChar);
		// Aegisub's default is Simplify: each tag block becomes the symbol
		QCOMPARE(w.actionByName("grid/tags/simplify")->isChecked(), true);
		QCOMPARE(shown(), sun + "Bold" + sun + " and " + sun + "italic");
		// Show Tags: the text as it is
		w.actionByName("grid/tags/show")->trigger();
		QApplication::processEvents();
		QCOMPARE(shown(), QString("{\\b1}Bold{\\b0} and {\\i1}italic"));
		QCOMPARE(w.actionByName("grid/tags/show")->isChecked(), true);
		QCOMPARE(w.actionByName("grid/tags/simplify")->isChecked(), false);
		// Hide Tags: the blocks are left out
		w.actionByName("grid/tags/hide")->trigger();
		QApplication::processEvents();
		QCOMPARE(shown(), QString("Bold and italic"));
		QCOMPARE(w.actionByName("grid/tags/hide")->isChecked(), true);
		// the toolbar button cycles show -> simplify -> hide -> show
		w.actionByName("grid/tags/cycle")->trigger();
		QCOMPARE(w.actionByName("grid/tags/show")->isChecked(), true);
		w.actionByName("grid/tags/cycle")->trigger();
		QCOMPARE(w.actionByName("grid/tags/simplify")->isChecked(), true);
		w.actionByName("grid/tags/cycle")->trigger();
		QCOMPARE(w.actionByName("grid/tags/hide")->isChecked(), true);
		// the mode is remembered
		QCOMPARE(QSettings().value("grid/hide_overrides").toInt(), 2);
		{
			MainWindow again;
			QCOMPARE(again.actionByName("grid/tags/hide")->isChecked(), true);
		}
		// the symbol comes from the options
		QSettings().setValue("grid/hide_overrides", 1);
		QSettings().setValue("grid/hide_overrides_char", QString("*"));
		{
			MainWindow again;
			QVERIFY(again.OpenFile(WriteAssWithTags(dir, "{\\b1}Bold")));
			QApplication::processEvents();
			QCOMPARE(again.grid()->model()->index(0, suble_qt::DocumentModel::Text).data().toString(), QString("*Bold"));
			suble_qt::OptionsDialog options(suble_qt::OptionsDialog::kDefaultScrollStep);
			options.SetHideChar("#");
			QCOMPARE(options.hideCharEdit()->text(), QString("#"));
			QCOMPARE(options.HideChar(), QString("#"));
		}
		QSettings().remove("grid/hide_overrides_char");
		QSettings().remove("grid/hide_overrides");
		// an unfinished tag block: everything after it is left out, as in Aegisub
		QCOMPARE(suble_qt::DocumentModel::TextForGrid("a{\\b1", 2, sun), QString("a"));
		QCOMPARE(suble_qt::DocumentModel::TextForGrid("a{\\b1", 1, sun), QString("a") + sun);
		// long lines are cut at 512 characters
		QCOMPARE(suble_qt::DocumentModel::TextForGrid(std::string(600, 'x'), 0, sun).size(), 515);
	}

	void helpAboutLogAndNewWindow() {
		MainWindow w;
		// the Help entries open pages in the browser
		QStringList opened;
		w.open_url = [&](QString const &url) { opened << url; };
		for (const char *name : {"help/contents", "help/website", "help/bugs", "app/updates"}) {
			QVERIFY2(w.actionByName(name)->isEnabled(), name);
			w.actionByName(name)->trigger();
		}
		QCOMPARE(opened.size(), 4);
		for (QString const &url : opened) QVERIFY2(url.startsWith("https://github.com/"), qPrintable(url));
		QVERIFY(opened[2].endsWith("/issues"));
		QVERIFY(opened[3].endsWith("/releases"));

		// About: the version and what Suble is built on
		QString about = suble_qt::AboutDialog::AboutText();
		QVERIFY(about.startsWith("Suble "));
		QVERIFY(about.contains("Aegisub"));
		QVERIFY(about.contains("libass"));
		QVERIFY(about.contains("Qt"));
		QVERIFY(!about.contains("(c)"));   // replaced by the copyright symbol
		// where the source is, which the LGPL libraries linked in statically need said
		QVERIFY(about.contains("https://github.com/Takcsik24/Suble"));
#ifdef SUBLE_HUNSPELL
		QVERIFY(about.contains("Hunspell"));   // as Aegisub's About, when the spell checker is built in
#endif
		suble_qt::AboutDialog dialog;
		QCOMPARE(dialog.windowTitle(), QString("About Suble"));
		QCOMPARE(dialog.text()->toPlainText(), about);
		// Aegisub's About has its splash picture at the top; Suble's is 420x240, as Aegisub's
		QVERIFY(!dialog.picture()->pixmap().isNull());
		QCOMPARE(dialog.picture()->pixmap().deviceIndependentSize().toSize(), QSize(420, 240));

		// the log window shows the messages of this run and follows new ones
		suble_qt::Log::Clear();
		suble_qt::Log::Add("first message");
		auto *log = dynamic_cast<suble_qt::LogWindow *>(w.ShowLog());
		QVERIFY(log != nullptr);
		QVERIFY(log->text()->toPlainText().contains("first message"));
		suble_qt::Log::Add("second message");
		QVERIFY(log->text()->toPlainText().contains("second message"));
		QCOMPARE(w.ShowLog(), static_cast<QDialog *>(log));   // the open window is raised, not a second one
		log->close();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		suble_qt::Log::Clear();

		// New Window opens another window of the same application
		MainWindow *second = w.NewWindow();
		QVERIFY(second != nullptr);
		QVERIFY(second != &w);
		QVERIFY(second->isVisible());
		QVERIFY(second->grid()->model()->rowCount() >= 0);
		second->close();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}

	void widestPageFitsEvenInAWindowTooSmallForTheZoom() {
		// The setting is there so that pages open fitted to the screen, however small the window and
		// whatever zoom it happens to be at: only a zoom the person asks for can send the fit away.
		// A desktop that will not give a window the size it asks for used to be enough to lose it.
		QSettings().setValue("screen/fit_widest", true);
		auto restore = qScopeGuard([] { QSettings().setValue("screen/fit_widest", false); });
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1100, 700);   // too small for 1600px pages at the default zoom
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 1600, 2200)));
		QApplication::processEvents();
		QVERIFY2(std::abs(w.screen()->PageRect(0).width() - w.screen()->viewport()->width()) <= 2,
		         qPrintable(QString("picture %1 in a pane of %2")
		                        .arg(w.screen()->PageRect(0).width())
		                        .arg(w.screen()->viewport()->width())));
	}

	void zoomPastTheFullPaneKeepsGrowingTheImage() {
		// Once the pane has all the room there is, a zoom asking for more does not stop there: the
		// picture grows past the pane and is scrolled, as Aegisub's does. Fit widest has its say over
		// the room the picture is given, not over a zoom that was asked for -- it used to pull every
		// zoom back to the pane's own width, so zooming in did nothing at all.
		QSettings().setValue("screen/fit_widest", true);
		auto restore = qScopeGuard([] { QSettings().setValue("screen/fit_widest", false); });
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1500, 900);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 1600, 2200)));   // pages wider than the pane can be
		QApplication::processEvents();
		const int pane = w.screen()->viewport()->width();
		QVERIFY(w.screen()->PageRect(0).width() <= pane + 2);   // fitted to start with

		// up to the last step the pane can take, the pane grows with the zoom and the page keeps fitting
		int steps_in = 0;
		while (w.screen()->PageRect(0).width() <= w.screen()->viewport()->width() + 2) {
			QVERIFY2(steps_in < 12, "the pane must run out of room before the zoom does");
			w.actionByName("screen/zoom/in")->trigger();
			QApplication::processEvents();
			++steps_in;
		}
		// past it the picture is the only thing that can grow, so it runs past the pane and scrolls
		int was = w.screen()->PageRect(0).width();
		QVERIFY(was > w.screen()->viewport()->width() + 2);
		QVERIFY(w.screen()->horizontalScrollBar()->maximum() > 0);
		for (int i = 0; i < 3; ++i) {
			w.actionByName("screen/zoom/in")->trigger();
			QApplication::processEvents();
			const int now = w.screen()->PageRect(0).width();
			QVERIFY2(now > was, "a zoom in must make the picture larger, pane or no pane");
			was = now;
		}

		// and stepping back down to a zoom the pane can take fits the widest page to it again
		for (int i = 0; i < 3 + 1; ++i) {
			w.actionByName("screen/zoom/out")->trigger();
			QApplication::processEvents();
		}
		QVERIFY2(std::abs(w.screen()->PageRect(0).width() - w.screen()->viewport()->width()) <= 2,
		         qPrintable(QString("picture %1 in a pane of %2")
		                        .arg(w.screen()->PageRect(0).width())
		                        .arg(w.screen()->viewport()->width())));
	}

	void detachedScreenMaximisedZoomsTheImageAndThenComesDownToIt() {
		// A maximised window has reached its size, so a zoom asking for more room does not move it: the
		// picture grows past it and is panned, as Aegisub does once a window or a pane has its size. A
		// zoom asking for less sizes the window to the picture while it stays maximised, which is what
		// the desktop does for Aegisub's window, and it keeps the top left corner it had, the
		// display's own.
		QSettings().setValue("screen/detached/enabled", false);
		QSettings().setValue("screen/fit_widest", false);   // the whole page fitted in, as Aegisub letterboxes
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1000, 700);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 600, 850)));
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(QTest::qWaitForWindowExposed(window));
		QTest::qWait(40);

		window->setWindowState(window->windowState() | Qt::WindowMaximized);
		QTest::qWait(60);
		const QRect area = window->screen()->availableGeometry();
		if (!(window->windowState() & Qt::WindowMaximized)) QSKIP("this desktop does not maximise");
		// filled with the picture, and the zoom box says what the window makes of it
		const double full = w.screen()->Scale();
		QVERIFY(std::abs(full - std::min(double(w.screen()->viewport()->width()) / 600,
		                                 double(w.screen()->viewport()->height()) / 850)) < 0.01);

		// A maximised window is already giving the picture all the room it has, so a zoom wanting more
		// grows the picture instead, which then pans, as the docked picture pans past a full pane; the
		// window itself is not grown past the display. (A desktop that makes a window leave maximised
		// to take a size at all -- Qt's offscreen platform does -- has an ordinary window by then, and
		// an ordinary one grows past the display instead, which the test below this one is for.)
		const QSize was = window->size();
		const int tall = w.screen()->PageRect(0).height();
		w.actionByName("screen/zoom/in")->trigger();
		QTest::qWait(40);
		QVERIFY(w.screen()->PageRect(0).height() > tall);
		QVERIFY(window->width() <= was.width() && window->height() <= was.height());
		w.actionByName("screen/zoom/200")->trigger();
		QTest::qWait(40);
		QVERIFY(std::abs(w.screen()->Scale() - 2.0) < 0.02);
		if (window->windowState() & Qt::WindowMaximized) {
			// Aegisub sizes the detached window to the picture in both directions at once
			// (video_display.cpp FitClientSizeToVideo: SetSize(size + video - client)), so each
			// direction goes its own way. Where the picture wants more than a maximised window has,
			// the window has nothing more to give and keeps its size, and the picture pans. Where it
			// wants less -- the width of a tall page on a wide display -- the window comes down to it.
			const QSize view = w.screen()->viewport()->size();
			const QRect page = w.screen()->PageRect(0);
			QVERIFY(window->width() <= was.width() && window->height() <= was.height());
			if (page.height() > view.height()) QCOMPARE(window->height(), was.height());
			if (page.width() > view.width()) {
				QCOMPARE(window->width(), was.width());
			} else {
				QVERIFY2(window->width() < was.width(),
				         qPrintable(QString("window %1 wide, was %2, for a picture %3 wide")
				                        .arg(window->width()).arg(was.width()).arg(page.width())));
				QVERIFY2(view.width() >= page.width() - 2,   // and the picture is not cut by it
				         qPrintable(QString("view %1 wide for a picture %2 wide")
				                        .arg(view.width()).arg(page.width())));
			}
		}

		// and one wanting less sizes it, still maximised, still in the display's corner
		const QPoint corner = window->frameGeometry().topLeft();
		w.actionByName("screen/zoom/50")->trigger();
		QTest::qWait(60);
		const double fit = std::min(double(w.screen()->viewport()->width()) / 600,
		                            double(w.screen()->viewport()->height()) / 850);
		// 50%, or what the window the desktop gave could hold of it
		QVERIFY(std::abs(w.screen()->Scale() - 0.5) < 0.02 || std::abs(w.screen()->Scale() - fit) < 0.01);
		// the window came down to the picture, rather than the picture shrinking inside a window
		// still filling the display
		QVERIFY2(window->width() < was.width() || window->height() < was.height(),
		         qPrintable(QString("window %1x%2, was %3x%4")
		                        .arg(window->width()).arg(window->height())
		                        .arg(was.width()).arg(was.height())));
		QVERIFY(window->width() <= was.width() && window->height() <= was.height());
		// and it is at the corner it was maximised at, the display's own. Whether it is still
		// maximised is the desktop's own doing: Windows sizes a maximised window and leaves it
		// maximised, which is what wx asks of it for Aegisub, while other desktops make a window
		// leave maximised to take a size at all, and then it is put back in the corner by hand.
		const int unseen = std::max(0, window->geometry().left() - window->frameGeometry().left());
		QVERIFY(window->frameGeometry().left() <= corner.x() + unseen + 1);
		QVERIFY(window->frameGeometry().top() <= corner.y() + unseen + 1);

		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().setValue("screen/detached/enabled", false);
	}

	void detachedScreenNeverOpensLargerThanTheDisplay() {
		// A page can be larger than any display, and a window taller than the screen puts its own zoom
		// box out of reach. Aegisub's window opens at the size of its docked display, which the main
		// window keeps within the display, so it never gets that far; here the window is held to the
		// display when it opens and the picture takes the room there is.
		QSettings().setValue("screen/detached/enabled", false);
		QSettings().setValue("screen/fit_widest", false);   // the whole page fitted in, as Aegisub letterboxes
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1400, 900);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 1332, 1915)));   // a manga page
		QApplication::processEvents();
		w.actionByName("screen/zoom/100")->trigger();   // larger than any ordinary display at this zoom
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(QTest::qWaitForWindowExposed(window));
		QTest::qWait(40);

		const QRect area = window->screen()->availableGeometry();
		const QRect display = window->screen()->geometry();
		QVERIFY2(window->frameGeometry().width() <= display.width() + 2 &&
		             window->frameGeometry().height() <= display.height() + 2,
		         qPrintable(QString("window frame %1x%2, room %3x%4, display %5x%6")
		                        .arg(window->frameGeometry().width()).arg(window->frameGeometry().height())
		                        .arg(area.width()).arg(area.height())
		                        .arg(display.width()).arg(display.height())));
		QVERIFY(window->x() >= area.x() && window->y() >= area.y());
		// and the whole page is in it, the shorter side deciding, so the zoom box says what is on show
		const double fit = std::min(double(w.screen()->viewport()->width()) / 1332,
		                            double(w.screen()->viewport()->height()) / 1915);
		QVERIFY(std::abs(w.screen()->Scale() - fit) < 0.01);
		QVERIFY(w.screen()->Scale() < 1.0);

		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().setValue("screen/detached/enabled", false);
	}

	void detachedScreenGrowsPastTheDisplayUnlessItIsMaximised() {
		// Aegisub does not hold a detached window to the display: a zoom asking for more room than the
		// display has makes the window larger than the display and the picture grows with it. Only a
		// maximised window stops there -- it cannot grow at all -- and then the picture takes the zoom
		// and runs past the window, as the docked picture runs past its pane.
		QSettings().setValue("screen/detached/enabled", false);
		QSettings().setValue("screen/fit_widest", false);
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1000, 700);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 1332, 1915)));   // a manga page
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(QTest::qWaitForWindowExposed(window));
		QTest::qWait(40);

		const QRect area = window->screen()->availableGeometry();
		w.actionByName("screen/zoom/200")->trigger();   // 2664x3830: past any display
		QTest::qWait(60);
		// the window grew for it as far as the desktop would let it, past the display where that is
		// allowed -- not every desktop does, and the test window here is not held back by us -- and
		// its top left corner stays on the display, so it can still be reached
		const bool grew = window->width() > area.width() || window->height() > area.height();
		QVERIFY2(grew || window->frameGeometry().width() >= area.width() - 8 ||
		             window->frameGeometry().height() >= area.height() - 8,
		         qPrintable(QString("window %1x%2 on a display of %3x%4")
		                        .arg(window->width()).arg(window->height())
		                        .arg(area.width()).arg(area.height())));
		const int unseen = std::max(0, window->geometry().left() - window->frameGeometry().left());
		QVERIFY2(window->frameGeometry().left() >= area.left() - unseen - 1 &&
		             window->frameGeometry().top() >= area.top() - unseen - 1,
		         qPrintable(QString("window frame at %1,%2 (%3x%4) on a display at %5,%6 (%7x%8)")
		                        .arg(window->frameGeometry().left()).arg(window->frameGeometry().top())
		                        .arg(window->frameGeometry().width()).arg(window->frameGeometry().height())
		                        .arg(area.left()).arg(area.top())
		                        .arg(area.width()).arg(area.height())));
		// the zoom is the person's where the window grew for it, and the window's where the desktop
		// would not let it grow at all -- some hold every window to the work area
		if (grew)
			QVERIFY(std::abs(w.screen()->Scale() - 2.0) < 0.02);
		else
			QVERIFY(w.screen()->Scale() < 2.0);

		// but a maximised one cannot grow, and there the picture takes the zoom and pans
		w.actionByName("screen/zoom/50")->trigger();
		QTest::qWait(40);
		window->setWindowState(window->windowState() | Qt::WindowMaximized);
		QTest::qWait(60);
		if (window->windowState() & Qt::WindowMaximized) {
			w.actionByName("screen/zoom/200")->trigger();
			QTest::qWait(60);
			// what the window holds, not the frame round it: a maximised window's frame runs past the
			// room it was given by the border the desktop leaves to be grabbed, which is drawn nowhere
			QVERIFY2(window->width() <= area.width() + 2 && window->height() <= area.height() + 2,
			         qPrintable(QString("maximised window %1x%2 (frame %3x%4) in room of %5x%6")
			                        .arg(window->width()).arg(window->height())
			                        .arg(window->frameGeometry().width())
			                        .arg(window->frameGeometry().height())
			                        .arg(area.width()).arg(area.height())));
			QVERIFY(std::abs(w.screen()->Scale() - 2.0) < 0.02);
			QVERIFY(w.screen()->horizontalScrollBar()->maximum() > 0);
		}

		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().setValue("screen/detached/enabled", false);
	}

	void detachedScreenGrowsTheWindowFirstAndThenThePicture() {
		// The order the docked screen works in, and the one the detached window follows: a zoom asks
		// the window for its room first, and only where the window has none left to give does the
		// picture take the zoom and run past it. So from a window brought down to 87.5% a step up asks
		// for 100%, the window goes back out to the size it can have, and the box reads the zoom that
		// fills it -- not the 100%, and nothing magnified. A step up from there, with the window full,
		// is the one that grows the picture.
		QSettings().setValue("screen/detached/enabled", false);
		QSettings().setValue("screen/fit_widest", true);
		auto restore = qScopeGuard([] { QSettings().setValue("screen/fit_widest", false); });
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1300, 850);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 1400, 2000)));
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(QTest::qWaitForWindowExposed(window));
		const QRect area = window->screen()->availableGeometry();
		window->move(area.topLeft());
		window->resize(area.size());
		window->setMaximumSize(area.size());   // as good as maximised: it has no more room to give
		QTest::qWait(60);

		const double full = w.screen()->Scale();   // what the window at its largest shows
		QVERIFY(full > 0.125);
		auto fits_across = [&] {
			return w.screen()->PageRect(0).width() <= w.screen()->viewport()->width() + 2;
		};
		QVERIFY(fits_across());   // and the page fits across the window

		// down: the window comes with it
		w.actionByName("screen/zoom/out")->trigger();
		QTest::qWait(60);
		QVERIFY(w.screen()->Scale() < full - 0.01);
		QVERIFY(window->width() < area.width());

		// up: the window goes back out to its largest and the box reads what that shows, not what was
		// asked for, and nothing is magnified
		w.actionByName("screen/zoom/in")->trigger();
		QTest::qWait(60);
		QVERIFY2(std::abs(w.screen()->Scale() - full) < 0.01,
		         qPrintable(QString("zoom %1, the full window shows %2").arg(w.screen()->Scale()).arg(full)));
		QVERIFY(fits_across());

		// and up again, with the window full: now the picture takes the zoom and pans, as it does
		// docked past a pane that has taken all the room there is
		w.actionByName("screen/zoom/in")->trigger();
		QTest::qWait(60);
		QVERIFY2(w.screen()->Scale() > full + 0.01,
		         qPrintable(QString("zoom %1, the full window shows %2").arg(w.screen()->Scale()).arg(full)));
		QVERIFY(!fits_across());   // it runs past the window and pans

		// Reset Screen Pan hands it back to the window
		w.actionByName("screen/reset_pan")->trigger();
		QTest::qWait(60);
		QVERIFY(std::abs(w.screen()->Scale() - full) < 0.01);

		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().setValue("screen/detached/enabled", false);
	}

	void detachedScreenComesDownPastTheRowUnderThePicture() {
		// Zooming out brings the window down with the picture, as the docked pane comes down with it,
		// and it goes on past the width the row under the picture would like for itself -- that row
		// wraps to a second line, the way it does in the pane. Stopping at the row's own width instead
		// left the picture standing in a window wider than it needed, and put a zoom of the window's
		// own working out in the middle of the steps: 37.5%, 25%, then 17.2% rather than 12.5%.
		QSettings().setValue("screen/detached/enabled", false);
		QSettings().setValue("screen/fit_widest", true);
		auto restore = qScopeGuard([] { QSettings().setValue("screen/fit_widest", false); });
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1300, 850);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 1400, 2000)));
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(QTest::qWaitForWindowExposed(window));
		QTest::qWait(50);

		auto fills_width = [&] {
			return std::abs(w.screen()->PageRect(0).width() - w.screen()->viewport()->width()) <= 2;
		};
		const int row = w.screenBlock()->sizeHint().width();   // what that row would like for itself
		for (int i = 0; i < 6 && window->width() > row; ++i) {
			const int was = window->width();
			w.actionByName("screen/zoom/out")->trigger();
			QTest::qWait(50);
			QVERIFY2(window->width() < was, "a zoom out brings the window down with the picture");
			QVERIFY(fills_width());   // and the picture fills it the whole way down
		}
		QVERIFY2(window->width() <= row,
		         qPrintable(QString("window %1, the row under the picture asks for %2")
		                        .arg(window->width()).arg(row)));
		QVERIFY(fills_width());
		// and the window is still a window: it cannot go under what it can be made, and from there the
		// picture takes the zoom by itself
		const int least = std::max(w.screenBlock()->minimumSizeHint().width(),
		                           window->minimumSizeHint().width());
		QVERIFY(window->width() >= least - 2);

		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().setValue("screen/detached/enabled", false);
	}

	void detachedScreenComesBackToTheSameWindowAtTheSameZoom() {
		// Stepping the zoom down and back up again leaves the window the size it was at each step, and
		// the picture filling it. The row under the picture wraps to a second line as the window
		// narrows and unwraps as it widens, and it posts that to itself: left in the queue, the passes
		// that size the window measured the picture before the wrap had happened and handed the window
		// the wrapped line's height on the way back, so the picture sat in a window a line taller than
		// itself with a strip of the next page showing under it.
		QSettings().setValue("screen/detached/enabled", false);
		QSettings().setValue("screen/fit_widest", true);
		auto restore = qScopeGuard([] { QSettings().setValue("screen/fit_widest", false); });
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1300, 850);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 3, 2700, 1900)));   // a wide cover, with pages after it
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(QTest::qWaitForWindowExposed(window));
		QTest::qWait(60);

		w.actionByName("screen/zoom/50")->trigger();   // room above the window's narrowest to step in
		QTest::qWait(60);
		// The window each zoom had on the way down, looked up by the zoom itself rather than by the
		// step: a window that cannot be sized any further -- the desktop holding it to its work area,
		// or the row under the picture holding it from below -- gives two steps the same zoom, and
		// then the steps no longer line up with each other.
		QMap<QString, QSize> down;
		for (int i = 0; i < 3; ++i) {
			w.actionByName("screen/zoom/out")->trigger();
			QTest::qWait(60);
			down.insert(w.zoomBox()->currentText(), window->size());
		}
		for (int i = 0; i < 3; ++i) {
			w.actionByName("screen/zoom/in")->trigger();
			QTest::qWait(60);
			const QString zoom = w.zoomBox()->currentText();
			if (down.contains(zoom)) {
				const QSize back = down.value(zoom);
				QVERIFY2(std::abs(window->width() - back.width()) <= 2 &&
				             std::abs(window->height() - back.height()) <= 2,
				         qPrintable(QString("window %1x%2 at %3 coming back, %4x%5 going down")
				                        .arg(window->width()).arg(window->height()).arg(zoom)
				                        .arg(back.width()).arg(back.height())));
			}
			// and the window is no taller than the picture it holds, so no strip of the page after it
			// shows underneath
			QVERIFY2(w.screen()->viewport()->height() <= w.screen()->PageRect(0).height() + 2,
			         qPrintable(QString("viewport %1 tall for a picture of %2")
			                        .arg(w.screen()->viewport()->height())
			                        .arg(w.screen()->PageRect(0).height())));
		}

		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().setValue("screen/detached/enabled", false);
	}

	void theFitComesBackBelowTheZoomThePaneRanOutAt() {
		// A zoom the pane cannot take sends the fit away and the picture runs past the pane, and
		// stepping back down hands the fit back. That used to mean stepping down to a zoom the pane
		// could take whole -- and on a window small enough that the pane can never take even the
		// default zoom there is no such zoom, so the fit stayed away for good once a zoom had sent it
		// off. It comes back at the zoom the pane first ran out of room at, or anywhere below it.
		QSettings().setValue("screen/fit_widest", true);
		auto restore = qScopeGuard([] { QSettings().setValue("screen/fit_widest", false); });
		QTemporaryDir dir;
		MainWindow w;
		w.setMaximumSize(1028, 749);   // a window the pane cannot grow in, as a small desktop gives
		w.resize(1500, 900);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 2400, 300)));   // wider than the pane at any zoom here
		QApplication::processEvents();
		auto fits = [&] {
			return std::abs(w.screen()->PageRect(0).width() - w.screen()->viewport()->width()) <= 2;
		};
		QVERIFY(fits());   // the widest page is fitted when the pages open, small window or not

		w.actionByName("screen/zoom/100")->trigger();
		QApplication::processEvents();
		QVERIFY(!fits());                                     // past the pane, as Aegisub's does
		QVERIFY(w.screen()->PageRect(0).width() == 2400);

		w.actionByName("screen/zoom/50")->trigger();
		QApplication::processEvents();
		QVERIFY(w.screen()->viewport()->width() < 2400 * 0.5);   // the pane cannot take 50% either
		QVERIFY2(fits(), qPrintable(QString("picture %1 in a pane of %2")
		                                .arg(w.screen()->PageRect(0).width())
		                                .arg(w.screen()->viewport()->width())));
	}

	void detachedScreenCanBeMaximised() {
		// The window keeps the desktop's own buttons, maximise among them. A window that declares a
		// maximum size of its own loses that button on Windows, which is what giving it one to let a
		// zoom grow it past the display cost.
		QSettings().setValue("screen/detached/enabled", false);
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1000, 700);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 600, 850)));
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(QTest::qWaitForWindowExposed(window));

		QVERIFY(window->windowFlags() & Qt::WindowMaximizeButtonHint);
		QCOMPARE(window->maximumSize(), QSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX));
		window->setWindowState(window->windowState() | Qt::WindowMaximized);
		QTest::qWait(60);
		QVERIFY(window->windowState() & Qt::WindowMaximized);

		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}

	void theBarsShowAegisubsPictures() {
		// Every button on the toolbars carries the picture Aegisub's own command gives it (CMD_ICON),
		// packed into the program from src/bitmaps/button, so the two read alike. A button given none
		// keeps its name instead, which is why the pictures are checked rather than assumed.
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 600, 850)));
		QApplication::processEvents();

		const char *const named[] = {
		    // the main toolbar, in its order
		    "subtitle/new", "subtitle/open", "subtitle/save", "screen/zoom/in", "screen/zoom/out",
		    "tool/style/manager", "subtitle/properties", "subtitle/attachment", "tool/font_collector",
		    "am/manager", "tool/style/assistant", "tool/translation_assistant", "subtitle/spellcheck",
		    "app/options", "grid/tags/cycle",
		    // the visual tools
		    "visual/standard", "visual/drag", "visual/rotate/z", "visual/rotate/xy",
		    "visual/perspective", "visual/scale", "visual/clip", "visual/vector_clip",
		    // the vector clip's own bar
		    "visual/vclip/drag", "visual/vclip/line", "visual/vclip/bicubic", "visual/vclip/convert",
		    "visual/vclip/insert", "visual/vclip/remove", "visual/vclip/freehand",
		    "visual/vclip/freehand_smooth",
		    // and the perspective tool's
		    "visual/persp/plane", "visual/persp/lock_outer", "visual/persp/grid",
		    "visual/persp/orgmode",
		};
		for (const char *name : named) {
			QAction *action = w.actionByName(name);
			QVERIFY2(action, name);
			QVERIFY2(!action->icon().isNull(), name);
			// and the picture is a picture, at the size the bar asks for
			const QPixmap drawn = action->icon().pixmap(QSize(24, 24));
			QVERIFY2(!drawn.isNull() && drawn.width() > 0, name);
		}
	}

	void theEditBoxButtonsWearAegisubsPictures() {
		// Aegisub's edit box asks each command for its icon and draws it at 16 (MakeButton), so the
		// tag buttons and the tick carry pictures rather than letters. The four colour buttons are
		// Suble's own: they show the colours of the line in hand, which a fixed picture cannot.
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QApplication::processEvents();

		for (const char *name : {"boldButton", "italicButton", "underlineButton", "strikeoutButton",
		                         "fontButton", "nextLineButton"}) {
			auto *button = w.findChild<QPushButton *>(QLatin1String(name));
			QVERIFY2(button, name);
			QVERIFY2(!button->icon().isNull(), name);
			QVERIFY2(button->text().isEmpty(), name);   // the picture speaks for it
			QVERIFY2(!button->icon().pixmap(QSize(16, 16)).isNull(), name);
		}
		// the colour buttons wear Aegisub's AB pictures, which say which part each one paints, and
		// each one is its own picture
		QList<QImage> colours;
		for (const char *name : {"primaryColourButton", "secondaryColourButton", "outlineColourButton",
		                         "shadowColourButton"}) {
			auto *button = w.findChild<QPushButton *>(QLatin1String(name));
			QVERIFY2(button, name);
			QVERIFY2(!button->icon().isNull() && button->text().isEmpty(), name);
			const QImage drawn = button->icon().pixmap(QSize(16, 16)).toImage();
			QVERIFY2(!drawn.isNull(), name);
			for (const QImage &other : colours) QVERIFY2(drawn != other, name);
			colours << drawn;
		}
		// and the colours of the line in hand are in the tooltip, where the picture cannot say them
		agi::Color line_colours[4] = {agi::Color(0x10, 0x20, 0x30), agi::Color(0x40, 0x50, 0x60),
		                              agi::Color(0x70, 0x80, 0x90), agi::Color(0xA0, 0xB0, 0xC0)};
		w.editBar()->SetColours(line_colours);
		QVERIFY(w.findChild<QPushButton *>("primaryColourButton")->toolTip().contains("#102030"));
	}

	/// A button keeps room for itself round the picture, and how much is the style's business. Let a
	/// style that wants more than the usual have it, or the picture is drawn into what is left over
	/// and comes out squashed or cut off -- which is what Windows's own style did to them.
	/// Aegisub's menus show beside an entry the picture its command wears (CMD_ICON in src/command),
	/// for a plain command only -- a toggle shows none whatever its command wears (menu.cpp
	/// AddCommand) -- so every menu entry here shows the picture Aegisub's menu shows for the
	/// command of the same name, and none where Aegisub's shows none: Paste Lines Over, Check for
	/// Updates, and Detach Screen, which is Aegisub's Detach Video, a toggle.
	void theMenusWearAegisubsPictures() {
		MainWindow w;
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));

		int entries = 0;
		std::function<void(QMenu *)> walk = [&](QMenu *menu) {
			for (QAction *a : menu->actions()) {
				if (a->isSeparator()) continue;
				if (a->menu()) { walk(a->menu()); continue; }
				++entries;
				const bool wears = suble_qt::MenuIcon(a->objectName()) != nullptr;
				QVERIFY2(a->icon().isNull() != wears,
				         qPrintable(QString("%1 (%2): %3").arg(a->text(), a->objectName(),
				                    wears ? "Aegisub shows a picture and this has none"
				                          : "Aegisub shows none and this has one")));
			}
		};
		for (QAction *top : w.menuBar()->actions())
			if (top->menu()) walk(top->menu());
		QVERIFY(entries > 50);

		// some by hand, from Aegisub's own command files
		for (const char *name : {"edit/undo", "edit/line/copy", "subtitle/find", "grid/swap",
		                         "help/website", "app/about", "app/log", "screen/open"})
			QVERIFY2(!w.actionByName(name)->icon().isNull(), name);
		for (const char *name : {"edit/line/paste/over", "app/updates", "screen/zoom/100",
		                         "screen/reset_pan", "screen/detach"})
			if (QAction *a = w.actionByName(name)) QVERIFY2(a->icon().isNull(), name);
	}

	/// The window is shown first at its own size and then maximised, as main() does, and on the way
	/// the edit panel gets wide enough for the buttons to move up beside the margin boxes
	/// (subs_edit_box.cpp OnSize). Qt shows a moved widget a moment after the move, so the row they
	/// move into first measures itself without them; it has to hear when they are back, or it keeps
	/// the height it had without them and cuts the bottom off the buttons -- which is what the owner
	/// saw at every startup, until opening a project laid the panel out again.
	void theButtonsKeepTheirHeightWhenTheyMoveRows() {
		MainWindow w;
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QApplication::processEvents();

		auto *bold = w.findChild<QPushButton *>("boldButton");
		QVERIFY(bold);
		auto check = [&](const char *when) {
			QWidget *row = bold->parentWidget()->parentWidget()->parentWidget();
			QLayout *bar = w.editBar()->layout();
			int in_bar = -1;
			for (int i = 0; i < bar->count(); ++i)
				if (bar->itemAt(i)->widget() == row) in_bar = i;
			QVERIFY2(in_bar >= 0, when);
			QVERIFY2(row->height() >= bold->height(),
			         qPrintable(QString("%1: the row is %2 tall for buttons of %3")
			                        .arg(when).arg(row->height()).arg(bold->height())));
			QCOMPARE(bar->itemAt(in_bar)->sizeHint().height(), row->sizeHint().height());
		};
		check("at its own size");

		w.resize(2400, 1300);   // wide enough that the buttons join the margin boxes
		QApplication::processEvents();
		QTest::qWait(100);
		check("grown");

		w.resize(900, 700);     // and narrow enough that they drop to a row of their own again
		QApplication::processEvents();
		QTest::qWait(100);
		check("shrunk again");
	}

	/// The buttons are drawn whole, and in particular their bottom edge is there. A style draws the
	/// button inside its own square (Windows's keeps 2px all round), so what is painted is smaller
	/// than the button; what must not happen is a parent cutting a piece off, which is what the
	/// owner saw as a flat bottom edge with no border under it. So the button is painted twice: by
	/// itself, where no parent can reach it, and through the panel it stands in. The two must agree.
	void theButtonsAreDrawnWholeAtStartup() {
		MainWindow w;
		w.resize(1500, 820);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QApplication::processEvents();
		QTest::qWait(60);

		auto *bold = w.findChild<QPushButton *>("boldButton");
		QVERIFY(bold);
		QWidget *panel = w.editBar()->parentWidget();

		auto face = [](QImage const &drawn, QPoint at, QSize how_big, QRgb behind) {
			QRect painted;
			for (int y = 0; y < how_big.height(); ++y) {
				for (int x = 0; x < how_big.width(); ++x) {
					const QPoint pixel = at + QPoint(x, y);
					if (pixel.x() >= drawn.width() || pixel.y() >= drawn.height()) continue;
					if (drawn.pixel(pixel) != behind) painted |= QRect(x, y, 1, 1);
				}
			}
			return painted;
		};

		const QImage alone = bold->grab().toImage().convertToFormat(QImage::Format_ARGB32);
		const QImage through = panel->grab().toImage().convertToFormat(QImage::Format_ARGB32);
		const QPoint at = bold->mapTo(panel, QPoint(0, 0));
		const QRgb behind = through.pixel(at - QPoint(2, 0));
		const QRect by_itself = face(alone, QPoint(0, 0), bold->size(), behind);
		const QRect by_parents = face(through, at, bold->size(), behind);

		QVERIFY2(by_parents == by_itself,
		         qPrintable(QString("%1: by itself %2,%3 %4x%5, through the panel %6,%7 %8x%9")
		                        .arg(QApplication::style()->objectName())
		                        .arg(by_itself.x()).arg(by_itself.y())
		                        .arg(by_itself.width()).arg(by_itself.height())
		                        .arg(by_parents.x()).arg(by_parents.y())
		                        .arg(by_parents.width()).arg(by_parents.height())));
		// square in, square out: the style keeps the same border all round a square button
		QCOMPARE(by_parents.height(), by_parents.width());
		// and the row it stands in is tall enough to hold it
		QVERIFY2(bold->parentWidget()->height() >= bold->height(),
		         qPrintable(QString("row %1 tall for a button of %2")
		                        .arg(bold->parentWidget()->height()).arg(bold->height())));
	}

	void theEditButtonsLeaveRoomForTheirPictures() {
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));

		auto *bold = w.findChild<QPushButton *>("boldButton");
		QVERIFY(bold);
		QVERIFY(!bold->icon().isNull());
		for (const QString &name : QStyleFactory::keys()) {
			// Qt's macOS style draws through AppKit and needs the cocoa platform;
			// under offscreen it crashes, so it's only checked where it can run.
			if (name.compare("macOS", Qt::CaseInsensitive) == 0 && QGuiApplication::platformName() != "cocoa")
				continue;
			QStyle *style = QStyleFactory::create(name);
			if (!style) continue;
			style->setParent(&w);
			bold->setStyle(style);
			for (int size : {16, 32}) {
				w.editBar()->SetIconSize(size);
				QApplication::processEvents();
				QStyleOptionButton how;
				how.initFrom(bold);
				how.rect = QRect(0, 0, bold->width(), bold->height());
				how.icon = bold->icon();
				how.iconSize = QSize(size, size);
				const QRect room = style->subElementRect(QStyle::SE_PushButtonContents, &how, bold);
				QVERIFY2(room.width() >= size && room.height() >= size,
				         qPrintable(QString("%1 at %2: a button of %3x%4 leaves %5x%6 inside")
				                        .arg(name).arg(size).arg(bold->width()).arg(bold->height())
				                        .arg(room.width()).arg(room.height())));
				QCOMPARE(bold->width(), bold->height());
			}
		}
		bold->setStyle(nullptr);
		w.editBar()->SetIconSize(16);
	}

	void theEditBarFollowsItsOwnIconSize() {
		// Suble's own setting, under Aegisub's one for the toolbar: the edit box's buttons wear their
		// pictures at this size, and the buttons are as wide as the pictures they hold. Aegisub draws
		// those at 16 and offers no say over it, which is where this starts.
		QSettings().setValue("app/edit_bar_icon_size", 24);
		auto restore = qScopeGuard([] { QSettings().remove("app/edit_bar_icon_size"); });
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 600, 850)));
		QApplication::processEvents();
		QTest::qWait(60);

		auto *bold = w.findChild<QPushButton *>("boldButton");
		auto *tick = w.findChild<QPushButton *>("nextLineButton");
		QVERIFY(bold && tick);
		QCOMPARE(bold->iconSize(), QSize(24, 24));
		QCOMPARE(tick->iconSize(), QSize(24, 24));
		// square, and all of a size, as Aegisub's buttons are
		QCOMPARE(bold->width(), bold->height());
		QCOMPARE(tick->size(), bold->size());
		const int was = bold->width();

		QWidget *panel = w.editBar()->parentWidget();
		const int panel_was = panel->width();
		const QSize row_was = bold->parentWidget()->size();

		w.SetEditBarIconSize(40);
		QApplication::processEvents();
		QTest::qWait(60);
		QCOMPARE(bold->iconSize(), QSize(40, 40));
		// the row the buttons stand in grows with them rather than cutting them off
		QVERIFY2(bold->parentWidget()->height() >= bold->height(),
		         qPrintable(QString("row %1 tall for a button of %2, was %3")
		                        .arg(bold->parentWidget()->height()).arg(bold->height())
		                        .arg(row_was.height())));
		// and the panel keeps the room it had: the picture gives way, rather than the panel being
		// squeezed to nothing for the sake of the pane the picture was last given
		QVERIFY2(panel->width() >= panel_was - 2,
		         qPrintable(QString("panel %1 wide, was %2").arg(panel->width()).arg(panel_was)));
		QCOMPARE(w.findChild<QPushButton *>("primaryColourButton")->iconSize(), QSize(40, 40));
		QVERIFY2(bold->minimumWidth() > was, "a button is as wide as the picture it holds");
		QCOMPARE(bold->minimumWidth(), bold->minimumHeight());
		QCOMPARE(QSettings().value("app/edit_bar_icon_size").toInt(), 40);
		// and the main toolbar keeps its own size, which is Aegisub's setting and not this one
		QToolBar *bar = w.findChild<QToolBar *>("mainToolBar");
		QVERIFY(bar && bar->iconSize() == QSize(16, 16));
	}

	void theOrgModeButtonShowsWhichModeItIsOn() {
		// Aegisub gives each \org mode its own picture; the one button that cycles through them wears
		// the picture of the mode it is on.
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 600, 850)));
		QApplication::processEvents();

		QAction *org = w.actionByName("visual/persp/orgmode");
		QVERIFY(org);
		auto picture = [&] { return org->icon().pixmap(QSize(24, 24)).toImage(); };
		const QImage first = picture();
		org->trigger();
		QApplication::processEvents();
		const QImage second = picture();
		QVERIFY(second != first);
		org->trigger();
		QApplication::processEvents();
		QVERIFY(picture() != second);
		org->trigger();   // and round again to where it started
		QApplication::processEvents();
		QCOMPARE(picture(), first);
	}

	void theToolbarFollowsTheIconSizeSetting() {
		// Aegisub's "App/Toolbar Icon Size", which its toolbars take up as soon as it changes.
		QSettings().setValue("app/toolbar_icon_size", 32);
		auto restore = qScopeGuard([] { QSettings().remove("app/toolbar_icon_size"); });
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QApplication::processEvents();
		QToolBar *bar = w.findChild<QToolBar *>("mainToolBar");
		QVERIFY(bar);
		QCOMPARE(bar->iconSize(), QSize(32, 32));

		w.SetToolbarIconSize(48);
		QApplication::processEvents();
		QCOMPARE(bar->iconSize(), QSize(48, 48));
		QCOMPARE(QSettings().value("app/toolbar_icon_size").toInt(), 48);
	}

	void detachedScreenAtItsLargestGivesTheZoomToThePicture() {
		// A window that has all the height the desktop will give it cannot show a taller picture, so
		// the picture takes the zoom and pans. The window narrowing to the picture's new width at the
		// same time is not the window giving anything -- what the picture is short of is height -- and
		// neither is the scroll bar that comes and goes with the zoom, which moves the room about by
		// itself. Both of those had the picture put back to a fit it had never left.
		QSettings().setValue("screen/detached/enabled", false);
		QSettings().setValue("screen/fit_widest", false);
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1000, 700);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 600, 850)));   // taller than it is wide, as a page is
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(QTest::qWaitForWindowExposed(window));

		// as a desktop leaves a maximised window: filling what it has, and unable to grow
		const QRect area = window->screen()->availableGeometry();
		const QSize most(std::min(1028, area.width()), std::min(749, area.height()));
		window->move(area.topLeft());
		window->resize(most);
		window->setMaximumSize(most);
		QTest::qWait(80);
		const int tall = w.screen()->PageRect(0).height();
		const int high = window->height();

		w.actionByName("screen/zoom/in")->trigger();
		QTest::qWait(60);
		QVERIFY2(w.screen()->PageRect(0).height() > tall,
		         qPrintable(QString("picture %1 tall, was %2, in a window %3 tall of %4")
		                        .arg(w.screen()->PageRect(0).height()).arg(tall)
		                        .arg(window->height()).arg(high)));
		QCOMPARE(window->height(), high);   // the window had no height to give
		QVERIFY(w.screen()->verticalScrollBar()->maximum() > 0);   // so the picture pans
	}

	void detachedScreenSizesItselfFromTheWidestPage() {
		// "Aligning the widest image to the screen" governs the detached window as well: its size at a
		// zoom, and the zoom it works out from its own size, both come from the widest page, as the
		// docked screen's do (FitScale works from WidestPage). So the window keeps one width through
		// all the pages and a narrower page sits in it, rather than the window jumping about as the
		// pages go by.
		QSettings().setValue("screen/detached/enabled", false);
		QSettings().setValue("screen/fit_widest", true);
		auto restore = qScopeGuard([] { QSettings().setValue("screen/fit_widest", false); });
		QTemporaryDir dir;
		QStringList pages;
		auto write = [&](int i, int pw, int ph) {
			QImage img(pw, ph, QImage::Format_RGB32);
			img.fill(Qt::white);
			const QString path = dir.filePath(QString("page%1.png").arg(i, 2, 10, QChar('0')));
			QVERIFY(img.save(path));
			pages << path;
		};
		write(1, 600, 850);     // the page the window opens on
		write(2, 1000, 850);    // and the widest of them
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(pages));
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(QTest::qWaitForWindowExposed(window));
		QTest::qWait(50);

		auto fits_widest = [&] {
			return std::abs(w.screen()->Scale() - double(w.screen()->viewport()->width()) / 1000) < 0.01;
		};
		// the window's zoom is the widest page's fit, so the page on show stops short of the sides
		QVERIFY2(fits_widest(), qPrintable(QString("zoom %1 in a viewport of %2")
		                                       .arg(w.screen()->Scale())
		                                       .arg(w.screen()->viewport()->width())));
		QVERIFY(w.screen()->PageRect(0).width() < w.screen()->viewport()->width() - 2);
		window->resize(900, 700);
		QApplication::processEvents();
		QVERIFY(fits_widest());

		// and a zoom sizes the window to the widest page at that zoom, not to the page on show
		w.actionByName("screen/zoom/50")->trigger();
		QTest::qWait(60);
		QVERIFY2(std::abs(w.screen()->viewport()->width() - 500) <= 2,
		         qPrintable(QString("viewport %1 at 50%% of the widest 1000")
		                        .arg(w.screen()->viewport()->width())));
		QVERIFY(std::abs(w.screen()->Scale() - 0.5) < 0.02);
		QCOMPARE(w.screen()->PageRect(0).width(), 300);   // the narrow page at that same zoom

		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().setValue("screen/detached/enabled", false);
	}

	void detachedScreenZoomsPastAWindowThatCannotGrow() {
		// A zoom asks the window for the room it needs, but a window that is already as large as it can
		// be -- maximised, or as large as the desktop will have it -- cannot give it. The zoom is not
		// thrown away for that: the picture runs past the window and scrolls, as the docked picture runs
		// past its pane, and Reset Screen Pan hands it back to the window.
		QSettings().setValue("screen/detached/enabled", false);
		QSettings().setValue("screen/fit_widest", false);   // the whole page fitted in, as Aegisub letterboxes
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 600, 850)));
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(QTest::qWaitForWindowExposed(window));
		window->setMaximumSize(700, 650);
		window->resize(700, 650);
		QApplication::processEvents();
		const double fitted = w.screen()->Scale();
		QVERIFY(fitted < 1.0);

		w.actionByName("screen/zoom/200")->trigger();
		QApplication::processEvents();
		QCOMPARE(w.screen()->Scale(), 2.0);
		QCOMPARE(w.zoomBox()->currentText(), QString("200%"));
		QVERIFY(w.screen()->horizontalScrollBar()->maximum() > 0);   // and it scrolls to the rest

		// the resize the desktop sends back for this very zoom arrives once it has thought about it,
		// and that must not undo the zoom
		QTest::qWait(80);
		QCOMPARE(w.screen()->Scale(), 2.0);

		// but a window the person resizes takes the picture back into its own hands
		window->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
		window->resize(860, 760);
		QTest::qWait(40);
		QVERIFY(std::abs(w.screen()->Scale() -
		                 std::min(double(w.screen()->viewport()->width()) / 600,
		                          double(w.screen()->viewport()->height()) / 850)) < 0.01);
		window->setMaximumSize(700, 650);
		window->resize(700, 650);
		QTest::qWait(40);
		w.actionByName("screen/zoom/200")->trigger();
		QTest::qWait(40);
		QCOMPARE(w.screen()->Scale(), 2.0);

		w.actionByName("screen/reset_pan")->trigger();
		QApplication::processEvents();
		QVERIFY(std::abs(w.screen()->Scale() -
		                 std::min(double(w.screen()->viewport()->width()) / 600,
		                          double(w.screen()->viewport()->height()) / 850)) < 0.01);

		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().setValue("screen/detached/enabled", false);
	}

	void detachedScreenOpensWhereItFitsOnTheDisplay() {
		// Aegisub's PersistLocation puts the window back where it was left, but brings the top left
		// corner onto the display first and the bottom right one after it, as far as that does not push
		// the top left one off again. A window wider than the display -- which a zoom can ask for --
		// therefore opens at the display's own top left corner.
		QSettings().setValue("screen/detached/enabled", false);
		QTemporaryDir dir;
		const QRect area = QGuiApplication::primaryScreen()->availableGeometry();
		QSettings().setValue("screen/detached/last_x", area.x() + area.width() - 60);
		QSettings().setValue("screen/detached/last_y", area.y() + area.height() - 40);
		MainWindow w;
		w.resize(1200, 800);
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 1, 600, 850)));
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(window);
		// it was left hanging off the bottom right, so it is pulled back in
		QVERIFY(window->x() >= area.x() && window->y() >= area.y());   // the top left corner is on
		// and the bottom right one too, as far as the window fits the display at all
		if (window->width() <= area.width()) QVERIFY(window->x() + window->width() <= area.right() + 1);
		if (window->height() <= area.height()) QVERIFY(window->y() + window->height() <= area.bottom() + 1);

		// with no place saved yet it opens on the window it belongs to, as Aegisub centres it there
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QSettings().remove("screen/detached/last_x");
		QSettings().remove("screen/detached/last_y");
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		window = w.detachedScreen();
		QVERIFY(window);
		// near enough the middle: the window is placed before the desktop has drawn a frame round it,
		// so the frame's own width shifts it a little
		const QPoint off = window->geometry().center() - w.frameGeometry().center();
		QVERIFY(std::abs(off.x()) <= 60 && std::abs(off.y()) <= 60);

		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().remove("screen/detached/last_x");
		QSettings().remove("screen/detached/last_y");
		QSettings().setValue("screen/detached/enabled", false);
	}

	void detachedScreenZoomsDownInAWindowThatCannotShrink() {
		// A window as large as the display will have it, or as small as what sits under the picture
		// allows, cannot be sized for a zoom -- and that must not leave the zoom box dead: the picture
		// takes the zoom, smaller than the window. Nor may the window be made taller than the display
		// for a zoom, or its own bottom -- the seek bar, the zoom box -- goes off the screen.
		QSettings().setValue("screen/detached/enabled", false);
		QSettings().setValue("screen/fit_widest", true);
		auto restore = qScopeGuard([] { QSettings().setValue("screen/fit_widest", false); });
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1400, 900);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 1600, 2200)));   // a page far taller than it is wide
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(QTest::qWaitForWindowExposed(window));
		QTest::qWait(50);

		const QRect area = window->screen()->availableGeometry();
		window->move(area.topLeft());
		window->resize(area.size());
		window->setMaximumSize(area.size());   // as good as maximised: it cannot grow
		QTest::qWait(50);

		int was = w.screen()->PageRect(0).width();
		for (int i = 0; i < 3; ++i) {
			w.actionByName("screen/zoom/out")->trigger();
			QTest::qWait(40);
			const int now = w.screen()->PageRect(0).width();
			QVERIFY2(now < was, "a zoom out must make the picture smaller, window or no window");
			was = now;
			QVERIFY(window->height() <= area.height());   // and the window stays on the display
			QVERIFY(window->y() + window->height() <= area.bottom() + 2);
		}
		w.actionByName("screen/zoom/in")->trigger();
		QTest::qWait(40);
		QVERIFY(w.screen()->PageRect(0).width() > was);

		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().setValue("screen/detached/enabled", false);
	}

	void zoomStepsLeaveAZoomTheWindowWorkedOut() {
		// The detached screen's zoom comes from the room the window gives the picture, so it sits a
		// hair off a step -- 37.54%, not 37.5%. A step from it has to leave it rather than round back
		// onto the step below it, or the wheel holds the picture at that one size for ever.
		QSettings().setValue("screen/detached/enabled", false);
		QSettings().setValue("screen/fit_widest", true);
		auto restore = qScopeGuard([] { QSettings().setValue("screen/fit_widest", false); });
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1300, 820);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 1340, 1900)));
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(QTest::qWaitForWindowExposed(window));
		const QRect area = window->screen()->availableGeometry();
		window->move(area.topLeft());
		window->resize(area.size());
		QTest::qWait(60);

		QWheelEvent down(QPointF(10, 10), w.zoomBox()->mapToGlobal(QPointF(10, 10)), QPoint(),
		                 QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
		double was = w.screen()->Scale();
		for (int i = 0; i < 3; ++i) {
			QApplication::sendEvent(w.zoomBox(), &down);
			QTest::qWait(40);
			QVERIFY2(w.screen()->Scale() < was - 0.01, "every wheel step down must make it smaller");
			was = w.screen()->Scale();
			// and the window stays reachable: its top left corner is on the display, whatever its
			// height, since a zoom may ask for a window taller than the display
			QVERIFY(window->x() >= area.x() - 8 && window->y() >= area.y() - 8);
		}
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().setValue("screen/detached/enabled", false);
	}

	void detachedScreenFitsTheWidestPageWhenThatIsTheSetting() {
		// "Aligning the widest image to the screen automatically" governs the detached screen as well:
		// with it on the page's width fills the window and the page scrolls below, as it does docked.
		// With it off the whole page is fitted in, the way Aegisub letterboxes its frame.
		QSettings().setValue("screen/detached/enabled", false);
		QSettings().setValue("screen/fit_widest", true);
		auto restore = qScopeGuard([] { QSettings().setValue("screen/fit_widest", false); });
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 600, 1700)));   // a page far taller than it is wide
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(QTest::qWaitForWindowExposed(window));
		QTest::qWait(50);

		// the page fills the window's width, whatever its height does
		window->resize(700, 500);
		QApplication::processEvents();
		auto fills_width = [&] {
			return std::abs(w.screen()->PageRect(0).width() - w.screen()->viewport()->width()) <= 2;
		};
		QVERIFY(fills_width());
		window->resize(900, 500);
		QApplication::processEvents();
		QVERIFY(fills_width());
		QVERIFY(w.screen()->verticalScrollBar()->maximum() > 0);   // and the rest of it scrolls

		// A window that cannot grow -- maximised, or as large as the desktop will have it -- does not
		// stop the fit either: a zoom it can hold still fills the window's width with the page.
		window->setMaximumSize(window->size());
		const int pinned = w.screen()->viewport()->width();
		w.actionByName("screen/zoom/out")->trigger();
		QTest::qWait(40);
		QVERIFY2(fills_width(), qPrintable(QString("picture %1 in a window of %2")
		                                       .arg(w.screen()->PageRect(0).width())
		                                       .arg(w.screen()->viewport()->width())));
		// and a zoom it has no more room for runs past it, as it does docked past a full pane: the
		// first step takes the window back out to the size it is pinned at, and from there the window
		// has nothing left to give and the picture takes the zoom
		w.actionByName("screen/zoom/200")->trigger();
		QTest::qWait(40);
		w.actionByName("screen/zoom/200")->trigger();
		QTest::qWait(40);
		QVERIFY2(w.screen()->PageRect(0).width() > pinned,
		         qPrintable(QString("picture %1 in a pinned window of %2")
		                        .arg(w.screen()->PageRect(0).width()).arg(pinned)));
		w.actionByName("screen/reset_pan")->trigger();
		QTest::qWait(40);
		QVERIFY(fills_width());
		window->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);

		// with the setting off it is the whole page that is fitted, so the shorter side decides
		QSettings().setValue("screen/fit_widest", false);
		window->resize(900, 520);
		QApplication::processEvents();
		QVERIFY(!fills_width());
		QVERIFY(std::abs(w.screen()->PageRect(0).height() - w.screen()->viewport()->height()) <= 2);

		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().setValue("screen/detached/enabled", false);
	}

	void detachedScreenFillsItsWindow() {
		// Aegisub's detached display is in "free size" mode: it fills the window and what is in it is
		// scaled to the room there is, so a larger window shows a larger picture. Docked it is the other
		// way about: the picture keeps its size and the panes around it give way.
		QSettings().setValue("screen/detached/enabled", false);
		QSettings().setValue("screen/fit_widest", false);   // the whole page fitted in, as Aegisub letterboxes
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 600, 850)));
		QApplication::processEvents();
		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QDialog *window = w.detachedScreen();
		QVERIFY(QTest::qWaitForWindowExposed(window));
		QTest::qWait(50);
		// What the window opens at is a size Suble asks the desktop for, and a desktop need not give
		// it: that is detachedScreenNeverOpensLargerThanTheDisplay's business, which asks only what
		// holds whatever the desktop does. From here on the window is sized by the test itself.
		auto fits = [&] {   // the whole page is in the window, the shorter side deciding
			const double want = std::min(double(w.screen()->viewport()->width()) / 600,
			                             double(w.screen()->viewport()->height()) / 850);
			return std::abs(w.screen()->Scale() - want) < 0.01;
		};
		QVERIFY(fits());

		const double first = w.screen()->Scale();
		window->resize(1000, 700);
		QApplication::processEvents();
		QVERIFY(w.screen()->Scale() > first);   // a wider window, a larger picture
		QVERIFY(fits());
		// and the zoom box says what the window makes it, as Aegisub writes `windowZoomValue` there
		QCOMPARE(w.zoomBox()->currentText(),
		         QString("%1%").arg(std::round(w.screen()->Scale() * 1000) / 10));
		// a taller window alone makes it larger too, since the page is fitted both ways
		const double wide = w.screen()->Scale();
		window->resize(1000, 1100);
		QApplication::processEvents();
		QVERIFY(w.screen()->Scale() > wide);
		QVERIFY(fits());
		window->resize(320, 420);
		QApplication::processEvents();
		QVERIFY(w.screen()->Scale() < first);
		QVERIFY(fits());

		// What a zoom does to the window, and to a picture the window cannot hold, is
		// detachedScreenZoomsPastAWindowThatCannotGrow's business: it pins the window itself, so no
		// desktop decides the answer.

		// A picture the person has zoomed themselves is left as it is, which is what Aegisub keeps
		// when a content zoom is active (`preserveContentSize`)
		QWidget *view = w.screen()->viewport();
		QWheelEvent zoom(QPointF(20, 20), view->mapToGlobal(QPointF(20, 20)), QPoint(), QPoint(0, 120),
		                 Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
		QApplication::sendEvent(view, &zoom);
		QApplication::processEvents();
		const double by_hand = w.screen()->Scale();
		window->resize(700, 500);
		QApplication::processEvents();
		QVERIFY(std::abs(w.screen()->Scale() - by_hand) < 0.001);

		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().setValue("screen/detached/enabled", false);
	}

	void detachedScreenLeavesItsHeightToTheGrid() {
		// In Aegisub the grid is the only one of the three with a proportion, so the height the video
		// gives up when it is detached goes to the grid, not to the edit box.
		QSettings().setValue("screen/detached/enabled", false);
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 600, 850)));
		QApplication::processEvents();
		const QList<int> docked = w.rightSplitter()->sizes();

		w.actionByName("screen/detach")->trigger();
		QApplication::processEvents();
		QWidget *panel = w.topSplitter()->widget(0);
		const int wants = panel->sizeHint().height();
		const QList<int> apart = w.rightSplitter()->sizes();
		QVERIFY(std::abs(apart.value(0) - wants) <= 2);              // the edit panel asks for no more
		QVERIFY(apart.value(1) > docked.value(1) + 100);             // and the grid has the rest
		QCOMPARE(apart.value(0) + apart.value(1), docked.value(0) + docked.value(1));

		w.actionByName("screen/detach")->trigger();                  // and back as it was
		QApplication::processEvents();
		QCOMPARE(w.rightSplitter()->sizes(), docked);
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().setValue("screen/detached/enabled", false);
	}

	void detachScreenGivesItAWindowOfItsOwn() {
		QSettings().setValue("screen/detached/enabled", false);
		QTemporaryDir dir;
		MainWindow w;
		w.resize(1200, 800);
		w.show();
		QVERIFY(QTest::qWaitForWindowExposed(&w));
		QAction *detach = w.actionByName("screen/detach");
		QVERIFY(!detach->isEnabled());   // Aegisub's video/detach wants a video open
		const QString file = WriteAss(dir);
		QVERIFY(w.OpenFile(file));
		QVERIFY(w.OpenImages(WriteImages(dir, 2, 300, 1200)));
		QApplication::processEvents();
		QVERIFY(detach->isEnabled());
		QVERIFY(detach->isCheckable());
		QVERIFY(!detach->isChecked());
		QWidget *inside = w.screen()->window();
		QCOMPARE(inside, static_cast<QWidget *>(&w));

		detach->trigger();
		QApplication::processEvents();
		QVERIFY(w.ScreenIsDetached());
		QVERIFY(detach->isChecked());
		QDialog *window = w.detachedScreen();
		QVERIFY(window != nullptr);
		// Aegisub names the window after what it shows ("Video: <file name>"); Suble's screen shows the
		// project's pages, so it carries the name the main window carries
		QVERIFY(window->windowTitle().startsWith("Screen: "));
		QVERIFY(w.windowTitle().startsWith(window->windowTitle().mid(8)));
		// and its hotkeys answer there too, which Qt does by the window's own list of actions
		QVERIFY(window->actions().contains(w.actionByName("visual/perspective")));
		QVERIFY(window->actions().contains(w.actionByName("subtitle/save")));
		QVERIFY(QTest::qWaitForWindowExposed(window));
		window->activateWindow();
		if (QTest::qWaitForWindowActive(window)) {   // a key only reaches the window the desktop gives it to
			QTest::keyClick(window, Qt::Key_G);
			QApplication::processEvents();
			QVERIFY(w.actionByName("visual/perspective")->isChecked());
		}
		// and it can be made smaller than the screen inside it asks for, as Aegisub's can
		window->resize(120, 90);
		QApplication::processEvents();
		QVERIFY(window->width() < 300 && window->height() < 300);
		QCOMPARE(w.screen()->window(), static_cast<QWidget *>(window));   // the screen moved over
		QVERIFY(w.screen()->isVisible());
		QCOMPARE(w.editBox()->window(), static_cast<QWidget *>(&w));      // the rest stays
		// the screen still works: the page spin follows the pages
		QCOMPARE(w.screen()->PageCount(), size_t(2));

		// closing the window brings it back
		window->close();
		QApplication::processEvents();
		QVERIFY(!w.ScreenIsDetached());
		QVERIFY(!detach->isChecked());
		QCOMPARE(w.screen()->window(), static_cast<QWidget *>(&w));
		QVERIFY(w.screen()->isVisible());
		// and the entry detaches it again
		detach->trigger();
		QApplication::processEvents();
		QVERIFY(w.ScreenIsDetached());
		detach->trigger();   // the entry also brings it back
		QApplication::processEvents();
		QVERIFY(!w.ScreenIsDetached());
		QCOMPARE(w.screen()->window(), static_cast<QWidget *>(&w));
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QSettings().setValue("screen/detached/enabled", false);
	}

	void detachedScreenOutlivesTheImagesAndTheSession() {
		// Aegisub keeps `Video/Detached/Enabled` in its config: closing the video takes the window away
		// but leaves the setting on, opening another video detaches it again by itself, and the next
		// run of the program starts detached.
		QSettings().setValue("screen/detached/enabled", false);
		QTemporaryDir dir;
		const QStringList images = WriteImages(dir, 2, 300, 1200);
		{
			MainWindow w;
			w.resize(1200, 800);
			QVERIFY(w.OpenFile(WriteAss(dir)));
			QVERIFY(w.OpenImages(images));
			QApplication::processEvents();
			w.actionByName("screen/detach")->trigger();
			QApplication::processEvents();
			QVERIFY(w.ScreenIsDetached());
			QVERIFY(QSettings().value("screen/detached/enabled").toBool());

			// closing the images folds the window away but still means to detach
			w.actionByName("screen/close")->trigger();
			QApplication::processEvents();
			QVERIFY(!w.ScreenIsDetached());
			QVERIFY(!w.actionByName("screen/detach")->isEnabled());
			QVERIFY(w.ScreenDetachWanted());
			QCOMPARE(w.screen()->window(), static_cast<QWidget *>(&w));

			// and opening images again puts it back in its own window
			QVERIFY(w.OpenImages(images));
			QApplication::processEvents();
			QVERIFY(w.ScreenIsDetached());
			QVERIFY(w.actionByName("screen/detach")->isChecked());

			// where the window is left is written out, as Aegisub's PersistLocation writes it
			QDialog *window = w.detachedScreen();
			window->move(140, 90);
			QApplication::processEvents();
			const QPoint left_at = window->pos();
			w.actionByName("screen/detach")->trigger();
			QApplication::processEvents();
			QCOMPARE(QSettings().value("screen/detached/last_x").toInt(), left_at.x());
			QCOMPARE(QSettings().value("screen/detached/last_y").toInt(), left_at.y());
			QVERIFY(!QSettings().value("screen/detached/maximized").toBool());
			w.actionByName("screen/detach")->trigger();   // and it opens there again
			QApplication::processEvents();
			QVERIFY(w.ScreenIsDetached());
			QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		}
		// a fresh window starts detached as soon as it has something to show
		{
			MainWindow w;
			w.resize(1200, 800);
			QVERIFY(w.ScreenDetachWanted());
			QVERIFY(!w.ScreenIsDetached());   // nothing to show yet
			QVERIFY(w.OpenFile(WriteAss(dir)));
			QVERIFY(w.OpenImages(images));
			QApplication::processEvents();
			QVERIFY(w.ScreenIsDetached());
			w.actionByName("screen/detach")->trigger();   // and off again, which the setting remembers
			QApplication::processEvents();
			QVERIFY(!w.ScreenDetachWanted());
			QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		}
		QVERIFY(!QSettings().value("screen/detached/enabled").toBool());
	}

	void stylingAssistantFollowsAegisub() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssTwoStyles(dir)));
		suble::Document &doc = w.document();
		doc.SetSelection({0}, 0);
		auto *a = dynamic_cast<suble_qt::StylingAssistantDialog *>(w.StylingAssistant());
		QVERIFY(a != nullptr);
		QVERIFY(!a->isModal());
		QCOMPARE(a->windowTitle(), QString("Styling Assistant"));
		// the window can be pulled small
		QVERIFY2(a->minimumSizeHint().height() <= 420, qPrintable(QString::number(a->minimumSizeHint().height())));
		QVERIFY(a->minimumSizeHint().width() <= 460);
		QCOMPARE(w.StylingAssistant(), static_cast<QDialog *>(a));   // the open one is raised

		// it shows the active line, its style and the styles of the script
		QCOMPARE(a->currentLine()->toPlainText(), QString("Hello"));
		QCOMPARE(a->styleEdit()->text(), QString("Default"));
		QCOMPARE(a->styleList()->count(), 2);
		QCOMPARE(a->styleList()->item(1)->text(), QString("Shout"));

		// the name box completes what is typed, as in Aegisub
		a->styleEdit()->clear();
		QTest::keyClicks(a->styleEdit(), "sh");
		QCOMPARE(a->styleEdit()->text(), QString("Shout"));
		QCOMPARE(a->styleEdit()->selectedText(), QString("out"));

		// Enter gives the line the style and steps to the next one
		doc.SetSelection({0}, 0);
		a->styleEdit()->setText("Shout");
		QTest::keyClick(a, Qt::Key_Return);
		QCOMPARE(LineText(doc, 0), QString("Hello"));
		QVERIFY(QString::fromStdString(doc.ScriptText()).contains(",Shout,,0,0,0,,Hello"));
		QCOMPARE(doc.ActiveRow(), 1);
		QCOMPARE(QString::fromStdString(doc.UndoDescription()), QString("styling assistant"));
		// F8 only applies it (Aegisub's "Preview changes")
		a->styleEdit()->setText("Shout");
		QTest::keyClick(a, Qt::Key_F8);
		QCOMPARE(doc.ActiveRow(), 1);
		QVERIFY(QString::fromStdString(doc.ScriptText()).contains(",Shout,,0,0,0,,World"));
		// a name that is not a style changes nothing
		doc.SetSelection({0}, 0);
		a->styleEdit()->setText("Nothing");
		QTest::keyClick(a, Qt::Key_F8);
		QVERIFY(QString::fromStdString(doc.ScriptText()).contains(",Shout,,0,0,0,,Hello"));
		// the arrows step through the lines
		QTest::keyClick(a, Qt::Key_Down);
		QCOMPARE(doc.ActiveRow(), 1);
		QTest::keyClick(a, Qt::Key_Up);
		QCOMPARE(doc.ActiveRow(), 0);
		// clicking a style applies it, double-clicking also steps on
		Q_EMIT a->styleList()->itemClicked(a->styleList()->item(0));
		QCOMPARE(doc.ActiveRow(), 0);
		QVERIFY(QString::fromStdString(doc.ScriptText()).contains(",Default,,0,0,0,,Hello"));
		Q_EMIT a->styleList()->itemDoubleClicked(a->styleList()->item(0));
		QCOMPARE(doc.ActiveRow(), 1);
		a->close();
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}

	void translationAssistantFollowsAegisub() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssWithTags(dir, "one{\\b1}two")));
		suble::Document &doc = w.document();
		doc.SetSelection({0}, 0);
		auto *t = dynamic_cast<suble_qt::TranslationAssistantDialog *>(w.TranslationAssistant());
		QVERIFY(t != nullptr);
		QVERIFY(t->HasWork());
		QCOMPARE(t->windowTitle(), QString("Translation Assistant"));
		// small enough to sit beside the window; Fusion, which dark mode uses, is a little taller
		QVERIFY2(t->minimumSizeHint().height() <= 520, qPrintable(QString::number(t->minimumSizeHint().height())));
		QVERIFY(t->minimumSizeHint().width() <= 400);
		QVERIFY(!t->isModal());
		// the whole line is shown, the first text block is the one being translated
		QCOMPARE(t->original()->toPlainText(), QString("one{\\b1}two"));
		QCOMPARE(t->BlockText(), QString("one"));
		QCOMPARE(t->lineNumber()->text(), QString("Current line: 1/1"));
		// Aegisub's "Enable preview" checkbox, and a button that goes to the page now
		QCOMPARE(t->previewBox()->text(), QString("Enable &preview"));
		QVERIFY(t->previewBox()->isChecked());
		QVERIFY(t->goButton() != nullptr);
		int went = 0;
		t->on_show_line = [&](int) { ++went; };
		t->goButton()->click();
		QCOMPARE(went, 1);
		// the text uses the colours of the theme, with the block being translated marked
		auto colour_at = [&](int position) {
			QTextCursor c(t->original()->document());
			c.setPosition(position + 1);
			return c.charFormat().foreground().color();
		};
		const QColor text_colour = t->original()->palette().color(QPalette::Text);
		QVERIFY(colour_at(0) != text_colour);   // "one" is the block being translated, so it is marked
		QCOMPARE(colour_at(5), text_colour);    // the tag block keeps the normal text colour

		// Insert puts the original in the box
		QTest::keyClick(t, Qt::Key_Insert);
		QCOMPARE(t->translation()->toPlainText(), QString("one"));
		t->translation()->clear();

		// F8 replaces the block and stays (Aegisub's "Preview changes"); the tags are left alone
		t->translation()->setPlainText("egy");
		QTest::keyClick(t, Qt::Key_F8);
		QCOMPARE(LineText(doc, 0), QString("egy{\\b1}two"));
		QCOMPARE(QString::fromStdString(doc.UndoDescription()), QString("translation assistant"));
		QCOMPARE(t->BlockText(), QString("egy"));
		// Enter moves on to the next text block
		t->translation()->setPlainText("ketto");
		QTest::keyClick(t, Qt::Key_Return);
		QCOMPARE(LineText(doc, 0), QString("ketto{\\b1}two"));
		QCOMPARE(t->BlockText(), QString("two"));
		// line breaks in the translation become \N, as in Aegisub
		t->translation()->setPlainText("a\nb");
		QTest::keyClick(t, Qt::Key_F8);
		QCOMPARE(LineText(doc, 0), QString("ketto{\\b1}a\\Nb"));
		// Shift+Enter puts \N in the box instead of committing; Enter always accepts
		const QString before = LineText(doc, 0);
		t->translation()->setPlainText("x");
		t->translation()->moveCursor(QTextCursor::End);
		QTest::keyClick(t->translation(), Qt::Key_Return, Qt::ShiftModifier);
		QCOMPARE(LineText(doc, 0), before);
		QCOMPARE(t->translation()->toPlainText(), QString("x\\N"));
		QVERIFY(!t->translation()->toPlainText().contains('\n'));
		// the up arrow goes back to the first block
		QTest::keyClick(t, Qt::Key_Up);
		QCOMPARE(t->BlockText(), QString("ketto"));
		// at the end it says there is no more to translate
		QStringList said;
		t->on_message = [&](QString const &m) { said << m; };
		QTest::keyClick(t, Qt::Key_Down);
		t->translation()->setPlainText("last");
		QTest::keyClick(t, Qt::Key_Return);
		QCOMPARE(said.size(), 1);
		QVERIFY(said[0].contains("No more lines"));
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

		// a script without text to translate: Aegisub says so and opens nothing
		// (the dialog is checked on its own, because the main window answers with a modal message box)
		MainWindow empty;
		QVERIFY(empty.OpenFile(WriteAssWithTags(dir, "{\\b1}")));
		empty.document().SetSelection({0}, 0);
		suble_qt::TranslationAssistantDialog nothing(empty.document());
		QVERIFY(!nothing.HasWork());
	}

	void attachmentsDialogFollowsAegisub() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		// two files to attach
		auto write = [&](QString const &name, int size) {
			const QString path = dir.filePath(name);
			QFile f(path);
			f.open(QIODevice::WriteOnly);
			f.write(QByteArray(size, 'x'));
			return path;
		};
		const QString font = write("face.ttf", 50), picture = write("art.bmp", 120);

		// Aegisub has the button between Script Properties and the Fonts Collector
		QStringList toolbar;
		for (QAction *a : w.findChild<QToolBar *>()->actions())
			if (!a->isSeparator()) toolbar << a->objectName();
		const int script = toolbar.indexOf("subtitle/properties");
		QVERIFY2(script >= 0, qPrintable(toolbar.join(",")));
		QCOMPARE(toolbar.value(script + 1), QString("subtitle/attachment"));
		QCOMPARE(toolbar.value(script + 2), QString("tool/font_collector"));

		suble_qt::AttachmentsDialog d(w.document());
		QCOMPARE(d.windowTitle(), QString("Attachment List"));
		QCOMPARE(d.list()->topLevelItemCount(), 0);
		QVERIFY(!d.extractButton()->isEnabled());
		QVERIFY(!d.deleteButton()->isEnabled());

		d.pick_files = [&](bool fonts) { return QStringList{fonts ? font : picture}; };
		d.attachFontButton()->click();
		d.attachGraphicsButton()->click();
		QCOMPARE(d.list()->topLevelItemCount(), 2);
		// a font keeps the SSA name mangling in the list, as in Aegisub
		QCOMPARE(d.list()->topLevelItem(0)->text(0), QString("face_0.ttf"));
		QVERIFY(d.list()->topLevelItem(0)->text(1).endsWith(" B"));   // the size as the script holds it
		QCOMPARE(d.list()->topLevelItem(0)->text(2), QString("[Fonts]"));
		QCOMPARE(d.list()->topLevelItem(1)->text(2), QString("[Graphics]"));
		QVERIFY(QString::fromStdString(w.document().ScriptText()).contains("[Fonts]"));

		// the buttons follow the selection
		d.list()->topLevelItem(0)->setSelected(true);
		QVERIFY(d.extractButton()->isEnabled());
		QVERIFY(d.deleteButton()->isEnabled());

		// extract one: the person picks the file
		QTemporaryDir out;
		const QString target = out.filePath("saved.ttf");
		d.pick_save_path = [&](QString const &suggested) {
			if (suggested != "face.ttf") return QString();
			return target;
		};
		d.extractButton()->click();
		QCOMPARE(QFileInfo(target).size(), 50);

		// extract several: the person picks the folder, and the names come from the script
		d.list()->topLevelItem(1)->setSelected(true);
		d.pick_directory = [&] { return out.path(); };
		d.confirm = [](QString const &) { return true; };
		d.extractButton()->click();
		QCOMPARE(QFileInfo(out.filePath("face.ttf")).size(), 50);
		QCOMPARE(QFileInfo(out.filePath("art.bmp")).size(), 120);

		// delete the selected ones
		d.list()->clearSelection();
		d.list()->topLevelItem(0)->setSelected(true);
		d.deleteButton()->click();
		QCOMPARE(d.list()->topLevelItemCount(), 1);
		QCOMPARE(d.list()->topLevelItem(0)->text(0), QString("art.bmp"));
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("remove attachment"));
	}

	void openWithCharsetAndAutosave() {
		QTemporaryDir dir;
		// a script written in Latin-1
		const QString path = dir.filePath("latin1.ass");
		{
			QFile f(path);
			f.open(QIODevice::WriteOnly);
			f.write("[Script Info]\nScriptType: v4.00+\n\n[Events]\n"
			        "Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
			        "Dialogue: 0,0:00:00.00,0:00:01.00,Default,,0,0,0,,");
			f.write(QByteArray("\xE1rv\xEDzt\xFBr\xF5"));
			f.write("\n");
		}
		MainWindow w;
		QVERIFY(w.OpenFile(path, nullptr, "Central European (ISO-8859-2)"));
		QCOMPARE(LineText(w.document(), 0), QString::fromUtf8("\xC3\xA1rv\xC3\xADzt\xC5\xB1r\xC5\x91"));
		// the same bytes read as Latin-1 give other letters, so the charset really is used
		MainWindow other;
		QVERIFY(other.OpenFile(path, nullptr, "Western (ISO-8859-1)"));
		QVERIFY(LineText(other.document(), 0) != LineText(w.document(), 0));
		QString error;
		QVERIFY(!other.OpenFile(path, &error, "Not A Charset"));
		QVERIFY(!error.isEmpty());

		// autosave: a copy is written while there are unsaved changes, and the dialog lists it
		QTemporaryDir saves;
		suble_qt::Autosave::SetDirectory(saves.path());
		MainWindow edited;
		QVERIFY(edited.OpenFile(WriteAss(dir)));
		QCOMPARE(edited.Autosave(), QString());   // nothing changed yet
		edited.document().SetSelection({0}, 0);
		edited.editBox()->setPlainText("changed");
		edited.document().Commit("text", suble::DocumentChange::Kind::LineText, {0});
		const QString copy = edited.Autosave();
		QVERIFY2(!copy.isEmpty(), "no copy written");
		QVERIFY(copy.endsWith(".AUTOSAVE.suble"));
		QVERIFY(QFileInfo::exists(copy));

		suble_qt::AutosaveDialog list;
		QCOMPARE(list.windowTitle(), QString("Open autosave file"));
		QCOMPARE(list.fileList()->count(), 1);
		QCOMPARE(list.versionList()->count(), 1);
		QCOMPARE(list.ChosenFile(), copy);
		QVERIFY(list.openButton()->isEnabled());
		// a second copy of the same file is another version of it
		edited.document().Commit("text", suble::DocumentChange::Kind::LineText, {0});
		QTest::qWait(1100);   // the name carries the time in seconds
		QVERIFY(!edited.Autosave().isEmpty());
		suble_qt::AutosaveDialog again;
		QCOMPARE(again.fileList()->count(), 1);
		QCOMPARE(again.versionList()->count(), 2);
		// an empty folder: nothing to open
		QTemporaryDir empty;
		suble_qt::Autosave::SetDirectory(empty.path());
		suble_qt::AutosaveDialog none;
		QCOMPARE(none.fileList()->count(), 0);
		QVERIFY(!none.openButton()->isEnabled());
		QVERIFY(none.ChosenFile().isEmpty());
		suble_qt::Autosave::SetDirectory(QString());
	}

	void fontsCollectorFollowsAegisub() {
		QSettings().remove("fonts_collector");
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		suble_qt::FontsCollectorDialog d(w.document(), QString());
		QCOMPARE(d.windowTitle(), QString("Fonts Collector"));
		// Aegisub's five actions; the script folder one needs a saved script
		QCOMPARE(d.modeButton(0)->text(), QString("Check fonts for availability"));
		QCOMPARE(d.modeButton(1)->text(), QString("Copy fonts to folder"));
		QCOMPARE(d.modeButton(3)->text(), QString("Copy fonts to zipped archive"));
		QVERIFY(!d.modeButton(2)->isEnabled());
		// the destination is only used where it is needed
		d.modeButton(0)->setChecked(true);
		QVERIFY(!d.destinationEdit()->isEnabled());
		d.modeButton(1)->setChecked(true);
		QVERIFY(d.destinationEdit()->isEnabled());
		QVERIFY(d.destinationLabel()->text().contains("folder"));
		d.modeButton(3)->setChecked(true);
		QVERIFY(d.destinationLabel()->text().contains("zip"));
		// Browse asks for a folder for the folder actions and for a file name for the archive
		QVector<bool> asked;
		d.pick_destination = [&](bool folder) { asked << folder; return QString(); };
		d.browseButton()->click();
		d.modeButton(1)->setChecked(true);
		d.browseButton()->click();
		QCOMPARE(asked, QVector<bool>({false, true}));
		// an empty destination is refused
		QStringList warnings;
		d.warn = [&](QString const &text) { warnings << text; };
		d.destinationEdit()->clear();
		d.startButton()->click();
		QCOMPARE(warnings.size(), 1);
		QVERIFY(warnings[0].contains("destination"));

		// checking only: the log says which fonts the script uses
		d.modeButton(0)->setChecked(true);
		const QString log = d.Run();
		QVERIFY2(log.contains("Parsing file"), qPrintable(log));
		QVERIFY(log.contains("Searching for font files"));
		QVERIFY2(log.contains("Arial"), qPrintable(log));   // the style of the test script
		QCOMPARE(QSettings().value("fonts_collector/action").toInt(), 0);
		QVERIFY(d.startButton()->isEnabled());
	}

#ifdef SUBLE_HUNSPELL
	void spellCheckerFollowsAegisub() {
		QSettings().remove("spellcheck");
		QTemporaryDir dicts;
		// a tiny dictionary of our own, so the test does not need one installed
		auto write = [&](QString const &name, QString const &text) {
			QFile f(dicts.filePath(name));
			f.open(QIODevice::WriteOnly);
			f.write(text.toUtf8());
		};
		write("en_US.aff", "SET UTF-8\n");
		write("en_US.dic", "3\nhello\nworld\nbubble\n");
		suble_qt::spell::SetFolder(dicts.path());

		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssWithTags(dir, "helo {\\b1}wrold")));
		suble::Document &doc = w.document();
		doc.SetSelection({0}, 0);

		suble_qt::spell::Reload();
		suble_qt::SpellcheckDialog d(doc);
		QCOMPARE(d.windowTitle(), QString("Spell Checker"));
		QVERIFY(d.HasDictionary());
		QCOMPARE(d.languageBox()->count(), 1);
		QVERIFY(d.skipCommentsBox()->isChecked());
		QVERIFY(d.skipUppercaseBox()->isChecked());
		QStringList said;
		d.on_finished = [&](QString const &text) { said << text; };

		// the first misspelled word, with suggestions from the dictionary
		QVERIFY(d.FindNext());
		QCOMPARE(d.wordEdit()->text(), QString("helo"));
		QVERIFY(d.suggestions()->count() > 0);
		QCOMPARE(d.replaceEdit()->text(), d.suggestions()->item(0)->text());

		// Replace puts the correction in the line and leaves the tags alone
		d.replaceEdit()->setText("hello");
		d.button("replace")->click();
		QCOMPARE(LineText(doc, 0), QString("hello {\\b1}wrold"));
		QCOMPARE(QString::fromStdString(doc.UndoDescription()), QString("spell check replace"));
		// the walk went on to the next misspelled word, skipping the override tag
		QCOMPARE(d.wordEdit()->text(), QString("wrold"));
		d.replaceEdit()->setText("world");
		d.button("replace")->click();
		QCOMPARE(LineText(doc, 0), QString("hello {\\b1}world"));
		QCOMPARE(said.size(), 1);
		QVERIFY(said[0].contains("finished checking"));

		// Ignore all leaves the word alone for the rest of the walk
		MainWindow second;
		QVERIFY(second.OpenFile(WriteAssWithTags(dir, "helo helo")));
		second.document().SetSelection({0}, 0);
		suble_qt::SpellcheckDialog ignore(second.document());
		QStringList ignored;
		ignore.on_finished = [&](QString const &text) { ignored << text; };
		QVERIFY(ignore.FindNext());
		ignore.button("ignoreAll")->click();
		QCOMPARE(ignored.size(), 1);   // the second "helo" was ignored too, so the walk ended
		QCOMPARE(LineText(second.document(), 0), QString("helo helo"));

		// Replace all corrects every other time the word appears
		MainWindow third;
		QVERIFY(third.OpenFile(WriteAssWithTags(dir, "helo helo")));
		third.document().SetSelection({0}, 0);
		suble_qt::SpellcheckDialog all(third.document());
		all.on_finished = [](QString const &) {};
		QVERIFY(all.FindNext());
		all.replaceEdit()->setText("hello");
		all.button("replaceAll")->click();
		QCOMPARE(LineText(third.document(), 0), QString("hello hello"));

		// words the person adds are remembered in their own dictionary file
		MainWindow fourth;
		QVERIFY(fourth.OpenFile(WriteAssWithTags(dir, "zzqq")));
		fourth.document().SetSelection({0}, 0);
		{
			suble_qt::SpellcheckDialog add(fourth.document());
			add.on_finished = [](QString const &) {};
			QVERIFY(add.FindNext());
			QCOMPARE(add.wordEdit()->text(), QString("zzqq"));
			QVERIFY(add.button("add")->isEnabled());
			add.button("add")->click();
		}
		QVERIFY(QFile::exists(dicts.filePath("user_en_US.dic")));
		{
			suble_qt::SpellcheckDialog again(fourth.document());
			QStringList done;
			again.on_finished = [&](QString const &text) { done << text; };
			QVERIFY(!again.FindNext());   // the word is in the dictionary now
			QCOMPARE(done.size(), 1);
			QVERIFY(done[0].contains("no spelling mistakes"));
			// and it can be taken out again
			again.replaceEdit()->setText("zzqq");
			QVERIFY(again.button("remove")->isEnabled());
			again.button("remove")->click();
		}
		{
			suble_qt::SpellcheckDialog removed(fourth.document());
			removed.on_finished = [](QString const &) {};
			QVERIFY(removed.FindNext());
			QCOMPARE(removed.wordEdit()->text(), QString("zzqq"));
		}

		// UPPERCASE words are skipped while the box is ticked
		MainWindow fifth;
		QVERIFY(fifth.OpenFile(WriteAssWithTags(dir, "HELO")));
		fifth.document().SetSelection({0}, 0);
		suble_qt::SpellcheckDialog upper(fifth.document());
		upper.on_finished = [](QString const &) {};
		QVERIFY(!upper.FindNext());
		upper.skipUppercaseBox()->setChecked(false);
		fifth.document().SetSelection({0}, 0);
		QVERIFY(upper.FindNext());
		QCOMPARE(upper.wordEdit()->text(), QString("HELO"));
		suble_qt::spell::SetFolder(QString());
		QSettings().remove("spellcheck");
	}
#endif

#ifdef SUBLE_HUNSPELL
	void customWordsDialog() {
		QSettings().remove("spellcheck");
		QTemporaryDir dicts;
		auto write = [&](QString const &name, QString const &text) {
			QFile f(dicts.filePath(name));
			f.open(QIODevice::WriteOnly);
			f.write(text.toUtf8());
		};
		write("en_US.aff", "SET UTF-8\n");
		write("en_US.dic", "1\nhello\n");
		suble_qt::spell::SetFolder(dicts.path());
		suble_qt::spell::Reload();

		// nothing added yet
		{
			suble_qt::CustomWordsDialog d;
			QCOMPARE(d.windowTitle(), QString("Words you added"));
			QCOMPARE(d.list()->count(), 0);
			QVERIFY(!d.removeButton()->isEnabled());
			QVERIFY(!d.removeAllButton()->isEnabled());
		}
		auto *checker = suble_qt::spell::Checker();
		QVERIFY(checker != nullptr);
		checker->AddWord("zzqq");
		checker->AddWord("mmff");
		checker->AddWord("bubble");
		{
			suble_qt::CustomWordsDialog d;
			QCOMPARE(d.list()->count(), 3);
			QCOMPARE(d.list()->item(0)->text(), QString("bubble"));   // sorted
			QVERIFY(d.removeAllButton()->isEnabled());
			// taking one out leaves the others
			d.list()->item(0)->setSelected(true);
			QVERIFY(d.removeButton()->isEnabled());
			d.removeButton()->click();
			QCOMPARE(d.list()->count(), 2);
			QVERIFY(!suble_qt::spell::Checker()->CheckWord("bubble") ||
			        suble_qt::spell::Checker()->CanRemoveWord("bubble") == false);
			// asking is refused: nothing happens
			d.confirm = [](QString const &) { return false; };
			d.removeAllButton()->click();
			QCOMPARE(d.list()->count(), 2);
			// and accepted: all of them go
			d.confirm = [](QString const &text) { return text.contains("2"); };
			d.removeAllButton()->click();
			QCOMPARE(d.list()->count(), 0);
			QVERIFY(!d.removeAllButton()->isEnabled());
		}
		// the file on disk holds no words any more
		{
			suble_qt::spell::Reload();
			suble_qt::CustomWordsDialog again;
			QCOMPARE(again.list()->count(), 0);
		}
		suble_qt::spell::SetFolder(QString());
		QSettings().remove("spellcheck");
	}

	void dictionaryDownloadDialog() {
		QSettings().remove("spellcheck");
		QTemporaryDir dicts;
		// the catalogue that ships with the app
		{
			QFile f(dicts.filePath("catalog.json"));
			f.open(QIODevice::WriteOnly);
			// (a plain string: moc does not parse raw string literals)
			f.write("{\"raw\":\"https://example.invalid/\",\"dictionaries\":["
			        "{\"code\":\"en_US\",\"aff\":\"en/en_US.aff\",\"dic\":\"en/en_US.dic\"},"
			        "{\"code\":\"hu_HU\",\"aff\":\"hu_HU/hu_HU.aff\",\"dic\":\"hu_HU/hu_HU.dic\"}]}");
		}
		// en_US is already there, hu_HU is not
		auto write = [&](QString const &name, QString const &text) {
			QFile f(dicts.filePath(name));
			f.open(QIODevice::WriteOnly);
			f.write(text.toUtf8());
		};
		write("en_US.aff", "SET UTF-8\n");
		write("en_US.dic", "1\nhello\n");
		suble_qt::spell::SetFolder(dicts.path());

		suble_qt::DictionaryDialog d;
		QCOMPARE(d.windowTitle(), QString("Dictionaries"));
		QCOMPARE(d.Entries().size(), 2);
		QCOMPARE(d.list()->topLevelItemCount(), 2);
		QCOMPARE(d.list()->topLevelItem(0)->text(1), QString("en_US"));
		QCOMPARE(d.list()->topLevelItem(0)->text(2), QString("yes"));   // installed
		QCOMPARE(d.list()->topLevelItem(1)->text(2), QString());
		QVERIFY(!d.downloadButton()->isEnabled());

		// the search box narrows the list
		d.filterEdit()->setText("hu");
		QCOMPARE(d.list()->topLevelItemCount(), 1);
		QCOMPARE(d.list()->topLevelItem(0)->text(1), QString("hu_HU"));

		// downloading writes the two files and the language becomes available
        QStringList asked;
		d.fetch = [&](QString const &url, QString *) {
			asked << url;
			return url.endsWith(".aff") ? QByteArray("SET UTF-8\n") : QByteArray("1\nszia\n");
		};
		d.list()->topLevelItem(0)->setSelected(true);
		QVERIFY(d.downloadButton()->isEnabled());
		QCOMPARE(d.DownloadSelected(), 1);
		QCOMPARE(asked, QStringList({"https://example.invalid/hu_HU/hu_HU.aff",
		                             "https://example.invalid/hu_HU/hu_HU.dic"}));
		QVERIFY(QFile::exists(dicts.filePath("hu_HU.dic")));
		QVERIFY(suble_qt::spell::Languages().contains("hu_HU"));
		QVERIFY(d.statusLabel()->text().contains("ready to use"));

		// a dictionary in the person's own folder can be removed again
		d.filterEdit()->setText("hu");
		d.list()->topLevelItem(0)->setSelected(true);
		QVERIFY(d.removeButton()->isEnabled());
		d.confirm = [](QString const &text) { return text.contains("hu_HU"); };
		QCOMPARE(d.RemoveSelected(), 1);
		QVERIFY(!QFile::exists(dicts.filePath("hu_HU.dic")));
		QVERIFY(!QFile::exists(dicts.filePath("hu_HU.aff")));
		QVERIFY(!suble_qt::spell::Languages().contains("hu_HU"));
		QVERIFY(d.statusLabel()->text().contains("removed"));
		d.filterEdit()->clear();

		// a download that fails says so and writes nothing
		d.filterEdit()->clear();
		d.fetch = [](QString const &, QString *error) {
			if (error) *error = "host not found";
			return QByteArray();
		};
		d.list()->clearSelection();
		for (int i = 0; i < d.list()->topLevelItemCount(); ++i)
			if (d.list()->topLevelItem(i)->text(1) == "en_US") d.list()->topLevelItem(i)->setSelected(true);
		QCOMPARE(d.DownloadSelected(), 0);
		QVERIFY(d.statusLabel()->text().contains("host not found"));

		suble_qt::spell::SetFolder(QString());
		QSettings().remove("spellcheck");
	}

	void spellCheckerStaysOpenWithNoMistakes() {
		QSettings().remove("spellcheck");
		QTemporaryDir dicts;
		auto write = [&](QString const &name, QString const &text) {
			QFile f(dicts.filePath(name));
			f.open(QIODevice::WriteOnly);
			f.write(text.toUtf8());
		};
		write("en_US.aff", "SET UTF-8\n");
		write("en_US.dic", "2\nhello\nworld\n");
		suble_qt::spell::SetFolder(dicts.path());
		suble_qt::spell::Reload();

		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssWithTags(dir, "hello world")));
		w.document().SetSelection({0}, 0);
		suble_qt::SpellcheckDialog d(w.document());
		QStringList said;
		d.on_finished = [&](QString const &text) { said << text; };
		d.show();
		QVERIFY(!d.FindNext());
		QCOMPARE(said.size(), 1);
		QVERIFY(said[0].contains("no spelling mistakes"));
		QVERIFY(d.isVisible());               // the dialog stays open
		QVERIFY(d.wordEdit()->text().isEmpty());
		QVERIFY2(d.statusLabel()->text().contains("no spelling mistakes"),
		         qPrintable(d.statusLabel()->text()));   // said in the dialog, not in a message box
		QVERIFY(d.button("dictionaries") != nullptr);
		// and the same after walking through a script that does have mistakes
		MainWindow second;
		QVERIFY(second.OpenFile(WriteAssWithTags(dir, "helo")));
		second.document().SetSelection({0}, 0);
		suble_qt::SpellcheckDialog walk(second.document());
		walk.on_finished = [&](QString const &) {};
		walk.show();
		QVERIFY(walk.FindNext());
		walk.button("ignore")->click();
		QVERIFY(walk.isVisible());
		suble_qt::spell::SetFolder(QString());
		QSettings().remove("spellcheck");
	}

	void editBoxSpellMenuFollowsAegisub() {
		QSettings().remove("spellcheck");
		QTemporaryDir dicts;
		auto write = [&](QString const &name, QString const &text) {
			QFile f(dicts.filePath(name));
			f.open(QIODevice::WriteOnly);
			f.write(text.toUtf8());
		};
		write("en_US.aff", "SET UTF-8\n");
		write("en_US.dic", "3\nhello\nworld\nbubble\n");
		suble_qt::spell::SetFolder(dicts.path());

		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssWithTags(dir, "helo {\\b1}world")));
		w.document().SetSelection({0}, 0);
		auto *box = dynamic_cast<suble_qt::EditBox *>(w.editBox());
		QVERIFY(box != nullptr);
		QApplication::processEvents();
		QCOMPARE(box->toPlainText(), QString("helo {\\b1}world"));

		auto names = [](QMenu *menu) {
			QStringList out;
			for (QAction *a : menu->actions()) out << a->objectName();
			return out;
		};
		auto find = [](QMenu *menu, QString const &name) -> QAction * {
			for (QAction *a : menu->actions()) if (a->objectName() == name) return a;
			return nullptr;
		};
		auto point_at = [&](int character) {
			QTextCursor cursor(box->document());
			cursor.setPosition(character);
			return box->cursorRect(cursor).center();
		};

		// on a misspelled word: the suggestions, then "Add to dictionary"
		std::unique_ptr<QMenu> menu(box->BuildContextMenu(point_at(2)));
		QVERIFY(names(menu.get()).contains("spell/add"));
		QVERIFY(names(menu.get()).contains("spell/language"));
		QCOMPARE(find(menu.get(), "spell/add")->text(), QString("Add \"helo\" to dictionary"));
		QVERIFY(!names(menu.get()).contains("spell/suggestions"));   // a wrong word lists them directly
		// the standard entries are still there, below the spell checker ones
		QVERIFY(menu->actions().size() > 4);

		// picking a suggestion puts it in the text
		QAction *suggestion = find(menu.get(), "spell/suggestion");
		QVERIFY(suggestion != nullptr);
		const QString picked = suggestion->text();
		suggestion->trigger();
		QCOMPARE(box->toPlainText(), picked + " {\\b1}world");

		// on a word the dictionary knows: a submenu of suggestions, no "Add"
		QVERIFY(w.OpenFile(WriteAssWithTags(dir, "hello world")));
		w.document().SetSelection({0}, 0);
		QApplication::processEvents();
		menu.reset(box->BuildContextMenu(point_at(2)));
		QVERIFY(!names(menu.get()).contains("spell/add"));
		QVERIFY(names(menu.get()).contains("spell/suggestions") || names(menu.get()).contains("spell/none"));

		// the language submenu: Disable plus the languages, with the one in use ticked
		QAction *language = find(menu.get(), "spell/language");
		QVERIFY(language != nullptr && language->menu() != nullptr);
		QCOMPARE(language->menu()->actions().size(), 2);
		QCOMPARE(language->menu()->actions().at(0)->text(), QString("Disable"));
		QVERIFY(language->menu()->actions().at(1)->text().contains("en_US"));
		QVERIFY(language->menu()->actions().at(1)->isChecked());
		// Disable turns the spell checker off, and then only the language submenu is added
		language->menu()->actions().at(0)->trigger();
		QVERIFY(suble_qt::spell::Language().isEmpty());
		QVERIFY(suble_qt::spell::Checker() == nullptr);
		menu.reset(box->BuildContextMenu(point_at(2)));
		QVERIFY(!names(menu.get()).contains("spell/add"));
		QVERIFY(names(menu.get()).contains("spell/language"));
		QVERIFY(find(menu.get(), "spell/language")->menu()->actions().at(0)->isChecked());

		suble_qt::spell::SetFolder(QString());
		QSettings().remove("spellcheck");
	}
#endif

	void pathsFollowAegisub() {
		// ?data is the program's folder and ?user is the person's; dictionaries, autosave and the style
		// catalogue live under them, as in Aegisub
		suble_qt::paths::Init();   // this test wants the real tokens, whatever an earlier test pointed away
		auto plain = [](QString const &path) { return QDir::fromNativeSeparators(path); };
		auto decoded = [&](const char *token) { return plain(suble_qt::paths::DecodeString(token)); };
		auto of = [&](agi::fs::path const &path) { return plain(QString::fromStdString(path.string())); };
		const QString user = decoded("?user");
		const QString program = plain(QCoreApplication::applicationDirPath());
		QVERIFY(!user.isEmpty());
		QCOMPARE(decoded("?data"), program);
		QCOMPARE(decoded("?dictionary"), program + "/dictionaries");
		QCOMPARE(plain(suble_qt::paths::AutosaveFolder()), user + "/autosave");
		auto folders = suble_qt::paths::DictionaryFolders();
		QCOMPARE(int(folders.size()), 2);
		QCOMPARE(of(folders[0]), user + "/dictionaries");
		QCOMPARE(of(folders[1]), program + "/dictionaries");
		QCOMPARE(of(suble_qt::paths::UserDictionaryFolder()), user + "/dictionaries");

		// a folder of its own puts everything there, which is what portable mode does
		QTemporaryDir own;
		suble_qt::paths::SetUserFolderOverride(own.path());
		QCOMPARE(decoded("?user"), plain(own.path()));
		QCOMPARE(plain(suble_qt::paths::AutosaveFolder()), plain(own.path()) + "/autosave");
		QCOMPARE(of(suble_qt::paths::UserDictionaryFolder()), plain(own.path()) + "/dictionaries");
		suble_qt::paths::SetUserFolderOverride(QString());
		QCOMPARE(decoded("?user"), user);
	}

	void interfaceLanguageFollowsAegisub() {
		QSettings().remove("app/language");
		QTemporaryDir locale;
		// a small gettext catalogue, in the shape Aegisub's po files have
		{
			QFile f(locale.filePath("hu.po"));
			f.open(QIODevice::WriteOnly);
			f.write(QString::fromUtf8(
				"# a comment\n"
				"msgid \"\"\n"
				"msgstr \"Content-Type: text/plain; charset=UTF-8\\n\"\n"
				"\n"
				"msgid \"&Close\"\n"
				"msgstr \"Be&z\xC3\xA1r\xC3\xA1s\"\n"
				"\n"
				"#. a note\n"
				"msgid \"&Styles Manager...\"\n"
				"msgstr \"\"\n"
				"\"St\xC3\xADlusok \"\n"
				"\"kezel\xC5\x91je\"\n"
				"\n"
				"#, fuzzy\n"
				"msgid \"Spell Checker\"\n"
				"msgstr \"Nem j\xC3\xB3\"\n"
				"\n"
				"msgid \"Log window\"\n"
				"msgstr \"\"\n"
				"\n"
				"msgctxt \"other\"\n"
				"msgid \"Open\"\n"
				"msgstr \"M\xC3\xA1s\"\n"
				"\n"
				"msgid \"Line\"\n"
				"msgid_plural \"Lines\"\n"
				"msgstr[0] \"Sor\"\n"
				"msgstr[1] \"Sorok\"\n").toUtf8());
		}
		suble_qt::language::SetFolderOverride(locale.path());

		// en_US comes first, then the catalogues that are there
		QCOMPARE(suble_qt::language::Available(), QStringList({"en_US", "hu"}));
		QCOMPARE(suble_qt::language::Current(), QString("en_US"));
		QCOMPARE(suble_qt::T("&Close"), QString("&Close"));   // nothing is translated yet
		QCOMPARE(suble_qt::language::NameOf("en_US"), QString("English (United States)"));
		QVERIFY(suble_qt::language::NameOf("hu").startsWith("magyar"));

		suble_qt::language::SetCurrent("hu");
		QCOMPARE(suble_qt::language::Current(), QString("hu"));
		QCOMPARE(QSettings().value("app/language").toString(), QString("hu"));
		QCOMPARE(suble_qt::T("&Close"), QString::fromUtf8("Be&z\xC3\xA1r\xC3\xA1s"));
		// a text written over several lines is put back together
		QCOMPARE(suble_qt::T("&Styles Manager..."), QString::fromUtf8("St\xC3\xADlusok kezel\xC5\x91je"));
		// fuzzy, empty and context entries are left out, as gettext leaves them out
		QCOMPARE(suble_qt::T("Spell Checker"), QString("Spell Checker"));
		QCOMPARE(suble_qt::T("Log window"), QString("Log window"));
		QCOMPARE(suble_qt::T("Open"), QString("Open"));
		// a plural entry gives its singular
		QCOMPARE(suble_qt::T("Line"), QString("Sor"));
		// a text with no entry stays as it is
		QCOMPARE(suble_qt::T("Nothing like this"), QString("Nothing like this"));
		QVERIFY(suble_qt::language::Count() >= 3);

		// the menu of a window built now is in the new language
		{
			MainWindow translated;
			QVERIFY(translated.actionByName("tool/style/manager")->text().contains(
				QString::fromUtf8("St\xC3\xADlusok")));
		}

		// the picker: Aegisub asks, then offers to restart
		MainWindow w;
		QStringList offered;
		int offered_current = -1;
		w.pick_language = [&](QStringList const &names, int current) {
			offered = names;
			offered_current = current;
			return names.value(0);   // back to English
		};
		QStringList asked;
		w.confirm_restart = [&](QString const &question) {
			asked << question;
			return false;            // not now
		};
		w.actionByName("app/language")->trigger();
		QCOMPARE(offered.size(), 2);
		QCOMPARE(offered_current, 1);                 // Hungarian was in use
		QCOMPARE(asked.size(), 1);
		QVERIFY(asked[0].contains("restarted"));
		QCOMPARE(suble_qt::language::Current(), QString("en_US"));
		QCOMPARE(suble_qt::T("&Close"), QString("&Close"));
		// picking the language that is already in use asks nothing
		asked.clear();
		w.actionByName("app/language")->trigger();
		QCOMPARE(asked.size(), 0);

		suble_qt::language::SetFolderOverride(QString());
		QSettings().remove("app/language");
	}

	void scriptPropertiesDialog() {
		QTemporaryDir dir;
		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		QVERIFY(w.actionByName("subtitle/properties")->isEnabled());
		suble_qt::PropertiesDialog d(w.document().Ass());
		QCOMPARE(d.windowTitle(), QString("Script Properties"));
		QCOMPARE(d.resX()->text(), QString("800"));
		QCOMPARE(d.resY()->text(), QString("600"));
		QCOMPARE(d.wrapStyle()->count(), 4);
		QCOMPARE(d.wrapStyle()->itemText(2), QString("2: No word wrapping, both \\n and \\N break"));
		QVERIFY(d.property("Title"));
		QVERIFY(d.property("Update Details"));
		QVERIFY(d.ycbcrMatrix()->findText("TV.709") >= 0);
		// like Aegisub, OK writes the defaults of fields the script lacks (WrapStyle 0, ScaledBorderAndShadow no) ...
		QVERIFY(w.ApplyScriptProperties(d.Values()));
		w.document().Undo();
		QVERIFY(!w.document().IsModified());
		QVERIFY(w.ApplyScriptProperties(d.Values()));
		// ... and when nothing differs nothing changes and no undo step is added
		suble_qt::PropertiesDialog again(w.document().Ass());
		QVERIFY(!w.ApplyScriptProperties(again.Values()));
		w.document().Undo();
		// edit: the changed fields are applied in one undo step
		d.property("Title")->setText("My comic");
		d.resX()->setText("1000");
		d.wrapStyle()->setCurrentIndex(2);
		d.scaleBorder()->setChecked(true);
		d.ycbcrMatrix()->setCurrentText("TV.709");
		QVERIFY(w.ApplyScriptProperties(d.Values()));
		// (the test cannot include ass_file.h with Qt keywords on, so read the script text)
		QString script = QString::fromStdString(w.document().ScriptText());
		QVERIFY(script.contains("Title: My comic"));
		QVERIFY(script.contains("PlayResX: 1000"));
		QVERIFY(script.contains("WrapStyle: 2"));
		QVERIFY(script.contains("ScaledBorderAndShadow: yes"));
		QVERIFY(script.contains("YCbCr Matrix: TV.709"));
		QVERIFY(w.document().IsModified());
		QCOMPARE(QString::fromStdString(w.document().UndoDescription()), QString("property changes"));
		w.document().Undo();
		script = QString::fromStdString(w.document().ScriptText());
		QVERIFY(script.contains("PlayResX: 800"));
		QVERIFY(!script.contains("My comic"));
	}

	void firstImagesAskEmbedOrLink() {
		QTemporaryDir dir;
		MainWindow w;
		int asked = 0;
		std::optional<bool> answer = true;
		w.ask_image_mode = [&] { ++asked; return answer; };
		QStringList images = WriteImages(dir, 2);
		// Cancel adds nothing
		answer = std::nullopt;
		QVERIFY(!w.AddImagesAsking(images));
		QCOMPARE(asked, 1);
		QCOMPARE(w.document().Proj().pages.size(), size_t(0));
		// Link
		answer = true;
		QString err;
		QVERIFY2(w.AddImagesAsking(images, &err), qPrintable(err));
		QCOMPARE(asked, 2);
		QVERIFY(w.document().LinkImages());
		auto const &pages = w.document().Proj().pages;
		QCOMPARE(pages.size(), size_t(2));
		QVERIFY(!pages[0].embedded);
		QCOMPARE(QString::fromStdString(pages[0].source), QFileInfo(images[0]).absoluteFilePath());
		QVERIFY(w.actionByName("image/mode/link")->isChecked());
		QVERIFY(!w.actionByName("image/mode/embed")->isChecked());
		// Later images follow the mode without asking
		QVERIFY(w.AddImagesAsking(WriteImages(dir, 1), &err));
		QCOMPARE(asked, 2);
		QCOMPARE(w.document().Proj().pages.size(), size_t(3));
	}

	void linkedProjectIsSmallerAndReopens() {
		QTemporaryDir dir;
		QStringList images = WriteImages(dir, 2);
		QString err;
		QString embedded_path = dir.filePath("embedded.suble"), linked_path = dir.filePath("linked.suble");
		{
			MainWindow w;
			w.ask_image_mode = [] { return std::optional<bool>(false); };
			QVERIFY(w.AddImagesAsking(images));
			QVERIFY2(w.SaveFile(embedded_path, &err), qPrintable(err));
		}
		{
			MainWindow w;
			w.ask_image_mode = [] { return std::optional<bool>(true); };
			QVERIFY(w.AddImagesAsking(images));
			QVERIFY2(w.SaveFile(linked_path, &err), qPrintable(err));
		}
		QVERIFY(QFileInfo(linked_path).size() < QFileInfo(embedded_path).size());
		MainWindow w2;
		QVERIFY2(w2.OpenFile(linked_path, &err), qPrintable(err));
		QCOMPARE(int(w2.screen()->PageCount()), 2);
		QVERIFY(w2.document().LinkImages());
		QVERIFY(w2.actionByName("image/mode/link")->isChecked());
		QVERIFY(!w2.pagesPanel()->item(0)->icon().isNull());
		// A missing linked file is reported
		QVERIFY(QFile::remove(images[1]));
		MainWindow w3;
		QVERIFY2(w3.OpenFile(linked_path, &err), qPrintable(err));
		QVERIFY(w3.statusBar()->currentMessage().contains("not found"));
	}

	void switchingModeConvertsThePages() {
		QTemporaryDir dir, out;
		QStringList images = WriteImages(dir, 2);
		MainWindow w;
		w.ask_image_mode = [] { return std::optional<bool>(false); };
		QVERIFY(w.AddImagesAsking(images));
		QVERIFY(w.document().Proj().pages[0].embedded);
		QVERIFY(w.actionByName("image/mode/embed")->isChecked());
		// embedded -> linked: images are written into the folder and leave the project
		QString err;
		QVERIFY2(w.SetImageMode(true, out.path(), &err), qPrintable(err));
		QVERIFY(w.document().LinkImages());
		QVERIFY(!w.document().Proj().pages[0].embedded);
		QVERIFY(QFile::exists(out.filePath("page01.png")));
		QVERIFY(QFile::exists(out.filePath("page02.png")));
		QCOMPARE(QString::fromStdString(w.document().Proj().pages[1].source), QDir(out.path()).absoluteFilePath("page02.png"));
		QVERIFY(w.actionByName("image/mode/link")->isChecked());
		QCOMPARE(int(w.screen()->PageCount()), 2);
		QString saved = dir.filePath("linked.suble");
		QVERIFY2(w.SaveFile(saved, &err), qPrintable(err));
		MainWindow check;
		QVERIFY(check.OpenFile(saved));
		QVERIFY(check.document().Proj().files.empty());   // nothing embedded any more
		// undo goes back to embedded
		w.actionByName("edit/undo")->trigger();
		QVERIFY(!w.document().LinkImages());
		QVERIFY(w.document().Proj().pages[0].embedded && w.document().FindPageFile(0));
		w.actionByName("edit/redo")->trigger();
		// linked -> embedded: the files are read into the project
		QVERIFY2(w.SetImageMode(false, QString(), &err), qPrintable(err));
		QVERIFY(w.document().Proj().pages[0].embedded);
		QVERIFY(w.document().FindPageFile(1));
		QVERIFY(w.actionByName("image/mode/embed")->isChecked());
		// a missing file stops the conversion and changes nothing
		QVERIFY2(w.SetImageMode(true, out.path(), &err), qPrintable(err));
		QVERIFY(QFile::remove(out.filePath("page02.png")));
		QVERIFY(!w.SetImageMode(false, QString(), &err));
		QVERIFY(!err.isEmpty());
		QVERIFY(w.document().LinkImages());
		// with no pages the mode is only a preference
		MainWindow empty;
		QVERIFY(empty.SetImageMode(true));
		QVERIFY(empty.document().LinkImages());
	}

	static QStringList &AutomationMessages() {
		static QStringList messages;
		return messages;
	}

	static void WriteText(QString const &path, QByteArray const &text) {
		QFile f(path);
		QVERIFY(f.open(QIODevice::WriteOnly));
		f.write(text);
	}

	/// Load the scripts in `folder` as the autoload scripts, as at start
	static void Autoload(QString const &folder) {
		auto &global = suble_qt::automation::GlobalScripts();
		global.SetPath(folder);
		global.Reload();
	}

	/// Watch for the progress window: once a run is over and left it open for its log, keep the log and
	/// close it, as the person reading it would.
	static void CloseProgressWhenDone(QString *log) {
		suble_qt::automation::SetProgressWindowObserver([log](QWidget *window) {
			auto *dialog = static_cast<suble_qt::ProgressDialog *>(window);
			auto *timer = new QTimer(dialog);
			QObject::connect(timer, &QTimer::timeout, dialog, [dialog, log] {
				if (dialog->CancelButton()->text() != suble_qt::T("Close")) return;
				*log = dialog->LogText();
				dialog->CancelButton()->click();
			});
			timer->start(10);
		});
	}

	/// The entries of a menu after Aegisub's first two (Automation Manager and the separator)
	static QStringList MacroEntries(QMenu *menu) {
		QStringList names;
		const auto actions = menu->actions();
		for (int i = 2; i < actions.size(); ++i) names << actions[i]->text();
		return names;
	}

	static QAction *MacroEntry(QMenu *menu, QString const &text) {
		for (QAction *action : menu->actions())
			if (action->text() == text) return action;
		return nullptr;
	}

	void automationRunsTheAutoloadScriptsMacros() {
		using namespace suble_qt;
		QTemporaryDir dir;
		QDir(dir.path()).mkpath("autoload");
		WriteText(dir.filePath("autoload/test.lua"), R"LUA(
script_name = "Test macros"
script_description = "For the tests"
script_author = "Suble"
script_version = "1"
aegisub.register_macro("Upper", "Upper-cases the selected lines", function(subs, sel)
	for _, i in ipairs(sel) do local l = subs[i]; l.text = l.text:upper(); subs[i] = l end
	aegisub.set_undo_point("Upper")
end)
aegisub.register_macro("Tools/Needs two", "Only with two lines", function() end,
	function(subs, sel) return #sel == 2, "Select two lines" end)
aegisub.register_macro("Add line", "Appends a line", function(subs, sel)
	local l = subs[sel[1]]; l.text = "Added"; subs.append(l)
	return {#subs}
end)
aegisub.register_macro("Fail", "Throws", function() error("broken on purpose") end)
aegisub.register_macro("Say", "Logs", function()
	aegisub.debug.out("hello %d", 5)
	aegisub.debug.out(5, "too detailed")
end)
aegisub.register_macro("Measure", "Measures", function(subs, sel)
	local style
	for i = 1, #subs do if subs[i].class == "style" then style = subs[i] break end end
	local w, h = aegisub.text_extents(style, "Hello")
	local l = subs[sel[1]]
	l.text = string.format("%d %d %s %s", w > 0 and 1 or 0, h, tostring(aegisub.video_size()), tostring(aegisub.file_name()))
	subs[sel[1]] = l
end)
)LUA");
		AutomationMessages().clear();
		Autoload(dir.filePath("autoload"));
		QVERIFY2(AutomationMessages().isEmpty(), qPrintable(AutomationMessages().join('\n')));

		MainWindow w;
		QVERIFY(w.OpenFile(WriteAss(dir)));
		auto &doc = w.document();

		// the macros are in the Automation menu, sorted, a '/' making a submenu (Aegisub's AutomationMenu)
		QMenu *menu = w.automationMenu();
		QCOMPARE(MacroEntries(menu), (QStringList{"Add line", "Fail", "Measure", "Say", "Tools", "Upper"}));
		QMenu *tools = MacroEntry(menu, "Tools")->menu();
		QVERIFY(tools);
		QAction *needs_two = MacroEntry(tools, "Needs two");
		QVERIFY(needs_two);

		// the validation function decides whether it may run, and what its help says
		doc.SetSelection({0}, 0);
		w.ValidateAutomationMenu(tools);
		QVERIFY(!needs_two->isEnabled());
		QCOMPARE(needs_two->statusTip(), QString("Select two lines"));
		QVERIFY(!w.RunMacro("automation/lua/test/Tools/Needs two"));
		doc.SetSelection({0, 1}, 0);
		w.ValidateAutomationMenu(tools);
		QVERIFY(needs_two->isEnabled());

		// a macro changes the selected lines in one undo step named as the script named it
		MacroEntry(menu, "Upper")->trigger();
		QCOMPARE(LineText(doc, 0), QString("HELLO"));
		QCOMPARE(LineText(doc, 1), QString("WORLD"));
		QCOMPARE(QString::fromStdString(doc.UndoDescription()), QString("Upper"));
		doc.Undo();
		QCOMPARE(LineText(doc, 0), QString("Hello"));

		// what a macro returns is the new selection; with no undo point its name is the undo step's
		doc.SetSelection({0}, 0);
		QVERIFY(w.RunMacro("automation/lua/test/Add line"));
		QCOMPARE(doc.LineCount(), 3);
		QCOMPARE(LineText(doc, 2), QString("Added"));
		QCOMPARE(doc.Selection(), std::vector<int>{2});
		QCOMPARE(doc.ActiveRow(), 2);
		QCOMPARE(QString::fromStdString(doc.UndoDescription()), QString("Add line"));

		// an error is shown in the progress window, and nothing is changed
		QString log;
		CloseProgressWhenDone(&log);
		const std::string before = doc.ScriptText();
		QVERIFY(w.RunMacro("automation/lua/test/Fail"));
		QVERIFY2(log.contains("Lua reported a runtime error") && log.contains("broken on purpose"), qPrintable(log));
		QCOMPARE(doc.ScriptText(), before);

		// what a macro writes out stays to be read, up to Aegisub's trace level (3)
		log.clear();
		QVERIFY(w.RunMacro("automation/lua/test/Say"));
		QCOMPARE(log, QString("hello 5"));

		// text_extents measures with the style; there is no video, as in Aegisub with none open
		doc.SetSelection({0}, 0);
		QVERIFY(w.RunMacro("automation/lua/test/Measure"));
		const QStringList measured = LineText(doc, 0).split(' ');
		QCOMPARE(measured.size(), 4);
		QCOMPARE(measured[0], QString("1"));
		QVERIFY2(std::abs(measured[1].toInt() - 40) <= 2, qPrintable(LineText(doc, 0)));
		QCOMPARE(measured[2], QString("nil"));
		QCOMPARE(measured[3], QString("in.ass"));
		suble_qt::automation::SetProgressWindowObserver(nullptr);

		// the Automation Manager lists the script as a global one and tells what it provides
		auto *manager = static_cast<AutomationDialog *>(w.AutomationManager());
		QCOMPARE(manager->list()->topLevelItemCount(), 1);
		QTreeWidgetItem *item = manager->list()->topLevelItem(0);
		QCOMPARE(item->text(0), QString("G"));
		QCOMPARE(item->text(1), QString("Test macros"));
		QCOMPARE(item->text(2), QString("test.lua"));
		item->setSelected(true);
		QVERIFY(!manager->removeButton()->isEnabled());   // only the file's own scripts can be removed
		QVERIFY(manager->reloadButton()->isEnabled());
		QVERIFY2(manager->InfoText().contains("Macro: Upper (automation/lua/test/Upper)"), qPrintable(manager->InfoText()));
		QVERIFY(manager->InfoText().contains("Correctly loaded"));

		// with nothing in the autoload folders the menu says so
		Autoload(QString());
		QCOMPARE(MacroEntries(menu), QStringList{T("No Automation macros loaded")});
		QCOMPARE(manager->list()->topLevelItemCount(), 0);
	}

	void automationReportsScriptsThatFailToLoad() {
		using namespace suble_qt;
		QTemporaryDir dir;
		QDir(dir.path()).mkpath("autoload");
		WriteText(dir.filePath("autoload/broken.lua"), "this is not lua");
		WriteText(dir.filePath("autoload/notes.txt"), "not a script, and not looked at");
		AutomationMessages().clear();
		Autoload(dir.filePath("autoload"));
		// Aegisub's messages: the script's own error, then the note about the autoload folder
		QCOMPARE(AutomationMessages().size(), 2);
		QVERIFY(AutomationMessages()[0].startsWith("E Failed to load Automation script"));
		QVERIFY(AutomationMessages()[1].startsWith("W A script in the Automation autoload directory failed to load."));
		auto const &scripts = automation::GlobalScripts().GetScripts();
		QCOMPARE(scripts.size(), size_t(1));
		QVERIFY(!scripts.front()->GetLoadedState());
		Autoload(QString());
	}

	void automationLoadsTheFilesOwnScriptsWhenTrusted() {
		using namespace suble_qt;
		QTemporaryDir dir;
		WriteText(dir.filePath("local.lua"), R"LUA(
script_name = "Local"
aegisub.register_macro("Mark", "", function(subs, sel)
	local l = subs[sel[1]]; l.text = "marked"; subs[sel[1]] = l
end)
)LUA");
		QString path = WriteAss(dir);
		{
			QFile f(path);
			QVERIFY(f.open(QIODevice::Append));
			f.write("\n[Aegisub Project Garbage]\nAutomation Scripts: ~local.lua\n");
		}

		// a file's scripts load only when the person trusts them, as Aegisub asks
		MainWindow refused;
		QString asked;
		refused.LocalScripts().ask_trust = [&](QString const &list) { asked = list; return false; };
		QVERIFY(refused.OpenFile(path));
		QVERIFY2(asked.contains("~local.lua"), qPrintable(asked));
		QVERIFY(refused.LocalScripts().GetScripts().empty());

		MainWindow w;
		w.LocalScripts().ask_trust = [](QString const &) { return true; };
		QVERIFY(w.OpenFile(path));
		QCOMPARE(w.LocalScripts().GetScripts().size(), size_t(1));
		QCOMPARE(MacroEntries(w.automationMenu()), QStringList{"Mark"});
		QVERIFY(w.RunMacro("automation/lua/local/Mark"));
		QCOMPARE(LineText(w.document(), 0), QString("marked"));

		// in the manager it is the file's own (L) and can be removed, which takes it off the file's list
		auto *manager = static_cast<AutomationDialog *>(w.AutomationManager());
		QCOMPARE(manager->list()->topLevelItem(0)->text(0), QString("L"));
		manager->list()->topLevelItem(0)->setSelected(true);
		QVERIFY(manager->removeButton()->isEnabled());
		manager->removeButton()->click();
		QVERIFY(w.LocalScripts().GetScripts().empty());
		QCOMPARE(QString::fromStdString(w.document().Ass().Properties.automation_scripts), QString());

		// a script added to the file is written as Aegisub writes it, beside the file with "~"
		w.LocalScripts().Add(automation::CreateFromFile(dir.filePath("local.lua").toStdString(), true));
		QCOMPARE(QString::fromStdString(w.document().Ass().Properties.automation_scripts), QString("~local.lua"));

		// a new file has none
		w.document().Undo();   // the mark: nothing to save, so nothing is asked
		w.NewDocument();
		QVERIFY(w.LocalScripts().GetScripts().empty());
		QCOMPARE(MacroEntries(w.automationMenu()), QStringList{T("No Automation macros loaded")});
	}

	void automationShipsAegisubsScriptsThatSuitPages() {
		using namespace suble_qt;
		QTemporaryDir dir;
		QDir(dir.path()).mkpath("autoload");
		for (const char *name : {"cleantags-autoload.lua", "macro-1-edgeblur.lua", "macro-2-mkfullwitdh.lua", "strip-tags.lua"})
			QVERIFY(QFile::copy(QStringLiteral(SUBLE_SOURCE_ROOT "/automation/autoload/") + name, dir.filePath("autoload/") + name));
		AutomationMessages().clear();
		Autoload(dir.filePath("autoload"));
		QVERIFY2(AutomationMessages().isEmpty(), qPrintable(AutomationMessages().join('\n')));
		for (auto const &script : automation::GlobalScripts().GetScripts())
			QVERIFY2(script->GetLoadedState(), qPrintable(QString::fromStdString(script->GetDescription())));

		MainWindow w;
		QVERIFY(w.OpenFile(WriteAssWithTags(dir, "{\\b1}{\\b1}Hi")));
		auto &doc = w.document();
		QCOMPARE(MacroEntries(w.automationMenu()),
		         (QStringList{"Add edgeblur", "Clean Tags", "Make fullwidth", "Strip tags"}));
		doc.SetSelection({0}, 0);
		QVERIFY(w.RunMacro("automation/lua/cleantags-autoload/Clean Tags"));
		QCOMPARE(LineText(doc, 0), QString("{\\b1\\b1}Hi"));   // Aegisub's cleantags joins the blocks
		QVERIFY(w.RunMacro("automation/lua/macro-1-edgeblur/Add edgeblur"));
		QCOMPARE(LineText(doc, 0), QString("{\\be1}{\\b1\\b1}Hi"));
		QVERIFY(w.RunMacro("automation/lua/strip-tags/Strip tags"));
		QCOMPARE(LineText(doc, 0), QString("Hi"));
		QString log;
		CloseProgressWhenDone(&log);
		QVERIFY(w.RunMacro("automation/lua/macro-2-mkfullwitdh/Make fullwidth"));
		automation::SetProgressWindowObserver(nullptr);
		QCOMPARE(LineText(doc, 0), QString::fromUtf8("Ｈｉ"));
		QVERIFY(log.contains("Processing line"));
		Autoload(QString());
	}
};
