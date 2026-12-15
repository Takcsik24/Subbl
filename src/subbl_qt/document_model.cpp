#include "document_model.h"

#include "ass_dialogue.h"
#include "i18n.h"

#include <QBrush>
#include <QColor>

namespace subbl_qt {

DocumentModel::DocumentModel(subbl::Document &doc, QObject *parent) : QAbstractTableModel(parent), doc_(doc) { }

int DocumentModel::rowCount(QModelIndex const &parent) const {
	return parent.isValid() ? 0 : doc_.LineCount();
}

int DocumentModel::columnCount(QModelIndex const &parent) const {
	return parent.isValid() ? 0 : ColumnCount;
}

QVariant DocumentModel::data(QModelIndex const &index, int role) const {
	if (!index.isValid()) return {};
	AssDialogue *line = doc_.Line(index.row());
	if (!line) return {};
	if (role == CommentRole) return line->Comment;
	if (role == Qt::TextAlignmentRole) return Alignment(index.column());
	// The warning mark is drawn beside the line number rather than put in front of it, so the number
	// stays where it is; its reasons are that cell's tooltip (requirements section 11).
	if (index.column() == Number) {
		const auto warning = warnings_.find(index.row());
		if (role == WarningRole) return warning == warnings_.end() ? QString() : warning->second;
		if (warning != warnings_.end() && role == Qt::ToolTipRole) return warning->second;
	}
	// The grid paints a commented line on its own background, as Aegisub does, so the text stays plain.
	if (role != Qt::DisplayRole && role != Qt::EditRole) return {};
	switch (index.column()) {
	case Number: return index.row() + 1;
	// Aegisub leaves a zero layer or margin empty, so the column takes no room when nobody uses it
	case Layer: return line->Layer ? QVariant(line->Layer) : QVariant(QString());
	case Style: return QString::fromStdString(line->Style.get());
	case Actor: return QString::fromStdString(line->Actor.get());
	case Effect: return QString::fromStdString(line->Effect.get());
	case MarginLeft: return line->Margin[0] ? QVariant(line->Margin[0]) : QVariant(QString());
	case MarginRight: return line->Margin[1] ? QVariant(line->Margin[1]) : QVariant(QString());
	case MarginVert: return line->Margin[2] ? QVariant(line->Margin[2]) : QVariant(QString());
	case Text: return TextForGrid(line->Text.get(), tag_mode_, hide_char_);
	}
	return {};
}

void DocumentModel::SetWarnings(std::map<int, QString> reasons) {
	if (reasons == warnings_) return;
	warnings_ = std::move(reasons);
	if (rowCount() > 0)
		Q_EMIT dataChanged(index(0, Number), index(rowCount() - 1, Number),
		                   {Qt::DisplayRole, Qt::ToolTipRole});
}

QString DocumentModel::TextForGrid(std::string const &text, int mode, QString const &symbol) {
	// Aegisub grid_column.cpp GridColumnText::Value
	QString str;
	if (mode == 0)
		str = QString::fromStdString(text);
	else {
		size_t start = 0, pos;
		while ((pos = text.find('{', start)) != std::string::npos) {
			str += QString::fromStdString(text.substr(start, pos - start));
			if (mode == 1) str += symbol;
			start = text.find('}', pos);
			if (start != std::string::npos) ++start;
		}
		if (start != std::string::npos) str += QString::fromStdString(text.substr(start));
	}
	if (str.size() > 512) str = str.left(512) + "...";
	return str;
}

void DocumentModel::SetTagMode(int mode) {
	if (mode < 0 || mode > 2 || mode == tag_mode_) return;
	tag_mode_ = mode;
	if (rowCount()) Q_EMIT dataChanged(index(0, Text), index(rowCount() - 1, Text));
}

void DocumentModel::SetHideChar(QString const &symbol) {
	if (symbol == hide_char_) return;
	hide_char_ = symbol;
	if (tag_mode_ == 1 && rowCount()) Q_EMIT dataChanged(index(0, Text), index(rowCount() - 1, Text));
}

int DocumentModel::Alignment(int column) {
	// Aegisub centres the number, the layer and the margins, and leaves the rest against the left
	// (GridColumn::Centered).
	const bool centred = column != Style && column != Actor && column != Effect && column != Text;
	return int((centred ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignVCenter);
}

QVariant DocumentModel::headerData(int section, Qt::Orientation orientation, int role) const {
	if (orientation != Qt::Horizontal) return {};
	// The heading sits over the text it names, not in the middle of the column: Qt centres a header by
	// itself, which leaves "Text" adrift in a column as wide as the rest of the grid.
	if (role == Qt::TextAlignmentRole) return Alignment(section);
	if (role != Qt::DisplayRole) return {};
	switch (section) {   // Aegisub's own headers (grid_column.cpp)
	case Number: return QStringLiteral("#");
	case Layer: return T("Layer");
	case Style: return T("Style");
	case Actor: return T("Actor");
	case Effect: return T("Effect");
	case MarginLeft: return T("Left");
	case MarginRight: return T("Right");
	case MarginVert: return T("Vert");
	case Text: return T("Text");
	}
	return {};
}

void DocumentModel::Refresh(subbl::DocumentChange const &change) {
	using Kind = subbl::DocumentChange::Kind;
	switch (change.kind) {
	case Kind::LineText:
		for (int row : change.rows)
			if (row >= 0 && row < rowCount()) Q_EMIT dataChanged(index(row, 0), index(row, ColumnCount - 1));
		break;
	case Kind::Everything:
	case Kind::LineStructure:
	case Kind::Styles:
		beginResetModel();
		endResetModel();
		break;
	default:
		break;
	}
}

}
