#include "screen_widget.h"

#include "colours.h"

#include <QPainterPath>

#include <utility>

#include <QMouseEvent>
#include <QPaintEvent>
#include <QWheelEvent>
#include <QPainter>
#include <QScrollBar>

#include <algorithm>
#include <limits>
#include <cmath>

namespace suble_qt {

ScreenWidget::ScreenWidget(QWidget *parent) : QAbstractScrollArea(parent) {
	setFrameShape(QFrame::NoFrame);
	viewport()->setAutoFillBackground(false);
	SetScrollStep(scroll_step_);
	connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { OnScrolled(); });
	connect(horizontalScrollBar(), &QScrollBar::valueChanged, this, [this] { viewport()->update(); });
}

void ScreenWidget::SetPages(std::vector<QImage> images, std::vector<suble::Page> sizes) {
	images_ = std::move(images);
	sizes_ = std::move(sizes);
	overlays_.clear();
	scaled_.clear();
	if (current_page_ >= sizes_.size()) current_page_ = 0;
	Recompute();
	ScrollToPage(current_page_);
}

void ScreenWidget::InvalidateOverlay(size_t page) {
	overlays_.erase(page);
	viewport()->update();
}

void ScreenWidget::InvalidateOverlays() {
	overlays_.clear();
	viewport()->update();
}

int ScreenWidget::ContentWidth() const {
	long long widest = 0;
	for (auto const &p : sizes_) widest = std::max<long long>(widest, p.width);
	return int(std::llround(double(widest) * scale_));
}

void ScreenWidget::Recompute() {
	long long widest = 0;
	for (auto const &p : sizes_) widest = std::max<long long>(widest, p.width);
	(void)widest;   // the zoom stays as chosen when the pane is resized, like Aegisub's video
	Relayout();
}

void ScreenWidget::Relayout() {
	offsets_.clear();
	double y = 0;
	for (auto const &p : sizes_) {
		offsets_.push_back(std::llround(y));
		y += (double(p.height) + spacing_) * scale_;
	}
	total_height_ = sizes_.empty() ? 0 : std::llround(y - spacing_ * scale_);

	const bool was = programmatic_;
	programmatic_ = true;
	// Like Aegisub's video pan the picture can be dragged freely: it may leave the pane until a tenth of the pane
	// still shows it (Aegisub limits the pan to half the picture plus 40% of the pane).
	const long long vh = viewport()->height();
	verticalScrollBar()->setRange(int(-(vh * 9 / 10)), int(std::max<long long>(0, total_height_ - vh / 10)));
	verticalScrollBar()->setPageStep(viewport()->height());
	const int limit = ContentWidth() / 2 + int(viewport()->width() * 0.4);
	horizontalScrollBar()->setRange(-limit, limit);   // 0 = centred
	horizontalScrollBar()->setPageStep(viewport()->width());
	programmatic_ = was;
	viewport()->update();
}

void ScreenWidget::SetScrollStep(int pixels) {
	scroll_step_ = std::clamp(pixels, 20, 2000);
	verticalScrollBar()->setSingleStep(std::max(1, scroll_step_ / 3));
	horizontalScrollBar()->setSingleStep(std::max(1, scroll_step_ / 3));
}

void ScreenWidget::SetPageSpacing(int px) {
	spacing_ = std::max(0, px);
	const size_t page = current_page_;
	Relayout();
	ScrollToPage(page);
}

