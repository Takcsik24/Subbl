#include "document_model.h"

#include "ass_dialogue.h"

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
	if (role == Qt::ForegroundRole && line->Comment) return QBrush(QColor(128, 128, 128));
	if (role != Qt::DisplayRole && role != Qt::EditRole) return {};
	switch (index.column()) {
	case Number: return index.row() + 1;
	case Style: return QString::fromStdString(line->Style.get());
	case Text: return QString::fromStdString(line->Text.get());
	}
	return {};
}

QVariant DocumentModel::headerData(int section, Qt::Orientation orientation, int role) const {
	if (orientation != Qt::Horizontal || role != Qt::DisplayRole) return {};
	switch (section) {
	case Number: return QStringLiteral("#");
	case Style: return QStringLiteral("Style");
	case Text: return QStringLiteral("Text");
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
