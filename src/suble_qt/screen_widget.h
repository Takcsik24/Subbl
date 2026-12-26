// The screen: all pages stacked top to bottom (webtoon scrolling) with the subtitle overlay on top.
#pragma once
#include "visual_tools.h"

#include <algorithm>
#include "suble/page_layout.h"
#include "suble/page_renderer.h"

#include <QAbstractScrollArea>
#include <QElapsedTimer>
#include <QImage>

class QPainter;

#include <functional>
#include <optional>
#include <map>
#include <vector>

namespace suble_qt {

class ScreenWidget : public QAbstractScrollArea {
public:
	explicit ScreenWidget(QWidget *parent = nullptr);

	/// Page images (a null image is drawn as a grey placeholder) and the real page sizes.
	void SetPages(std::vector<QImage> images, std::vector<suble::Page> sizes);
	void SetRenderer(suble::PageRenderer *renderer) { renderer_ = renderer; }
	void InvalidateOverlays();
	/// Throw away just one page's overlay, which is all a line edit on that page can stale.
	void InvalidateOverlay(size_t page);   ///< call when the script changed

	size_t PageCount() const { return sizes_.size(); }
	size_t CurrentPage() const { return current_page_; }
	/// The page filling most of the screen right now (what CurrentPage follows while scrolling).
	size_t PageAtView() const;
	void ScrollToPage(size_t index);   ///< aligns the top of the page with the top of the screen

	/// Display pixels per page pixel (1.0 = 100%, the real size of the image).
	double Scale() const { return scale_; }
	/// Set the scale (clamped to 1.6%..10000%: window zoom times content zoom). `anchor` is a viewport point that stays where it is.
	void SetScale(double scale, std::optional<QPoint> anchor = std::nullopt);
	/// Scale at which the widest page just fits `width` pixels, by default never above 100% (no
	/// upscaling). `most` raises that ceiling for the detached screen, which fills its own window
	/// whatever size that is, as Aegisub's detached video display does.
	double FitScale(int width, double most = 1.0) const;
	/// How wide the widest page is, in its own pixels (0 with no pages).
	long long WidestPage() const;
	/// One page's own pixel size (empty when there is no such page).
	QSize PageSize(size_t index) const;
	void ResetPan();                   ///< like Aegisub's Reset Video Pan: fit the pages to the pane (up to 100%) and recentre
	void SetPageSpacing(int px);       ///< gap between pages, in page pixels
	int PageSpacing() const { return spacing_; }
	/// Width the screen needs to show the widest page whole at the current scale.
	int ContentWidth() const;
	/// Pixels the screen scrolls per mouse wheel step (a touchpad scrolls by its own pixel amount).
	int ScrollStep() const { return scroll_step_; }
	void SetScrollStep(int pixels);

	/// What the mouse wheel does over the screen, as Aegisub's Video options: 0 resizes the box, 1 reversed,
	/// 2 zooms, 3 reversed, 4 pans, 5 pans (X/Y swapped), 6 does nothing, 7 (Suble) scrolls the pages,
	/// 8 (Suble) scrolls the pages horizontally.
	enum WheelAction { ResizeBox, ResizeBoxReversed, Zoom, ZoomReversed, Pan, PanSwapped, Nothing, Scroll, ScrollHorizontal };
	void SetWheelActions(int plain, int ctrl, int shift);
	int VerticalMax() const;   ///< last scroll position that still shows pages (dragging may go beyond it)
	/// Resize-the-box actions: signed number of wheel notches (the main window steps the window zoom).
	std::function<void(int)> on_resize_wheel;

	/// Where page `index` is inside the viewport right now (may lie partly or fully outside it).
	QRect PageRect(size_t index) const;
	/// The page under a point of the viewport and where that point is on it, in page pixels.
	/// Nothing when the point is beside the pages or in the gap between two.
	std::optional<std::pair<size_t, QPointF>> PointOnPage(QPoint point) const;
	/// The same, but off the pages too: the point is measured against the page nearest it, so a handle
	/// in the room around a page can still be taken hold of.
	std::pair<size_t, QPointF> PointForTools(QPoint point) const;

	/// Called when the person scrolls to another page.
	std::function<void(size_t)> on_page_changed;
	/// Called when the screen widget changed size (the main window re-fits the pages if the option is on).
	std::function<void()> on_resized;
	/// Called whenever the scale changes (zoom actions, Ctrl+wheel, fit on resize).
	std::function<void(double)> on_scale_changed;
	/// Ctrl+wheel: the number of wheel notches (positive = zoom in) and where the pointer is. The main window
	/// steps the zoom and resizes the pane, as Aegisub's window zoom does.
	std::function<void(int, QPoint)> on_zoom_wheel;
	/// True when the mouse comes over the screen, false when it leaves it (Aegisub's visual tools autohide).
	std::function<void(bool)> on_hover;

	/// A bubble's number box: which page it is on, its top-left corner in page pixels, and the number.
	struct BubbleMark {
		size_t page;
		QPointF corner;
		int number;
		bool operator==(BubbleMark const &other) const {
			return page == other.page && corner == other.corner && number == other.number;
		}
	};
	/// The number boxes to draw over the pages. They are editor marks: RenderPage never draws them, so
	/// they stay out of snapshots, copies and exports (requirements section 9).
	void SetBubbleMarks(std::vector<BubbleMark> marks);
	std::vector<BubbleMark> const &BubbleMarks() const { return marks_; }