void ScreenWidget::SetScale(double scale, std::optional<QPoint> anchor) {
	scale = std::clamp(scale, 0.125 * 0.125, 100.0);   // window zoom 12.5%-1000% times content zoom 12.5%-1000%, as in Aegisub
	if (scale == scale_) return;
	// Keep the page point under the anchor where it is.
	QPoint at = anchor.value_or(QPoint(viewport()->width() / 2, 0));
	const double old = scale_;
	const double doc_y = (verticalScrollBar()->value() + at.y()) / old;
	// x measured from the centre of the pages (the centre sits at viewport/2 - horizontal value)
	const double doc_x = (at.x() - (viewport()->width() / 2.0 - horizontalScrollBar()->value())) / old;
	scale_ = scale;
	Relayout();
	const bool was = programmatic_;
	programmatic_ = true;
	verticalScrollBar()->setValue(int(std::llround(doc_y * scale_ - at.y())));
	horizontalScrollBar()->setValue(int(std::llround(viewport()->width() / 2.0 - (at.x() - doc_x * scale_))));
	programmatic_ = was;
	OnScrolled();
	if (on_scale_changed) on_scale_changed(scale_);
}

long long ScreenWidget::WidestPage() const {
	long long widest = 0;
	for (auto const &p : sizes_) widest = std::max<long long>(widest, p.width);
	return widest;
}

QSize ScreenWidget::PageSize(size_t index) const {
	if (index >= sizes_.size()) return {};
	return {sizes_[index].width, sizes_[index].height};
}

double ScreenWidget::FitScale(int width, double most) const {
	const long long widest = WidestPage();
	if (widest <= 0 || width <= 0) return 1.0;
	return std::clamp(double(width) / double(widest), 0.125, most);
}

void ScreenWidget::ResetPan() {
	SetScale(FitScale(viewport()->width()));
	horizontalScrollBar()->setValue(0);
	ScrollToPage(current_page_);
}

void ScreenWidget::ScrollToPage(size_t index) {
	if (index >= sizes_.size()) return;
	current_page_ = index;
	const bool was = programmatic_;
	programmatic_ = true;
	verticalScrollBar()->setValue(int(std::min<long long>(offsets_[index], VerticalMax())));
	programmatic_ = was;
	viewport()->update();
}

std::pair<size_t, QPointF> ScreenWidget::PointForTools(QPoint point) const {
	// Aegisub's display is the picture and nothing else, so its visual tools own every pixel of it.
	// Here the pages have room around them, and a handle dragged out into that room has to stay
	// usable, so a point off the pages is measured against the page nearest it.
	if (auto on = PointOnPage(point)) return *on;
	size_t page = PageAtView();
	for (size_t i = 0; i < sizes_.size(); ++i) {
		const QRect rect = PageRect(i);
		if (point.y() >= rect.top() && point.y() <= rect.bottom()) {
			page = i;
			break;
		}
	}
	const QRect rect = PageRect(page);
	return {page, QPointF((point.x() - rect.x()) / scale_, (point.y() - rect.y()) / scale_)};
}

std::optional<std::pair<size_t, QPointF>> ScreenWidget::PointOnPage(QPoint point) const {
	for (size_t i = 0; i < sizes_.size(); ++i) {
		const QRect rect = PageRect(i);
		if (!rect.contains(point)) continue;
		return std::pair{i, QPointF((point.x() - rect.x()) / scale_, (point.y() - rect.y()) / scale_)};
	}
	return std::nullopt;
}

size_t ScreenWidget::PageAtView() const {
	// The page that fills most of the screen. Suble shows the pages one under the other, so when they are
	// zoomed out several are on screen at once and the page under the top edge is not the one being read.
	const long long top = verticalScrollBar()->value();
	const long long bottom = top + viewport()->height();
	size_t best = 0;
	long long most = std::numeric_limits<long long>::min();
	for (size_t i = 0; i < sizes_.size(); ++i) {
		const long long page_top = offsets_[i];
		const long long page_bottom = page_top + std::llround(double(sizes_[i].height) * scale_);
		const long long shown = std::min(bottom, page_bottom) - std::max(top, page_top);
		if (shown > most) {   // a tie keeps the earlier page, which is the one scrolled to
			most = shown;
			best = i;
		}
	}
	return best;
}

void ScreenWidget::OnScrolled() {
	viewport()->update();
	if (programmatic_ || sizes_.empty()) return;
	const size_t page = PageAtView();
	if (page != current_page_) {
		current_page_ = page;
		if (on_page_changed) on_page_changed(page);
	}
}

