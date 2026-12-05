#include "screen_widget.h"

#include <QPaintEvent>
#include <QPainter>
#include <QScrollBar>

#include <algorithm>
#include <cmath>

namespace subbl_qt {

ScreenWidget::ScreenWidget(QWidget *parent) : QAbstractScrollArea(parent) {
	setFrameShape(QFrame::NoFrame);
	viewport()->setAutoFillBackground(false);
	connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { OnScrolled(); });
	connect(horizontalScrollBar(), &QScrollBar::valueChanged, this, [this] { viewport()->update(); });
}

void ScreenWidget::SetPages(std::vector<QImage> images, std::vector<subbl::Page> sizes) {
	images_ = std::move(images);
	sizes_ = std::move(sizes);
	overlays_.clear();
	if (current_page_ >= sizes_.size()) current_page_ = 0;
	Recompute();
}

void ScreenWidget::InvalidateOverlays() {
	overlays_.clear();
	viewport()->update();
}

void ScreenWidget::SetZoom(double zoom) {
	zoom_ = std::clamp(zoom, 0.25, 4.0);
	Recompute();
	ScrollToPage(current_page_);
}

void ScreenWidget::ResetPan() {
	horizontalScrollBar()->setValue(0);
	ScrollToPage(current_page_);
}

long long ScreenWidget::ContentWidth() const {
	long long widest = 0;
	for (auto const &p : sizes_) widest = std::max<long long>(widest, p.width);
	return std::llround(double(widest) * scale_);
}

void ScreenWidget::Recompute() {
	offsets_.clear();
	total_height_ = 0;
	scale_ = 1.0;
	long long widest = 0;
	for (auto const &p : sizes_) widest = std::max<long long>(widest, p.width);
	if (widest > 0 && viewport()->width() > 0) scale_ = zoom_ * double(viewport()->width()) / double(widest);
	double y = 0;
	for (auto const &p : sizes_) {
		offsets_.push_back(std::llround(y));
		y += double(p.height) * scale_;
	}
	total_height_ = std::llround(y);

	const bool was = programmatic_;
	programmatic_ = true;
	verticalScrollBar()->setRange(0, int(std::max<long long>(0, total_height_ - viewport()->height())));
	verticalScrollBar()->setPageStep(viewport()->height());
	horizontalScrollBar()->setRange(0, int(std::max<long long>(0, ContentWidth() - viewport()->width())));
	horizontalScrollBar()->setPageStep(viewport()->width());
	programmatic_ = was;
	viewport()->update();
}

void ScreenWidget::ScrollToPage(size_t index) {
	if (index >= sizes_.size()) return;
	current_page_ = index;
	const bool was = programmatic_;
	programmatic_ = true;
	verticalScrollBar()->setValue(int(std::min<long long>(offsets_[index], verticalScrollBar()->maximum())));
	programmatic_ = was;
	viewport()->update();
}

void ScreenWidget::OnScrolled() {
	viewport()->update();
	if (programmatic_ || sizes_.empty()) return;
	// The page under the top edge of the screen.
	const long long y = verticalScrollBar()->value();
	size_t page = size_t(std::upper_bound(offsets_.begin(), offsets_.end(), y) - offsets_.begin());
	page = page == 0 ? 0 : page - 1;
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
	long long x = content < viewport()->width() ? (viewport()->width() - w) / 2
	                                            : (content - w) / 2 - horizontalScrollBar()->value();
	return QRect(int(x), int(offsets_[index] - verticalScrollBar()->value()), w, h);
}

std::vector<ScreenWidget::OverlayImage> const& ScreenWidget::OverlayOf(size_t page) {
	auto it = overlays_.find(page);
	if (it != overlays_.end()) return it->second;
	std::vector<OverlayImage> result;
	if (renderer_) {
		subbl::Overlay overlay = renderer_->Render(sizes_[page], page);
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
	}
	return overlays_.emplace(page, std::move(result)).first->second;
}

void ScreenWidget::paintEvent(QPaintEvent *) {
	QPainter p(viewport());
	p.fillRect(viewport()->rect(), QColor(60, 60, 60));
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
		if (i < images_.size() && !images_[i].isNull()) p.drawImage(r, images_[i]);
		else p.fillRect(r, QColor(110, 110, 110));
		for (auto const &o : OverlayOf(i)) {
			QRectF target(r.x() + o.pos.x() * scale_, r.y() + o.pos.y() * scale_,
			              o.image.width() * scale_, o.image.height() * scale_);
			p.drawImage(target, o.image);
		}
	}
}

void ScreenWidget::resizeEvent(QResizeEvent *event) {
	QAbstractScrollArea::resizeEvent(event);
	const size_t page = current_page_;
	Recompute();
	ScrollToPage(page);
}

}
