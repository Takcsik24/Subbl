// Table model over a subbl::Document: columns #, Style, Text.
#pragma once
#include "subbl/document.h"

#include <QAbstractTableModel>

namespace subbl_qt {

class DocumentModel : public QAbstractTableModel {
public:
	enum Column { Number = 0, Style = 1, Text = 2, ColumnCount = 3 };

	explicit DocumentModel(subbl::Document &doc, QObject *parent = nullptr);

	int rowCount(QModelIndex const &parent = {}) const override;
	int columnCount(QModelIndex const &parent = {}) const override;
	QVariant data(QModelIndex const &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

	/// Tell the views what the document change did to the data.
	void Refresh(subbl::DocumentChange const &change);

private:
	subbl::Document &doc_;
};

}