QRect ScreenWidget::PageRect(size_t index) const {
	if (index >= sizes_.size()) return {};
	const int w = int(std::llround(double(sizes_[index].width) * scale_));
	const int h = int(std::llround(double(sizes_[index].height) * scale_));
	const long long content = ContentWidth();
	(void)content;
	const long long x = (viewport()->width() - w) / 2 - horizontalScrollBar()->value();   // pages are centred, 0 = centred
	return QRect(int(x), int(offsets_[index] - verticalScrollBar()->value()), w, h);
}

std::vector<ScreenWidget::OverlayImage> ScreenWidget::RenderOverlay(size_t page, suble::Page size) {
	std::vector<OverlayImage> result;
	if (!renderer_) return result;
	suble::Overlay overlay = renderer_->Render(size, page);
	for (auto const &m : overlay.images) {
		if (m.w <= 0 || m.h <= 0) continue;
		// libass colour is 0xRRGGBBAA where AA is transparency (0 = opaque).
		const int r = (m.color >> 24) & 0xFF, g = (m.color >> 16) & 0xFF, b = (m.color >> 8) & 0xFF;
		const int opacity = 255 - int(m.color & 0xFF);
		QImage img(m.w, m.h, QImage::Format_ARGB32_Premultiplied);
		for (int y = 0; y < m.h; ++y) {
			auto *row = reinterpret_cast<uint32_t *>(img.scanLine(y));
			for (int x = 0; x < m.w; ++x) {
				const int a = m.alpha[size_t(y) * size_t(m.w) + size_t(x)] * opacity / 255;
				row[x] = (uint32_t(a) << 24) | (uint32_t(r * a / 255) << 16) | (uint32_t(g * a / 255) << 8) | uint32_t(b * a / 255);
			}
		}
		result.push_back({QPoint(m.x, m.y), std::move(img)});
	}
	return result;
}

std::vector<ScreenWidget::OverlayImage> const& ScreenWidget::OverlayOf(size_t page) {
	// The screen's overlay is rendered at the size the page is shown at, not at the page's own size:
	// libass does a quarter of the work at half zoom, and the images are drawn without scaling.
	if (overlay_scale_ != scale_) {
		overlays_.clear();
		overlay_scale_ = scale_;
	}
	auto it = overlays_.find(page);
	if (it != overlays_.end()) return it->second;
	const QRect shown = PageRect(page);
	suble::Page size = sizes_[page];
	size.width = std::max(1, shown.width());
	size.height = std::max(1, shown.height());
	return overlays_.emplace(page, RenderOverlay(page, size)).first->second;
}

void ScreenWidget::paintEvent(QPaintEvent *) {
	QPainter p(viewport());
	p.fillRect(viewport()->rect(), Qt::black);   // like Aegisub behind the video
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	if (sizes_.empty()) {
		p.setPen(QColor(180, 180, 180));
		p.drawText(viewport()->rect(), Qt::AlignCenter, QStringLiteral("No images"));
		return;
	}
	const QRect view = viewport()->rect();
	for (size_t i = 0; i < sizes_.size(); ++i) {
		QRect r = PageRect(i);
		if (!r.intersects(view)) continue;
		if (i < images_.size() && !images_[i].isNull()) p.drawImage(r.topLeft(), ScaledPage(i, r.size()));
		else p.fillRect(r, QColor(110, 110, 110));
		for (auto const &o : OverlayOf(i)) p.drawImage(r.topLeft() + o.pos, o.image);
	}
	DrawBubbleMarks(p);
	DrawToolMarks(p);
}

QImage const &ScreenWidget::ScaledPage(size_t index, QSize size) {
	// Scaling a full page to the screen costs more than everything else in a repaint, and a drag asks
	// for repaints by the dozen, so each page is kept at the size it is being shown at.
	auto &cached = scaled_[index];
	if (cached.size() != size) {
		if (scaled_.size() > 12) {   // only the pages on screen are worth keeping
			auto kept = std::move(scaled_[index]);
			scaled_.clear();
			scaled_[index] = std::move(kept);
		}
		cached = images_[index].scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
	}
	return cached;
}

