// Fonts Collector (Aegisub dialog_fonts_collector.cpp).
#pragma once
#include <QDialog>
#include <QString>
#include <functional>

#include "subbl/font_collect.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;
class QTextEdit;

namespace subbl { class Document; }

namespace subbl_qt {

class FontsCollectorDialog : public QDialog {
public:
	/// `script_folder` is the folder of the open project, empty when it has never been saved.
	FontsCollectorDialog(subbl::Document &doc, QString const& script_folder, QWidget *parent = nullptr);

	QRadioButton *modeButton(int mode) const { return modes_[mode]; }
	QLineEdit *destinationEdit() const { return destination_; }
	QLabel *destinationLabel() const { return label_; }
	QPushButton *browseButton() const { return browse_; }
	QPushButton *startButton() const { return start_; }
	QTextEdit *log() const { return log_; }

	subbl::FontCollectMode Mode() const;
	/// Collect now and wait for it; gives what the log says.
	QString Run();
	void Start();

	std::function<QString(bool folder)> pick_destination;   ///< Browse...
	std::function<void(QString const& text)> warn;

private:
	void UpdateControls();
	void Append(QString const& text, int colour);

	subbl::Document &doc_;
	QString script_folder_;
	QRadioButton *modes_[5] = {};
	QLineEdit *destination_ = nullptr;
	QLabel *label_ = nullptr;
	QPushButton *browse_ = nullptr, *start_ = nullptr;
	QTextEdit *log_ = nullptr;
};

}
