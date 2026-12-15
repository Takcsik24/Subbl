#include "grid_delegate.h"

#include "colours.h"
#include "document_model.h"

#include <QPainter>
#include <QSettings>

namespace subbl_qt {

bool GridDelegate::HighlightsCurrentPage() {
	// Aegisub option "Subtitle/Grid/Highlight Subtitles in Frame": the lines of the page on the screen.
	return QSettings().value("grid/highlight_current_page", true).toBool();
}

void GridDelegate::SetHighlightsCurrentPage(bool on) {
	QSettings().setValue("grid/highlight_current_page", on);
}

void GridDelegate::Reload() {
	standard_ = colours::Get("Subtitle Grid/Standard");
	selection_fg_ = colours::Get("Subtitle Grid/Selection");
	background_ = colours::Get("Subtitle Grid/Background/Background");
	selection_bg_ = colours::Get("Subtitle Grid/Background/Selection");
	comment_ = colours::Get("Subtitle Grid/Background/Comment");
	selected_comment_ = colours::Get("Subtitle Grid/Background/Selected Comment");
	current_page_ = colours::Get("Subtitle Grid/Background/Inframe");
	left_column_ = colours::Get("Subtitle Grid/Left Column");
	active_border_ = colours::Get("Subtitle Grid/Active Border");
	loaded_ = true;
}

QPair<QColor, QColor> GridDelegate::ColoursOf(bool comment, bool current_page, int column,
                                              bool selected) const {
	if (!loaded_) const_cast<GridDelegate *>(this)->Reload();
	// Aegisub base_grid.cpp: a comment wins over the page highlight, and the selection over both.
	QColor background = background_;
	if (comment) background = selected ? selected_comment_ : comment_;
	else if (selected) background = selection_bg_;
	else if (current_page && HighlightsCurrentPage()) background = current_page_;
	// the line numbers have a column colour of their own, which the selection still covers
	if (column == DocumentModel::Number && !selected && !comment) background = left_column_;
	return {background, selected ? selection_fg_ : standard_};
}

int GridDelegate::WarningRoom(QFont const &font) {
	const QFontMetrics metrics(font);
	return metrics.horizontalAdvance(QString::fromUtf8(DocumentModel::kWarningMark)) + 4;
}

QSize GridDelegate::sizeHint(QStyleOptionViewItem const &option, QModelIndex const &index) const {
	QSize hint = QStyledItemDelegate::sizeHint(option, index);
	// the number column carries the room for the mark whether anything is wrong or not
	if (index.column() == DocumentModel::Number) hint.setWidth(hint.width() + WarningRoom(option.font));
	return hint;
}

void GridDelegate::paint(QPainter *painter, QStyleOptionViewItem const &option,
                         QModelIndex const &index) const {
	const bool selected = (option.state & QStyle::State_Selected) != 0;
	const bool comment = index.data(DocumentModel::CommentRole).toBool();
	const bool current_page = on_current_page && on_current_page(index.row());
	auto const colours = ColoursOf(comment, current_page, index.column(), selected);

	// The background is filled here rather than left to the style: with a style sheet on the view, Qt
	// paints the selection itself and would cover it.
	painter->fillRect(option.rect, colours.first);

	QStyleOptionViewItem opt(option);
	initStyleOption(&opt, index);
	opt.state &= ~QStyle::State_Selected;
	opt.backgroundBrush = Qt::NoBrush;
	opt.palette.setColor(QPalette::Base, colours.first);
	opt.palette.setColor(QPalette::Window, colours.first);
	opt.palette.setColor(QPalette::Text, colours.second);
	opt.palette.setColor(QPalette::HighlightedText, colours.second);
	// The line number keeps its place whether the line is warned about or not: the mark goes in room
	// kept for it at the left of the cell, and the number is centred in what is left.
	if (index.column() == DocumentModel::Number) {
		const int room = WarningRoom(opt.font);
		const QString warning = index.data(DocumentModel::WarningRole).toString();
		if (!warning.isEmpty()) {
			painter->save();
			painter->setPen(colours.second);
			painter->drawText(QRect(option.rect.left() + 2, option.rect.top(), room - 2, option.rect.height()),
			                  Qt::AlignCenter, QString::fromUtf8(DocumentModel::kWarningMark));
			painter->restore();
		}
		opt.rect = option.rect.adjusted(room, 0, 0, 0);
	}
	QStyledItemDelegate::paint(painter, opt, index);

	// Aegisub draws a border around the line the caret is on
	if (active_row && index.row() == active_row()) {
		painter->save();
		painter->setPen(QPen(active_border_));
		const QRect r = option.rect;
		painter->drawLine(r.topLeft(), r.topRight());
		painter->drawLine(r.bottomLeft(), r.bottomRight());
		if (index.column() == 0) painter->drawLine(r.topLeft(), r.bottomLeft());
		if (index.column() == index.model()->columnCount() - 1)
			painter->drawLine(r.topRight(), r.bottomRight());
		painter->restore();
	}
}

}