void ScreenWidget::SetToolMarks(std::vector<ToolMarks> marks) {
	if (marks == tool_marks_) return;
	tool_marks_ = std::move(marks);
	viewport()->update();
}

void ScreenWidget::DrawToolMarks(QPainter &p) {
	// Aegisub's own tool graphics: the position feature from visual_feature.cpp (DRAG_BIG_SQUARE) and
	// the scale guides from visual_tool_scale.cpp, in the colours of its Colour/Visual Tools options.
	const QColor kLinePrimary = colours::Get("Visual Tools/Lines Primary");
	const QColor kLineSecondary = colours::Get("Visual Tools/Lines Secondary");
	const QColor kHighlight = colours::Get("Visual Tools/Highlight Primary");
	const QColor kHighlightActive = colours::Get("Visual Tools/Highlight Secondary");

	const QRect view = viewport()->rect();
	for (auto const &marks : tool_marks_) {
		if (marks.page >= sizes_.size()) continue;
		const QRect page = PageRect(marks.page);
		if (!page.intersects(view)) continue;
		p.save();
		p.setRenderHint(QPainter::Antialiasing, true);
		// Aegisub draws its tools straight onto the video, so nothing it draws can leave the picture.
		// Suble's pages sit on a canvas with room around them, and the perspective grid in particular
		// runs off towards its vanishing point -- hundreds of thousands of pixels out -- so the page
		// has to do the clipping the video frame does there.
		p.setClipRect(page.intersected(view));

		// What the rotation and clip tools draw, in the order the tool put it in
		const QColor inks[] = {kLinePrimary, kLineSecondary, kHighlight, kHighlightActive, QColor(0, 0, 0)};
		const double shaded = colours::ShadedAreaAlpha();
		auto to_view = [&](QPointF point) {
			return QPointF(page.x() + point.x() * scale_, page.y() + point.y() * scale_);
		};
		for (auto const &shape : marks.shapes) {
			QColor pen_colour = inks[int(shape.pen)];
			pen_colour.setAlphaF(shape.pen_alpha);
			QPen pen(pen_colour, shape.pen_width);
			if (shape.dashed) pen.setStyle(Qt::DashLine);
			p.setPen(shape.pen_width > 0 ? pen : QPen(Qt::NoPen));
			QColor fill_colour = inks[int(shape.fill)];
			fill_colour.setAlphaF(shape.fill_alpha < 0 ? shaded : shape.fill_alpha);
			p.setBrush(shape.fill_alpha == 0 ? QBrush(Qt::NoBrush) : QBrush(fill_colour));

			switch (shape.kind) {
			case VisualTools::Shape::Kind::Line: {
				if (shape.points.size() < 2) break;
				const QPointF from = to_view(shape.points[0]), to = to_view(shape.points[1]);
				// A line that fades along its length: GL interpolates the vertex colours, a gradient
				// from end to end does the same here.
				if (shape.pen_alpha_end >= 0 && shape.pen_width > 0 && from != to) {
					QColor far_colour = pen_colour;
					far_colour.setAlphaF(shape.pen_alpha_end);
					QLinearGradient fade(from, to);
					fade.setColorAt(0, pen_colour);
					fade.setColorAt(1, far_colour);
					QPen fading(QBrush(fade), shape.pen_width);
					if (shape.dashed) fading.setStyle(Qt::DashLine);
					p.setPen(fading);
				}
				p.drawLine(from, to);
				break;
			}
			case VisualTools::Shape::Kind::Polyline:
			case VisualTools::Shape::Kind::Polygon: {
				QPolygonF path;
				for (auto const &point : shape.points) path << to_view(point);
				if (shape.kind == VisualTools::Shape::Kind::Polygon) p.drawPolygon(path);
				else p.drawPolyline(path);
				break;
			}
			case VisualTools::Shape::Kind::Rect:
				if (shape.points.size() >= 2)
					p.drawRect(QRectF(to_view(shape.points[0]), to_view(shape.points[1])).normalized());
				break;
			case VisualTools::Shape::Kind::Circle:
				if (!shape.points.empty()) p.drawEllipse(to_view(shape.points[0]), shape.radius, shape.radius);
				break;
			case VisualTools::Shape::Kind::Ring: {
				if (shape.points.empty()) break;
				// a ring is the space between two circles: the arc of the outer one and back along
				// the inner one, which fills the band and nothing inside it
				const QPointF at = to_view(shape.points[0]);
				QPainterPath ring;
				const QRectF outer(at.x() - shape.radius, at.y() - shape.radius,
				                   shape.radius * 2, shape.radius * 2);
				const QRectF inner(at.x() - shape.inner, at.y() - shape.inner,
				                   shape.inner * 2, shape.inner * 2);
				if (shape.span >= 360) {
					ring.addEllipse(outer);
					ring.addEllipse(inner);
					ring.setFillRule(Qt::OddEvenFill);
				}
				else {
					ring.arcMoveTo(outer, shape.from_angle);
					ring.arcTo(outer, shape.from_angle, shape.span);
					ring.arcTo(inner, shape.from_angle + shape.span, -shape.span);
					ring.closeSubpath();
				}
				p.drawPath(ring);
				break;
			}
			case VisualTools::Shape::Kind::Shade: {
				// the page, with the clip taken out of it: what is shaded is everything else
				QPainterPath shade;
				shade.addRect(QRectF(page));
				QPainterPath hole;
				size_t at = 0;
				for (int count : shape.counts) {
					QPolygonF polygon;
					for (int i = 0; i < count && at < shape.points.size(); ++i, ++at)
						polygon << to_view(shape.points[at]);
					hole.addPolygon(polygon);
				}
				hole.closeSubpath();
				p.drawPath(shape.inverted ? hole : shade.subtracted(hole));
				break;
			}
			}
		}

		// The vector clip's control points: a small square for a bezier's handle, a small circle for
		// a point the shape runs through (visual_tool_vector_clip.cpp Draw)
		for (auto const &point : marks.points) {
			const QPointF at = to_view(point.at);
			QColor fill = point.state == 2 ? kHighlight : point.state == 1 ? kHighlightActive : kLinePrimary;
			fill.setAlphaF(0.6f);
			QColor edge = point.state == 0 ? kLinePrimary : fill;
			edge.setAlphaF(0.5f);
			p.setPen(QPen(edge, 1));
			p.setBrush(fill);
			if (point.square) p.drawRect(QRectF(at.x() - 3, at.y() - 3, 6, 6));
			else p.drawEllipse(at, 2, 2);
		}

		// Aegisub's DRAG_BIG_TRIANGLE feature, which the rotation tools put on the \org point
		for (QPointF const &point : marks.triangles) {
			const QPointF at = to_view(point);
			QColor fill = kHighlight;
			fill.setAlphaF(0.3f);
			p.setPen(QPen(kLineSecondary, 1));
			p.setBrush(fill);
			QPolygonF triangle;
			triangle << QPointF(at.x(), at.y() - 10) << QPointF(at.x() + 9, at.y() + 5)
			         << QPointF(at.x() - 9, at.y() + 5);
			p.drawPolygon(triangle);
		}

		// Aegisub's DRAG_SMALL_CIRCLE feature, the clip's corners: a circle of 3 pixels, filled as
		// DrawAllFeatures fills a feature, the brighter highlight for the one being dragged
		for (size_t i = 0; i < marks.small_circles.size(); ++i) {
			const QPointF at = to_view(marks.small_circles[i]);
			QColor fill = i == marks.active_small_circle ? kHighlightActive : kHighlight;
			fill.setAlphaF(0.3f);
			p.setPen(QPen(kLineSecondary, 1));
			p.setBrush(fill);
			p.drawEllipse(at, 3, 3);
		}

		for (size_t i = 0; i < marks.handles.size(); ++i) {
			const QPointF at(page.x() + marks.handles[i].x() * scale_,
			                 page.y() + marks.handles[i].y() * scale_);
			p.setPen(QPen(kLineSecondary, 1));
			// as Aegisub fills them: the one being dragged, the lines that are selected, the rest
			QColor fill = kHighlight;
			if (i == marks.active_handle) fill = kHighlightActive;
			else if (i < marks.selected.size() && marks.selected[i]) fill = kLinePrimary;
			fill.setAlphaF(0.3f);
			p.setBrush(fill);
			p.drawRect(QRectF(at.x() - 6, at.y() - 6, 12, 12));
			p.drawLine(QPointF(at.x(), at.y() - 12), QPointF(at.x(), at.y() + 12));
			p.drawLine(QPointF(at.x() - 12, at.y()), QPointF(at.x() + 12, at.y()));
		}

		if (marks.scale_x > 0 || marks.scale_y > 0) {
			// visual_tool_scale.cpp Draw(): a 160 pixel square of guides, kept on screen
			const double base_len = 160, guide = 10, half = base_len / 2;
			const double minor = half + guide * 1.5;
			QPointF at(page.x() + marks.scale_at.x() * scale_, page.y() + marks.scale_at.y() * scale_);
			at.setX(std::clamp(at.x(), double(half + guide), double(view.width() - half - guide * 3)));
			at.setY(std::clamp(at.y(), double(half + guide), double(view.height() - half - guide * 3)));
			p.translate(at);

			const double half_x = marks.scale_x * base_len / 200, half_y = marks.scale_y * base_len / 200;
			p.setPen(QPen(kLinePrimary, 2));
			p.drawLine(QPointF(minor, -half_y), QPointF(minor, half_y));
			p.drawLine(QPointF(-half_x, minor), QPointF(half_x, minor));

			QColor fill = kHighlight;
			fill.setAlphaF(0.3f);
			p.setPen(QPen(kLineSecondary, 1));
			p.setBrush(fill);
			for (QPointF const &end : {QPointF(minor, -half_y), QPointF(minor, half_y),
			                           QPointF(-half_x, minor), QPointF(half_x, minor)})
				p.drawEllipse(end, 4, 4);

			p.drawRect(QRectF(half, -half, guide, base_len));   // the guides keep the same fill
			p.drawRect(QRectF(-half, half, base_len, guide));

			p.setPen(QPen(kLineSecondary, 2));   // the feet
			p.drawLine(QPointF(half + guide, -half), QPointF(half + guide * 1.5, -half));
			p.drawLine(QPointF(half + guide, half), QPointF(half + guide * 1.5, half));
			p.drawLine(QPointF(-half, half + guide), QPointF(-half, half + guide * 1.5));
			p.drawLine(QPointF(half, half + guide), QPointF(half, half + guide * 1.5));
		}
		p.restore();
	}
}

