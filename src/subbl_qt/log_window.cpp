#include "log_window.h"

#include "i18n.h"

#include <QDateTime>
#include <QDialogButtonBox>
#include <QMutex>
#include <QMutexLocker>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <functional>

namespace subbl_qt {

namespace {

QMutex &Lock() {
	static QMutex mutex;
	return mutex;
}

QStringList &Buffer() {
	static QStringList lines;
	return lines;
}

std::function<void(QString const &)> &Listener() {
	static std::function<void(QString const &)> listener;
	return listener;
}

QtMessageHandler g_previous = nullptr;

void Handler(QtMsgType type, QMessageLogContext const &context, QString const &message) {
	static const char *const kKind[] = {"debug", "warning", "critical", "fatal", "info"};
	const int i = type <= QtInfoMsg ? int(type) : 0;
	Log::Add(QString("%1  %2").arg(kKind[i], message));
	if (g_previous) g_previous(type, context, message);
}

}

void Log::Install() {
	static bool installed = false;
	if (installed) return;
	installed = true;
	g_previous = qInstallMessageHandler(Handler);
}

void Log::Add(QString const &line) {
	const QString stamped = QDateTime::currentDateTime().toString("hh:mm:ss") + "  " + line;
	{
		QMutexLocker guard(&Lock());
		Buffer() << stamped;
		while (Buffer().size() > kMaxLines) Buffer().removeFirst();
	}
	if (Listener()) Listener()(stamped);
}

QStringList Log::Lines() {
	QMutexLocker guard(&Lock());
	return Buffer();
}

void Log::Clear() {
	QMutexLocker guard(&Lock());
	Buffer().clear();
}

void Log::SetListener(std::function<void(QString const &)> listener) { Listener() = std::move(listener); }

LogWindow::LogWindow(QWidget *parent) : QDialog(parent) {
	setWindowTitle(T("Log window"));
	setObjectName("logWindow");
	text_ = new QPlainTextEdit(this);
	text_->setObjectName("logText");
	text_->setReadOnly(true);
	text_->setMinimumSize(640, 400);
	text_->setPlainText(Log::Lines().join("\n"));
	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	auto *clear = buttons->addButton(T("Clear"), QDialogButtonBox::ActionRole);
	clear->setObjectName("logClear");
	for (auto *b : buttons->buttons()) static_cast<QPushButton *>(b)->setAutoDefault(false);
	connect(clear, &QPushButton::clicked, this, [this] {
		Log::Clear();
		text_->clear();
	});
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	auto *lay = new QVBoxLayout(this);
	lay->addWidget(text_);
	lay->addWidget(buttons);
	Log::SetListener([this](QString const &line) { text_->appendPlainText(line); });
}

LogWindow::~LogWindow() { Log::SetListener(nullptr); }

}
