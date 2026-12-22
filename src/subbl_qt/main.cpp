#include "core_init.h"
#include "log_window.h"
#include "paths.h"
#include "translations.h"
#include "main_window.h"
#include "theme.h"

#include <QApplication>
#include <QFileOpenEvent>

#include <functional>
#include <utility>

namespace {

/// On macOS a file opened from the Finder (a double-clicked .subbl, one dropped on the Dock icon) does not
/// come on the command line: Qt hands it to the application as a FileOpen event, as wx hands Aegisub its
/// MacOpenFiles. Each one is opened as the command line's files are; any that come before the window is
/// up wait for it.
class SubblApplication final : public QApplication {
public:
	using QApplication::QApplication;

	void OpenWith(std::function<void(QStringList const &)> opener) {
		open_ = std::move(opener);
		if (!waiting_.isEmpty()) open_(std::exchange(waiting_, {}));
	}

protected:
	bool event(QEvent *event) override {
		if (event->type() == QEvent::FileOpen) {
			const QString file = static_cast<QFileOpenEvent *>(event)->file();
			if (open_) open_({file});
			else waiting_ << file;
			return true;
		}
		return QApplication::event(event);
	}

private:
	std::function<void(QStringList const &)> open_;
	QStringList waiting_;
};

}

int main(int argc, char **argv) {
	subbl_qt::Log::Install();
	subbl_qt::InitCore();
	SubblApplication app(argc, argv);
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
	app.OpenWith([&window](QStringList const &opened) { window.OpenFiles(opened); });
	return app.exec();
}
