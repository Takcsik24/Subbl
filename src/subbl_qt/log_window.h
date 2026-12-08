// Log window (Aegisub app/log): the messages of this run.
#pragma once
#include <QDialog>
#include <QStringList>

#include <functional>

class QPlainTextEdit;

namespace subbl_qt {

/// Collects the Qt messages of this run (qDebug, qWarning, ...) and whatever the app logs itself.
class Log {
public:
	/// Install the message handler; call it once, before the window is built.
	static void Install();
	static void Add(QString const &line);
	static QStringList Lines();
	static void Clear();
	/// Called with every new line, so an open window can follow (one window at a time).
	static void SetListener(std::function<void(QString const &)> listener);

	static constexpr int kMaxLines = 2000;
};

class LogWindow : public QDialog {
public:
	explicit LogWindow(QWidget *parent = nullptr);
	~LogWindow() override;
	QPlainTextEdit *text() const { return text_; }

private:
	QPlainTextEdit *text_ = nullptr;
};

}