void ScreenWidget::SetBubbleMarks(std::vector<BubbleMark> marks) {
	if (marks == marks_) return;
	marks_ = std::move(marks);
	viewport()->update();
}

void ScreenWidget::DrawBubbleMarks(QPainter &p) {
	// A small black box with the number above the bubble's corner, the same size at any zoom
	// (requirements section 9). It is drawn here and never in RenderPage, so snapshots stay clean.
	if (marks_.empty()) return;
	const QRect view = viewport()->rect();
	QFont font = p.font();
	font.setPixelSize(11);
	p.setFont(font);
	const QFontMetrics metrics(font);
	for (auto const &mark : marks_) {
		if (mark.page >= sizes_.size()) continue;
		const QRect page = PageRect(mark.page);
		if (!page.intersects(view)) continue;
		const QString number = QString::number(mark.number);
		const int width = std::max(14, metrics.horizontalAdvance(number) + 8);
		const QRect box(int(page.x() + mark.corner.x() * scale_),
		                int(page.y() + mark.corner.y() * scale_) - 17, width, 15);
		if (!box.intersects(view)) continue;
		p.fillRect(box, QColor(0, 0, 0, 200));
		p.setPen(Qt::white);
		p.drawText(box, Qt::AlignCenter, number);
	}
}

void ScreenWidget::mouseDoubleClickEvent(QMouseEvent *event) {
	if (event->button() != Qt::LeftButton || !on_double_click) {
		QAbstractScrollArea::mouseDoubleClickEvent(event);
		return;
	}
	const auto where = PointForTools(event->pos());
	on_double_click(where.first, where.second);
}