	/// Called on a double-click over a page: the page and the point on it, in page pixels.
	std::function<void(size_t page, QPointF point)> on_double_click;
	/// The visual tools: a press on a page (true when the tool took it), then moves and the release.
	std::function<bool(size_t page, QPointF point, QPoint view)> on_press;
	std::function<void(QPointF point, QPoint view)> on_drag;
	std::function<void()> on_release;

	/// What a visual tool wants drawn over the pages, in page pixels.
	struct ToolMarks {
		size_t page = 0;
		std::vector<VisualTools::Shape> shapes;   ///< what the rotation and clip tools draw
		std::vector<VisualTools::Marks::Point> points;   ///< the vector clip's control points
		std::vector<QPointF> triangles; ///< Aegisub's DRAG_BIG_TRIANGLE features (an \org point)
		std::vector<QPointF> small_circles;   ///< Aegisub's DRAG_SMALL_CIRCLE features (the clip's corners)
		size_t active_small_circle = size_t(-1);   ///< the one being dragged
		std::vector<QPointF> handles;   ///< Aegisub's position features: a square with a cross
		std::vector<bool> selected;     ///< which belong to selected lines
		size_t active_handle = size_t(-1);   ///< the one being dragged, drawn in its own colour
		QPointF scale_at;               ///< where the scale tool's guides go
		double scale_x = 0, scale_y = 0; ///< the line's \fscx and \fscy; zero means no scale UI
		bool operator==(ToolMarks const &o) const {
			return page == o.page && handles == o.handles && selected == o.selected && points == o.points &&
			       active_handle == o.active_handle && triangles == o.triangles &&
			       small_circles == o.small_circles && active_small_circle == o.active_small_circle &&
			       scale_at == o.scale_at && scale_x == o.scale_x && scale_y == o.scale_y &&
			       shapes.size() == o.shapes.size() &&
			       std::equal(shapes.begin(), shapes.end(), o.shapes.begin(),
			                  [](VisualTools::Shape const &a, VisualTools::Shape const &b) {
			                      return a.kind == b.kind && a.points == b.points &&
			                             a.radius == b.radius && a.inner == b.inner &&
			                             a.from_angle == b.from_angle && a.span == b.span &&
			                             a.pen == b.pen && a.fill == b.fill &&
			                             a.fill_alpha == b.fill_alpha && a.pen_width == b.pen_width &&
			                             a.pen_alpha == b.pen_alpha && a.dashed == b.dashed &&
			                             a.inverted == b.inverted && a.counts == b.counts;
			                  });
		}
	};
	void SetToolMarks(std::vector<ToolMarks> marks);
	std::vector<ToolMarks> const &CurrentToolMarks() const { return tool_marks_; }

	/// One page drawn at its real size: the image with the subtitles on top, the image alone (`raw`),
	/// or the subtitles alone on a transparent background (`subs_only`) — Aegisub's three PNG snapshots.
	QImage RenderPage(size_t index, bool raw = false, bool subs_only = false);

protected:
	void paintEvent(QPaintEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
	void wheelEvent(QWheelEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void mouseReleaseEvent(QMouseEvent *event) override;
	void mouseDoubleClickEvent(QMouseEvent *event) override;
	bool viewportEvent(QEvent *event) override;

private:
	struct OverlayImage { QPoint pos; QImage image; };
	std::vector<OverlayImage> const& OverlayOf(size_t page);
	/// Render one page's subtitles at `size`, without touching the cache.
	std::vector<OverlayImage> RenderOverlay(size_t page, suble::Page size);
	void DrawBubbleMarks(QPainter &painter);
	/// Page `index` scaled to `size`, kept for the next repaint.
	QImage const &ScaledPage(size_t index, QSize size);
	void DrawToolMarks(QPainter &painter);
	void Recompute();
	void Relayout();   ///< offsets and scroll ranges from the current scale
	void OnScrolled();

	std::vector<QImage> images_;
	std::vector<suble::Page> sizes_;
	std::vector<long long> offsets_;   ///< top of each page in display pixels
	long long total_height_ = 0;
	double scale_ = 1.0;
	int spacing_ = 0;
	int wheel_actions_[3] = {Scroll, Zoom, ScrollHorizontal};   // plain, Ctrl, Shift
	int scroll_step_ = 240;
	QPoint pan_from_;
	bool panning_ = false;
	size_t current_page_ = 0;
	bool programmatic_ = false;
	suble::PageRenderer *renderer_ = nullptr;
	std::vector<BubbleMark> marks_;
	std::vector<ToolMarks> tool_marks_;
	std::map<size_t, QImage> scaled_;   ///< pages at the size they are drawn
	double overlay_scale_ = 0;         ///< the zoom the cached overlays were rendered at
	bool tool_dragging_ = false;
	size_t tool_page_ = 0;
	// a drag asks for a new overlay every time, so the moves are thinned out to keep the screen alive
	QElapsedTimer drag_clock_;
	bool drag_pending_ = false;
	QPointF pending_page_;
	QPoint pending_view_;
	std::map<size_t, std::vector<OverlayImage>> overlays_;
};

}
