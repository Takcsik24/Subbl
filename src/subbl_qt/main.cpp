#include "core_init.h"
#include "log_window.h"
#include "paths.h"
#include "translations.h"
#include "main_window.h"
#include "theme.h"

#include <QApplication>

int main(int argc, char **argv) {
	subbl_qt::Log::Install();
	subbl_qt::InitCore();
	QApplication app(argc, argv);
	QApplication::setOrganizationName("Subbl");
	QApplication::setApplicationName("Subbl");
	subbl_qt::paths::Init();   // ?data, ?user and the portable folder
	subbl_qt::language::Load();   // the interface language, before anything is built
	subbl_qt::theme::Apply();     // dark or light, before any window is built
	subbl_qt::MainWindow window;
	window.showMaximized();   // Aegisub starts maximized when it was left maximized; Subbl always does
	// the files it was started with, as Aegisub opens its command line once its window is up (main.cpp)
	QStringList files = QApplication::arguments();
	if (!files.isEmpty()) files.removeFirst();   // the program itself
	if (!files.isEmpty()) window.OpenFiles(files);
	return app.exec();
}