bool ScreenWidget::viewportEvent(QEvent *event) {
	// Aegisub video_display: the visual tools can hide while the mouse is away from the video.
	if (event->type() == QEvent::Enter && on_hover) on_hover(true);
	else if (event->type() == QEvent::Leave && on_hover) on_hover(false);
	return QAbstractScrollArea::viewportEvent(event);
}

QImage ScreenWidget::RenderPage(size_t index, bool raw, bool subs_only) {
	if (index >= sizes_.size()) return {};
	const suble::Page page = sizes_[index];
	if (page.width <= 0 || page.height <= 0) return {};
	QImage out(page.width, page.height, QImage::Format_ARGB32_Premultiplied);
	out.fill(subs_only ? Qt::transparent : Qt::black);
	QPainter p(&out);
	if (!subs_only && index < images_.size() && !images_[index].isNull())
		p.drawImage(QRect(0, 0, page.width, page.height), images_[index]);
	// a snapshot is the page at its own size, so its overlay is rendered afresh, not taken from the
	// screen's cache, which holds it at the size it is being shown at
	if (!raw)
		for (auto const &o : RenderOverlay(index, page)) p.drawImage(o.pos, o.image);
	return out;
}

void ScreenWidget::resizeEvent(QResizeEvent *event) {
	QAbstractScrollArea::resizeEvent(event);
	const size_t page = current_page_;
	Recompute();
	if (on_resized) on_resized();
	ScrollToPage(page);
}

