// Dictionaries (Subbl): fetch spell checker dictionaries from LibreOffice's collection, or update the
// ones already here. Aegisub has no such dialog; its dictionaries are installed by hand.
#pragma once
#include <QByteArray>
#include <QDialog>
#include <QString>
#include <QVector>
#include <functional>

class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;

namespace subbl_qt {

class DictionaryDialog : public QDialog {
public:
	struct Entry {
		QString code;    ///< en_US
		QString aff;     ///< path inside the collection
		QString dic;
		bool installed = false;
	};

	explicit DictionaryDialog(QWidget *parent = nullptr);

	QTreeWidget *list() const { return list_; }
	QPushButton *downloadButton() const { return download_; }
	QPushButton *removeButton() const { return remove_; }
	QLineEdit *filterEdit() const { return filter_; }
	QLabel *statusLabel() const { return status_; }
	QVector<Entry> const& Entries() const { return entries_; }

	/// Fetch one file; empty with `error` set when it could not be fetched. The tests put their own in.
	std::function<QByteArray(QString const& url, QString *error)> fetch;
	/// Download (or update) the picked dictionaries; gives how many were written.
	int DownloadSelected();
	/// Delete the picked dictionaries from the person's own folder; gives how many went.
	/// The ones that ship with Subbl stay.
	int RemoveSelected();

	/// Asked before deleting; the default asks the person.
	std::function<bool(QString const& text)> confirm;

	/// The catalogue that ships with the app: where each dictionary lives in the collection.
	static QVector<Entry> ReadCatalog();
	/// The address the files are fetched from.
	static QString RawBase();

private:
	void Fill();
	void UpdateButtons();

	QVector<Entry> entries_;
	QTreeWidget *list_ = nullptr;
	QLineEdit *filter_ = nullptr;
	QLabel *status_ = nullptr;
	QPushButton *download_ = nullptr, *remove_ = nullptr;
};

}
