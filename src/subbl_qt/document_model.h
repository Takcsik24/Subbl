// Table model over a subbl::Document, with Aegisub's grid columns minus the ones that need timings:
// #, Layer, Style, Actor, Effect, Left, Right, Vert and Text (grid_column.cpp's order).
#pragma once
#include "subbl/document.h"

#include <QAbstractTableModel>
#include <map>
#include <QString>

namespace subbl_qt {

class DocumentModel : public QAbstractTableModel {
public:
	enum Column { Number = 0, Layer = 1, Style = 2, Actor = 3, Effect = 4,
	              MarginLeft = 5, MarginRight = 6, MarginVert = 7, Text = 8, ColumnCount = 9 };
	/// Where a column's text sits, for the cells and for the heading over them.
	static int Alignment(int column);
	/// The columns the header menu can turn off.
	static bool CanHide(int column) { return column != Number && column != Text; }
	/// The columns that go away by themselves when no line fills them, as Aegisub's zero-width ones do.
	/// The style is not one of them: every line has one, so it belongs beside the number and the text.
	static bool HidesWhenEmpty(int column) { return CanHide(column) && column != Style; }
	/// True for a commented-out line, so the grid can paint it Aegisub's way.
	enum Role {
		CommentRole = Qt::UserRole + 1,
		/// What is wrong with the line, for the mark the grid draws beside its number; empty for none.
		WarningRole,
	};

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

	/// What is wrong with which line (requirements section 11): the mark goes beside the line number,
	/// in room the grid keeps for it whether the line is warned about or not, and the text becomes
	/// that cell's tooltip. Rows not in the map carry no mark.
	void SetWarnings(std::map<int, QString> reasons);
	std::map<int, QString> const &Warnings() const { return warnings_; }
	static constexpr const char *kWarningMark = "\xE2\x9A\xA0";   // U+26A0 WARNING SIGN

	static constexpr const char *kDefaultHideChar = "\xE2\x98\x80";   // U+2600 SUN, as in Aegisub

private:
	subbl::Document &doc_;
	int tag_mode_ = 1;   // Aegisub's default: simplify
	QString hide_char_ = QString::fromUtf8(kDefaultHideChar);
	std::map<int, QString> warnings_;
};

}
