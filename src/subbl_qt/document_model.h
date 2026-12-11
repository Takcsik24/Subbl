// Table model over a subbl::Document: columns #, Style, Text.
#pragma once
#include "subbl/document.h"

#include <QAbstractTableModel>
#include <QString>

namespace subbl_qt {

class DocumentModel : public QAbstractTableModel {
public:
	enum Column { Number = 0, Style = 1, Text = 2, ColumnCount = 3 };
	/// True for a commented-out line, so the grid can paint it Aegisub's way.
	enum Role { CommentRole = Qt::UserRole + 1 };

	explicit DocumentModel(subbl::Document &doc, QObject *parent = nullptr);

	int rowCount(QModelIndex const &parent = {}) const override;
	int columnCount(QModelIndex const &parent = {}) const override;
	QVariant data(QModelIndex const &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

	/// Tell the views what the document change did to the data.
	void Refresh(subbl::DocumentChange const &change);

	/// Aegisub option "Subtitle/Grid/Hide Overrides": 0 shows the tags, 1 replaces each block with the symbol,
	/// 2 leaves them out.
	void SetTagMode(int mode);
	int TagMode() const { return tag_mode_; }
	/// Aegisub option "Subtitle/Grid/Hide Overrides Char" (default the sun symbol).
	void SetHideChar(QString const &symbol);
	QString HideChar() const { return hide_char_; }
	/// The text of a line as the grid shows it in the given mode.
	static QString TextForGrid(std::string const &text, int mode, QString const &symbol);

	static constexpr const char *kDefaultHideChar = "\xE2\x98\x80";   // U+2600 SUN, as in Aegisub

private:
	subbl::Document &doc_;
	int tag_mode_ = 1;   // Aegisub's default: simplify
	QString hide_char_ = QString::fromUtf8(kDefaultHideChar);
};

}
