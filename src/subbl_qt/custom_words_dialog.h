// The words the person added to the dictionary, and a way to take them out again.
#pragma once
#include <QDialog>
#include <QString>
#include <functional>

class QListWidget;
class QPushButton;

namespace subbl_qt {

class CustomWordsDialog : public QDialog {
public:
	explicit CustomWordsDialog(QWidget *parent = nullptr);

	QListWidget *list() const { return list_; }
	QPushButton *removeButton() const { return remove_; }
	QPushButton *removeAllButton() const { return remove_all_; }

	void RemoveSelected();
	void RemoveAll();

	/// Asked before taking all of them out; the default asks the person.
	std::function<bool(QString const& text)> confirm;

private:
	void Fill();

	QListWidget *list_ = nullptr;
	QPushButton *remove_ = nullptr, *remove_all_ = nullptr;
};

}
