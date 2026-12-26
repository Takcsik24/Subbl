// Aegisub's progress window (dialog_progress.cpp): a task runs on a background thread while this
// shows its title, a bar, a message and a Cancel button, and below them whatever the task logs.
#pragma once

#include <QDialog>
#include <QString>

#include <chrono>
#include <functional>

class QLabel;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QTimer;
namespace agi { class ProgressSink; }

namespace suble_qt {

class ProgressDialog final : public QDialog {
public:
	ProgressDialog(QWidget *parent, QString const &title, QString const &message = {});
	~ProgressDialog() override;

	/// Run the task and show the window until it is done. Throws agi::UserCancelException when the
	/// person cancelled it. When it ran to the end and logged something, the window stays open with
	/// a Close button so the log can be read, as Aegisub's does.
	void Run(std::function<void(agi::ProgressSink *)> task);

	// Used by the sink, on the GUI thread
	void SetTitleText(QString const &text);
	void SetMessageText(QString const &text);
	void SetProgress(int target);   ///< 0 to 300, as Aegisub's gauge
	void AddLog(QString const &text);
	void SetIndeterminate();

	QString LogText() const;
	QPushButton *CancelButton() const { return cancel_; }

protected:
	void reject() override;

private:
	class Sink;
	void OnTick();
	void Finished();

	QLabel *title_;
	QProgressBar *gauge_;
	QLabel *text_;
	QPushButton *cancel_;
	QPlainTextEdit *log_;
	QTimer *tick_;
	Sink *sink_ = nullptr;
	bool running_ = false;
	QString pending_log_;
	int progress_current_ = 0;
	int progress_target_ = 0;
	int progress_anim_start_value_ = 0;
	int progress_anim_duration_ = 1000;
	std::chrono::steady_clock::time_point progress_anim_start_time_;
};

}
