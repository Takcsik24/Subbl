#include "main_window.h"

#include <QApplication>

int main(int argc, char **argv) {
	QApplication app(argc, argv);
	QApplication::setApplicationName("Subbl");
	subbl_qt::MainWindow window;
	window.show();
	return app.exec();
}
