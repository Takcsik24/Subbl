#include "progress_dialog.h"

#include "i18n.h"

#include <libaegisub/background_runner.h>
#include <libaegisub/exception.h>

#include <QFrame>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <atomic>
#include <exception>
#include <thread>

namespace suble_qt {

/// The task's side (Aegisub's DialogProgressSink): everything it is told goes to the window on the
/// GUI thread.
class ProgressDialog::Sink final : public agi::ProgressSink {
	ProgressDialog *dialog_;
	std::atomic<bool> cancelled_{false};
	int progress_ = 0;

	template <class F> void Post(F f) { QMetaObject::invokeMethod(dialog_, std::move(f), Qt::QueuedConnection); }

public:
	explicit Sink(ProgressDialog *dialog) : dialog_(dialog) { }

	void SetTitle(std::string const &title) override {
		Post([d = dialog_, t = QString::fromStdString(title)] { d->SetTitleText(t); });
	}
	void SetMessage(std::string const &msg) override {
		Post([d = dialog_, t = QString::fromStdString(msg)] { d->SetMessageText(t); });
	}
	void SetProgress(int64_t cur, int64_t max) override {
		const int new_progress = std::clamp(static_cast<int>(double(cur) / max * 300), 0, 300);
		if (new_progress != progress_) {
			progress_ = new_progress;
			Post([d = dialog_, new_progress] { d->SetProgress(new_progress); });
		}
	}
	void Log(std::string const &str) override {
		Post([d = dialog_, t = QString::fromStdString(str)] { d->AddLog(t); });
	}
	bool IsCancelled() override { return cancelled_; }
	void Cancel() { cancelled_ = true; }
	void SetIndeterminate() override {
		Post([d = dialog_] { d->SetIndeterminate(); });
	}
};

ProgressDialog::ProgressDialog(QWidget *parent, QString const &title, QString const &message)
: QDialog(parent) {
	// Aegisub's is a dialog with a raised border and no caption (wxBORDER_RAISED)
	setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
	setWindowTitle(title);
	auto *frame = new QFrame(this);
	frame->setFrameStyle(QFrame::Panel | QFrame::Raised);
	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->addWidget(frame);

	title_ = new QLabel(title);
	title_->setAlignment(Qt::AlignCenter);
	// make the title a slightly larger font
	QFont title_font = title_->font();
	title_font.setPointSizeF(title_font.pointSizeF() * 1.375);
	title_font.setBold(true);
	title_->setFont(title_font);
	gauge_ = new QProgressBar;
	gauge_->setRange(0, 300);
	gauge_->setValue(0);
	gauge_->setTextVisible(false);
	gauge_->setMinimumSize(300, 20);
	text_ = new QLabel(message);
	text_->setAlignment(Qt::AlignCenter);
	cancel_ = new QPushButton(T("Cancel"));
	log_ = new QPlainTextEdit;
	log_->setReadOnly(true);
	log_->setMinimumSize(600, 240);
	log_->hide();

	auto *layout = new QVBoxLayout(frame);
	layout->addWidget(title_);
	layout->addWidget(gauge_);
	layout->addWidget(text_);
	layout->addWidget(cancel_, 0, Qt::AlignHCenter);
	layout->addWidget(log_);
	layout->setSizeConstraint(QLayout::SetFixedSize);

	connect(cancel_, &QPushButton::clicked, this, [this] { reject(); });
	tick_ = new QTimer(this);
	tick_->setInterval(30);
	connect(tick_, &QTimer::timeout, this, [this] { OnTick(); });
}

ProgressDialog::~ProgressDialog() = default;

void ProgressDialog::Run(std::function<void(agi::ProgressSink *)> task) {
	Sink ps(this);
	sink_ = &ps;
	running_ = true;
	cancel_->setText(T("Cancel"));
	cancel_->setEnabled(true);
	progress_current_ = progress_target_ = 0;
	gauge_->setRange(0, 300);
	gauge_->setValue(0);
	tick_->start();

	std::thread worker([this, &ps, &task] {
		try {
			task(&ps);
		}
		catch (agi::Exception const &e) {
			ps.Log(e.GetMessage());
		}
		catch (std::exception const &e) {
			ps.Log(e.what());
		}
		QMetaObject::invokeMethod(this, [this] { Finished(); }, Qt::QueuedConnection);
	});
	const int result = exec();
	worker.join();
	// anything the thread posted after the window closed has nowhere to go now
	running_ = false;
	sink_ = nullptr;
	tick_->stop();
	if (!result) throw agi::UserCancelException("Cancelled by user");
}

void ProgressDialog::Finished() {
	running_ = false;
	tick_->stop();
	// If it ran to completion and there is debug output, leave the window open so the person can read
	// the debug output, and switch the cancel button to a close button
	const bool cancelled = sink_ && sink_->IsCancelled();
	if (cancelled || (log_->document()->isEmpty() && pending_log_.isEmpty())) {
		done(!cancelled);
		return;
	}
	if (!pending_log_.isEmpty()) OnTick();
	cancel_->setText(T("Close"));
	cancel_->setEnabled(true);
	gauge_->setRange(0, 300);
	gauge_->setValue(300);
}

void ProgressDialog::reject() {
	if (!running_) {
		// the task is over: closing the window is no cancel any more
		done(1);
		return;
	}
	if (sink_) sink_->Cancel();
	cancel_->setEnabled(false);
	cancel_->setText(T("Cancelling..."));
}

void ProgressDialog::SetTitleText(QString const &text) { title_->setText(text); }
void ProgressDialog::SetMessageText(QString const &text) { text_->setText(text); }

void ProgressDialog::SetIndeterminate() {
	gauge_->setRange(0, 0);   // Qt's busy bar, for Aegisub's pulsing gauge
}

void ProgressDialog::SetProgress(int target) {
	if (gauge_->maximum() == 0) gauge_->setRange(0, 300);
	if (target == progress_target_) return;
	using namespace std::chrono;
	progress_anim_start_value_ = progress_current_;
	auto now = steady_clock::now();
	if (progress_target_ == 0)
		progress_anim_duration_ = 1000;
	else
		progress_anim_duration_ = std::max<int>(100, duration_cast<milliseconds>(now - progress_anim_start_time_).count() * 11 / 10);
	progress_anim_start_time_ = now;
	progress_target_ = target;
}

void ProgressDialog::AddLog(QString const &text) {
	pending_log_ += text;
	if (!running_) OnTick();
}

QString ProgressDialog::LogText() const { return log_->toPlainText() + pending_log_; }

void ProgressDialog::OnTick() {
	if (progress_current_ > progress_target_) {
		progress_current_ = progress_target_;
		gauge_->setValue(progress_current_);
	}
	else if (progress_current_ < progress_target_) {
		using namespace std::chrono;
		auto now = steady_clock::now();
		int ms = std::clamp<int>(duration_cast<milliseconds>(now - progress_anim_start_time_).count(), 0, progress_anim_duration_);
		int dist = (progress_target_ - progress_anim_start_value_) * ms / progress_anim_duration_;
		if (dist) {
			progress_current_ = progress_anim_start_value_ + dist;
			gauge_->setValue(progress_current_);
		}
	}

	if (pending_log_.isEmpty()) return;
	if (log_->isHidden()) log_->show();
	QTextCursor end = log_->textCursor();
	end.movePosition(QTextCursor::End);
	end.insertText(pending_log_);
	log_->setTextCursor(end);
	log_->verticalScrollBar()->setValue(log_->verticalScrollBar()->maximum());
	pending_log_.clear();
}

}
