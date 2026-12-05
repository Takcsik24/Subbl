// The screen: all pages stacked top to bottom (webtoon scrolling) with the subtitle overlay on top.
#pragma once
#include "subbl/page_layout.h"
#include "subbl/page_renderer.h"

#include <QAbstractScrollArea>
#include <QImage>

#include <functional>
#include <map>
#include <vector>

namespace subbl_qt {

class ScreenWidget : public QAbstractScrollArea {
public:
	explicit ScreenWidget(QWidget *parent = nullptr);

	/// Page images (a null image is drawn as a grey placeholder) and the real page sizes.
	void SetPages(std::vector<QImage> images, std::vector<subbl::Page> sizes);
	void SetRenderer(subbl::PageRenderer *renderer) { renderer_ = renderer; }
	void InvalidateOverlays();   ///< call when the script changed

	size_t PageCount() const { return sizes_.size(); }
	size_t CurrentPage() const { return current_page_; }
	void ScrollToPage(size_t index);   ///< aligns the top of the page with the top of the screen

	double Zoom() const { return zoom_; }
	void SetZoom(double zoom);         ///< 1.0 = fit the widest page to the width
	void ResetPan();

	/// Where page `index` is inside the viewport right now (may lie partly or fully outside it).
	QRect PageRect(size_t index) const;

	/// Called when the person scrolls to another page.
	std::function<void(size_t)> on_page_changed;

protected:
	void paintEvent(QPaintEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;

private:
	struct OverlayImage { QPoint pos; QImage image; };
	std::vector<OverlayImage> const& OverlayOf(size_t page);
	void Recompute();
	void OnScrolled();
	long long ContentWidth() const;

	std::vector<QImage> images_;
	std::vector<subbl::Page> sizes_;
	std::vector<long long> offsets_;   ///< top of each page in display pixels
	long long total_height_ = 0;
	double scale_ = 1.0;
	double zoom_ = 1.0;
	size_t current_page_ = 0;
	bool programmatic_ = false;
	subbl::PageRenderer *renderer_ = nullptr;
	std::map<size_t, std::vector<OverlayImage>> overlays_;
};

}
