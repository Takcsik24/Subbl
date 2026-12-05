#include "core_init.h"
#include "main_window.h"

#include <QApplication>

int main(int argc, char **argv) {
	subbl_qt::InitCore();
	QApplication app(argc, argv);
	QApplication::setOrganizationName("Subbl");
	QApplication::setApplicationName("Subbl");
	subbl_qt::MainWindow window;
	window.show();
	return app.exec();
}