int ScreenWidget::VerticalMax() const {
	return int(std::max<long long>(0, total_height_ - viewport()->height()));
}

void ScreenWidget::SetWheelActions(int plain, int ctrl, int shift) {
	wheel_actions_[0] = plain;
	wheel_actions_[1] = ctrl;
	wheel_actions_[2] = shift;
}

void ScreenWidget::wheelEvent(QWheelEvent *event) {
	// Aegisub video_display.cpp OnMouseWheel: Ctrl+Shift does nothing, otherwise the action of the modifier.
	const bool ctrl = event->modifiers() & Qt::ControlModifier;
	const bool shift = event->modifiers() & Qt::ShiftModifier;
	event->accept();
	if (ctrl && shift) return;
	const int action = wheel_actions_[ctrl ? 1 : shift ? 2 : 0];
	const bool horizontal_axis = event->angleDelta().y() == 0 && event->angleDelta().x() != 0;
	const int steps = int(std::lround((horizontal_axis ? event->angleDelta().x() : event->angleDelta().y()) / 120.0));
	switch (action) {
	case ResizeBox:
	case ResizeBoxReversed:
		if (steps != 0 && on_resize_wheel) on_resize_wheel(action == ResizeBoxReversed ? -steps : steps);
		break;
	case Zoom:
	case ZoomReversed: {
		const int s = action == ZoomReversed ? -steps : steps;
		if (s != 0 && on_zoom_wheel) on_zoom_wheel(s, event->position().toPoint());
		else if (s != 0) SetScale(scale_ * std::max(0.125, 1 + 0.125 * s), event->position().toPoint());
		break;
	}
	case Pan:
	case PanSwapped: {
		// Aegisub pans 5 pixels per notch; the picture moves with the wheel direction.
		const int distance = 5 * steps;
		int px = horizontal_axis ? -distance : 0, py = horizontal_axis ? 0 : distance;
		if (action == PanSwapped) std::swap(px, py);
		horizontalScrollBar()->setValue(horizontalScrollBar()->value() - px);
		verticalScrollBar()->setValue(verticalScrollBar()->value() - py);
		break;
	}
	case Scroll: {
		// Our own step size: Qt's default (three small steps per notch) is far too slow on tall pages.
		QScrollBar *bar = verticalScrollBar();
		int delta = 0;
		if (!event->pixelDelta().isNull()) delta = event->pixelDelta().y();
		else delta = int(std::lround(event->angleDelta().y() / 120.0 * scroll_step_));
		if (delta != 0) {
			// wheel scrolling stays inside the pages; only dragging goes beyond
			const int v = bar->value();
			bar->setValue(std::clamp(v - delta, std::min(0, v), std::max(VerticalMax(), v)));
		}
		break;
	}
	case ScrollHorizontal: {
		// Suble: sideways with the same step as the plain wheel. The picture can go as far sideways as dragging
		// takes it (the scroll bar's own range), so the wheel still moves when the pages are narrower than the pane.
		QScrollBar *bar = horizontalScrollBar();
		const int delta = int(std::lround(steps * double(scroll_step_)));
		if (delta != 0) bar->setValue(bar->value() - delta);
		break;
	}
	default:
		break;
	}
}

