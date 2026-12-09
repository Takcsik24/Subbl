// Attachment List (Aegisub dialog_attachments.cpp): the files kept inside the script.
#pragma once
#include <QDialog>
#include <QString>
#include <QStringList>
#include <functional>

class QPushButton;
class QTreeWidget;

namespace subbl { class Document; }

namespace subbl_qt {

class AttachmentsDialog : public QDialog {
public:
	explicit AttachmentsDialog(subbl::Document &doc, QWidget *parent = nullptr);

	QTreeWidget *list() const { return list_; }
	QPushButton *attachFontButton() const { return attach_font_; }
	QPushButton *attachGraphicsButton() const { return attach_graphics_; }
	QPushButton *extractButton() const { return extract_; }
	QPushButton *deleteButton() const { return delete_; }

	void AttachFont() { Attach(true); }
	void AttachGraphics() { Attach(false); }
	void Extract();
	void DeleteSelected();

	// Hooks the tests replace; the defaults ask the person.
	std::function<QStringList(bool fonts)> pick_files;     ///< the files to attach
	std::function<QString()> pick_directory;               ///< where several attachments go
	std::function<QString(QString const& suggested)> pick_save_path;   ///< where one attachment goes
	std::function<bool(QString const& text)> confirm;
	std::function<void(QString const& text)> warn;

private:
	void Attach(bool fonts);
	void UpdateList();
	void UpdateButtons();
	std::vector<int> Selected() const;

	subbl::Document &doc_;
	QTreeWidget *list_ = nullptr;
	QPushButton *attach_font_ = nullptr, *attach_graphics_ = nullptr, *extract_ = nullptr, *delete_ = nullptr;
};

}
