// The grid painted in Aegisub's colours (base_grid.cpp OnPaint): the standard, selection, comment and
// current-page backgrounds, the line number column, and the border around the active line.
#pragma once
#include <QColor>
#include <QPair>
#include <QStyledItemDelegate>

#include <functional>

namespace subbl_qt {

class GridDelegate : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;

	/// The line the caret is on; Aegisub draws a border around it. -1 for none.
	std::function<int()> active_row;
	/// True for a line of the page on the screen (Aegisub's subtitles visible in the frame).
	std::function<bool(int row)> on_current_page;

	/// Aegisub option "Subtitle/Grid/Highlight Subtitles in Frame" (default on).
	static bool HighlightsCurrentPage();
	static void SetHighlightsCurrentPage(bool on);

	/// Read the colour options again.
	void Reload();
	/// The colours a cell is painted in: the background first, then the text.
	QPair<QColor, QColor> ColoursOf(bool comment, bool current_page, int column, bool selected) const;

	void paint(QPainter *painter, QStyleOptionViewItem const &option, QModelIndex const &index) const override;

private:
	QColor standard_, selection_fg_, background_, selection_bg_, comment_, selected_comment_,
	       current_page_, left_column_, active_border_;
	bool loaded_ = false;
};

}