void ScreenWidget::mousePressEvent(QMouseEvent *event) {
	if (event->button() == Qt::LeftButton && on_press) {
		const auto where = PointForTools(event->pos());
		if (on_press(where.first, where.second, event->pos())) {
			tool_dragging_ = true;
			tool_page_ = where.first;
			drag_clock_.start();
			drag_pending_ = false;
			event->accept();
			return;
		}
	}
	if (event->button() == Qt::MiddleButton) {
		panning_ = true;
		pan_from_ = event->pos();
		viewport()->setCursor(Qt::ClosedHandCursor);
		event->accept();
		return;
	}
	QAbstractScrollArea::mousePressEvent(event);
}

void ScreenWidget::mouseMoveEvent(QMouseEvent *event) {
	if (tool_dragging_ && on_drag) {
		// outside the pages the drag keeps going, measured against the page it started on
		const QRect page = PageRect(tool_page_);
		const QPointF on_page((event->pos().x() - page.x()) / scale_,
		                      (event->pos().y() - page.y()) / scale_);
		// Every step re-renders the page, so they are thinned to 25 a second; the one left over is
		// applied when the button comes up, so the line lands exactly where it was dropped.
		if (drag_clock_.isValid() && drag_clock_.elapsed() < 40) {
			drag_pending_ = true;
			pending_page_ = on_page;
			pending_view_ = event->pos();
			event->accept();
			return;
		}
		drag_clock_.restart();
		drag_pending_ = false;
		on_drag(on_page, event->pos());
		event->accept();
		return;
	}
	if (panning_) {
		QPoint d = event->pos() - pan_from_;
		pan_from_ = event->pos();
		horizontalScrollBar()->setValue(horizontalScrollBar()->value() - d.x());
		verticalScrollBar()->setValue(verticalScrollBar()->value() - d.y());
		event->accept();
		return;
	}
	QAbstractScrollArea::mouseMoveEvent(event);
}

void ScreenWidget::mouseReleaseEvent(QMouseEvent *event) {
	if (tool_dragging_ && event->button() == Qt::LeftButton) {
		tool_dragging_ = false;
		if (drag_pending_ && on_drag) on_drag(pending_page_, pending_view_);
		drag_pending_ = false;
		drag_clock_.invalidate();
		if (on_release) on_release();
		event->accept();
		return;
	}
	if (panning_ && event->button() == Qt::MiddleButton) {
		panning_ = false;
		viewport()->unsetCursor();
		event->accept();
		return;
	}
	QAbstractScrollArea::mouseReleaseEvent(event);
}

}
