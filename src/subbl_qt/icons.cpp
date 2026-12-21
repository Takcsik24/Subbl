// Copyright (c) 2026, the Subbl authors
//
// Permission to use, copy, modify, and distribute this software for any purpose with or without
// fee is hereby granted, provided that the above copyright notice and this permission notice
// appear in all copies.
//
// THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS
// SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE
// AUTHOR BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
// WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT,
// NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE
// OF THIS SOFTWARE.
//
// Aegisub Project http://www.aegisub.org/

/// @file icons.cpp
/// @brief The toolbar icons, out of the pictures packed into the program
/// @ingroup subbl_qt

#include "subbl_qt/icons.h"

#include "libresrc.h"

#include <QApplication>
#include <QHash>
#include <QIconEngine>
#include <QImage>
#include <QPainter>
#include <QPalette>
#include <QPixmap>

namespace subbl_qt {
namespace {

struct Picture {
	const unsigned char *data;
	size_t size;
};

struct Packed {
	const char *name;
	std::initializer_list<Picture> pictures;
};

#define BLOB(a) Picture{a, sizeof(a)}

/// Every picture this program shows on a button, under the name Aegisub's command gives it. Each
/// is packed at the sizes Aegisub packs it at -- 16, 20, 24, 32, 48 and 64 -- so a button takes the
/// one that fits rather than stretching another, and the sizes the pictures from the perspective
/// tool's own set were drawn at are the ones listed for them.
const Packed packed[] = {
    // the edit box's own buttons
    {"button_color_one", {BLOB(button_color_one_16), BLOB(button_color_one_20), BLOB(button_color_one_24), BLOB(button_color_one_32), BLOB(button_color_one_48), BLOB(button_color_one_64)}},
    {"button_color_two", {BLOB(button_color_two_16), BLOB(button_color_two_20), BLOB(button_color_two_24), BLOB(button_color_two_32), BLOB(button_color_two_48), BLOB(button_color_two_64)}},
    {"button_color_three", {BLOB(button_color_three_16), BLOB(button_color_three_20), BLOB(button_color_three_24), BLOB(button_color_three_32), BLOB(button_color_three_48), BLOB(button_color_three_64)}},
    {"button_color_four", {BLOB(button_color_four_16), BLOB(button_color_four_20), BLOB(button_color_four_24), BLOB(button_color_four_32), BLOB(button_color_four_48), BLOB(button_color_four_64)}},
    {"button_bold", {BLOB(button_bold_16), BLOB(button_bold_20), BLOB(button_bold_24), BLOB(button_bold_32), BLOB(button_bold_48), BLOB(button_bold_64)}},
    {"button_italics", {BLOB(button_italics_16), BLOB(button_italics_20), BLOB(button_italics_24), BLOB(button_italics_32), BLOB(button_italics_48), BLOB(button_italics_64)}},
    {"button_underline", {BLOB(button_underline_16), BLOB(button_underline_20), BLOB(button_underline_24), BLOB(button_underline_32), BLOB(button_underline_48), BLOB(button_underline_64)}},
    {"button_strikeout", {BLOB(button_strikeout_16), BLOB(button_strikeout_20), BLOB(button_strikeout_24), BLOB(button_strikeout_32), BLOB(button_strikeout_48), BLOB(button_strikeout_64)}},
    {"button_fontname", {BLOB(button_fontname_16), BLOB(button_fontname_20), BLOB(button_fontname_24), BLOB(button_fontname_32), BLOB(button_fontname_48), BLOB(button_fontname_64)}},
    {"button_audio_commit", {BLOB(button_audio_commit_16), BLOB(button_audio_commit_20), BLOB(button_audio_commit_24), BLOB(button_audio_commit_32), BLOB(button_audio_commit_48), BLOB(button_audio_commit_64)}},
    {"new_toolbutton", {BLOB(new_toolbutton_16), BLOB(new_toolbutton_20), BLOB(new_toolbutton_24), BLOB(new_toolbutton_32), BLOB(new_toolbutton_48), BLOB(new_toolbutton_64)}},
    {"open_toolbutton", {BLOB(open_toolbutton_16), BLOB(open_toolbutton_20), BLOB(open_toolbutton_24), BLOB(open_toolbutton_32), BLOB(open_toolbutton_48), BLOB(open_toolbutton_64)}},
    {"save_toolbutton", {BLOB(save_toolbutton_16), BLOB(save_toolbutton_20), BLOB(save_toolbutton_24), BLOB(save_toolbutton_32), BLOB(save_toolbutton_48), BLOB(save_toolbutton_64)}},
    {"zoom_in_button", {BLOB(zoom_in_button_16), BLOB(zoom_in_button_20), BLOB(zoom_in_button_24), BLOB(zoom_in_button_32), BLOB(zoom_in_button_48), BLOB(zoom_in_button_64)}},
    {"zoom_out_button", {BLOB(zoom_out_button_16), BLOB(zoom_out_button_20), BLOB(zoom_out_button_24), BLOB(zoom_out_button_32), BLOB(zoom_out_button_48), BLOB(zoom_out_button_64)}},
    {"style_toolbutton", {BLOB(style_toolbutton_16), BLOB(style_toolbutton_20), BLOB(style_toolbutton_24), BLOB(style_toolbutton_32), BLOB(style_toolbutton_48), BLOB(style_toolbutton_64)}},
    {"properties_toolbutton", {BLOB(properties_toolbutton_16), BLOB(properties_toolbutton_20), BLOB(properties_toolbutton_24), BLOB(properties_toolbutton_32), BLOB(properties_toolbutton_48), BLOB(properties_toolbutton_64)}},
    {"attach_button", {BLOB(attach_button_16), BLOB(attach_button_20), BLOB(attach_button_24), BLOB(attach_button_32), BLOB(attach_button_48), BLOB(attach_button_64)}},
    {"font_collector_button", {BLOB(font_collector_button_16), BLOB(font_collector_button_20), BLOB(font_collector_button_24), BLOB(font_collector_button_32), BLOB(font_collector_button_48), BLOB(font_collector_button_64)}},
    {"automation_toolbutton", {BLOB(automation_toolbutton_16), BLOB(automation_toolbutton_20), BLOB(automation_toolbutton_24), BLOB(automation_toolbutton_32), BLOB(automation_toolbutton_48), BLOB(automation_toolbutton_64)}},
    {"styling_toolbutton", {BLOB(styling_toolbutton_16), BLOB(styling_toolbutton_20), BLOB(styling_toolbutton_24), BLOB(styling_toolbutton_32), BLOB(styling_toolbutton_48), BLOB(styling_toolbutton_64)}},
    {"translation_toolbutton", {BLOB(translation_toolbutton_16), BLOB(translation_toolbutton_20), BLOB(translation_toolbutton_24), BLOB(translation_toolbutton_32), BLOB(translation_toolbutton_48), BLOB(translation_toolbutton_64)}},
    {"spellcheck_toolbutton", {BLOB(spellcheck_toolbutton_16), BLOB(spellcheck_toolbutton_20), BLOB(spellcheck_toolbutton_24), BLOB(spellcheck_toolbutton_32), BLOB(spellcheck_toolbutton_48), BLOB(spellcheck_toolbutton_64)}},
    {"options_button", {BLOB(options_button_16), BLOB(options_button_20), BLOB(options_button_24), BLOB(options_button_32), BLOB(options_button_48), BLOB(options_button_64)}},
    {"toggle_tag_hiding", {BLOB(toggle_tag_hiding_16), BLOB(toggle_tag_hiding_20), BLOB(toggle_tag_hiding_24), BLOB(toggle_tag_hiding_32), BLOB(toggle_tag_hiding_48), BLOB(toggle_tag_hiding_64)}},
    {"visual_standard", {BLOB(visual_standard_16), BLOB(visual_standard_20), BLOB(visual_standard_24), BLOB(visual_standard_32), BLOB(visual_standard_48), BLOB(visual_standard_64)}},
    {"visual_move", {BLOB(visual_move_16), BLOB(visual_move_20), BLOB(visual_move_24), BLOB(visual_move_32), BLOB(visual_move_48), BLOB(visual_move_64)}},
    {"visual_rotatez", {BLOB(visual_rotatez_16), BLOB(visual_rotatez_20), BLOB(visual_rotatez_24), BLOB(visual_rotatez_32), BLOB(visual_rotatez_48), BLOB(visual_rotatez_64)}},
    {"visual_rotatexy", {BLOB(visual_rotatexy_16), BLOB(visual_rotatexy_20), BLOB(visual_rotatexy_24), BLOB(visual_rotatexy_32), BLOB(visual_rotatexy_48), BLOB(visual_rotatexy_64)}},
    {"visual_perspective", {BLOB(visual_perspective_16), BLOB(visual_perspective_24), BLOB(visual_perspective_32), BLOB(visual_perspective_48), BLOB(visual_perspective_64)}},
    {"visual_scale", {BLOB(visual_scale_16), BLOB(visual_scale_20), BLOB(visual_scale_24), BLOB(visual_scale_32), BLOB(visual_scale_48), BLOB(visual_scale_64)}},
    {"visual_clip", {BLOB(visual_clip_16), BLOB(visual_clip_20), BLOB(visual_clip_24), BLOB(visual_clip_32), BLOB(visual_clip_48), BLOB(visual_clip_64)}},
    {"visual_vector_clip", {BLOB(visual_vector_clip_16), BLOB(visual_vector_clip_20), BLOB(visual_vector_clip_24), BLOB(visual_vector_clip_32), BLOB(visual_vector_clip_48), BLOB(visual_vector_clip_64)}},
    {"visual_vector_clip_drag", {BLOB(visual_vector_clip_drag_16), BLOB(visual_vector_clip_drag_20), BLOB(visual_vector_clip_drag_24), BLOB(visual_vector_clip_drag_32), BLOB(visual_vector_clip_drag_48), BLOB(visual_vector_clip_drag_64)}},
    {"visual_vector_clip_line", {BLOB(visual_vector_clip_line_16), BLOB(visual_vector_clip_line_20), BLOB(visual_vector_clip_line_24), BLOB(visual_vector_clip_line_32), BLOB(visual_vector_clip_line_48), BLOB(visual_vector_clip_line_64)}},
    {"visual_vector_clip_bicubic", {BLOB(visual_vector_clip_bicubic_16), BLOB(visual_vector_clip_bicubic_20), BLOB(visual_vector_clip_bicubic_24), BLOB(visual_vector_clip_bicubic_32), BLOB(visual_vector_clip_bicubic_48), BLOB(visual_vector_clip_bicubic_64)}},
    {"visual_vector_clip_convert", {BLOB(visual_vector_clip_convert_16), BLOB(visual_vector_clip_convert_20), BLOB(visual_vector_clip_convert_24), BLOB(visual_vector_clip_convert_32), BLOB(visual_vector_clip_convert_48), BLOB(visual_vector_clip_convert_64)}},
    {"visual_vector_clip_insert", {BLOB(visual_vector_clip_insert_16), BLOB(visual_vector_clip_insert_20), BLOB(visual_vector_clip_insert_24), BLOB(visual_vector_clip_insert_32), BLOB(visual_vector_clip_insert_48), BLOB(visual_vector_clip_insert_64)}},
    {"visual_vector_clip_remove", {BLOB(visual_vector_clip_remove_16), BLOB(visual_vector_clip_remove_20), BLOB(visual_vector_clip_remove_24), BLOB(visual_vector_clip_remove_32), BLOB(visual_vector_clip_remove_48), BLOB(visual_vector_clip_remove_64)}},
    {"visual_vector_clip_freehand", {BLOB(visual_vector_clip_freehand_16), BLOB(visual_vector_clip_freehand_20), BLOB(visual_vector_clip_freehand_24), BLOB(visual_vector_clip_freehand_32), BLOB(visual_vector_clip_freehand_48), BLOB(visual_vector_clip_freehand_64)}},
    {"visual_vector_clip_freehand_smooth", {BLOB(visual_vector_clip_freehand_smooth_16), BLOB(visual_vector_clip_freehand_smooth_20), BLOB(visual_vector_clip_freehand_smooth_24), BLOB(visual_vector_clip_freehand_smooth_32), BLOB(visual_vector_clip_freehand_smooth_48), BLOB(visual_vector_clip_freehand_smooth_64)}},
    {"visual_perspective_plane", {BLOB(visual_perspective_plane_16), BLOB(visual_perspective_plane_24), BLOB(visual_perspective_plane_32), BLOB(visual_perspective_plane_48), BLOB(visual_perspective_plane_64)}},
    {"visual_perspective_lock_outer", {BLOB(visual_perspective_lock_outer_16), BLOB(visual_perspective_lock_outer_24), BLOB(visual_perspective_lock_outer_32), BLOB(visual_perspective_lock_outer_48), BLOB(visual_perspective_lock_outer_64)}},
    {"visual_perspective_grid", {BLOB(visual_perspective_grid_16), BLOB(visual_perspective_grid_24), BLOB(visual_perspective_grid_32), BLOB(visual_perspective_grid_48), BLOB(visual_perspective_grid_64)}},
    {"visual_perspective_orgmode_center", {BLOB(visual_perspective_orgmode_center_16), BLOB(visual_perspective_orgmode_center_24), BLOB(visual_perspective_orgmode_center_32), BLOB(visual_perspective_orgmode_center_48), BLOB(visual_perspective_orgmode_center_64)}},
    {"visual_perspective_orgmode_nofax", {BLOB(visual_perspective_orgmode_nofax_16), BLOB(visual_perspective_orgmode_nofax_24), BLOB(visual_perspective_orgmode_nofax_32), BLOB(visual_perspective_orgmode_nofax_48), BLOB(visual_perspective_orgmode_nofax_64)}},
    {"visual_perspective_orgmode_keep", {BLOB(visual_perspective_orgmode_keep_16), BLOB(visual_perspective_orgmode_keep_24), BLOB(visual_perspective_orgmode_keep_32), BLOB(visual_perspective_orgmode_keep_48), BLOB(visual_perspective_orgmode_keep_64)}},
};

#undef BLOB

const Packed *Find(const char *name) {
	for (const auto &one : packed)
		if (qstrcmp(one.name, name) == 0) return &one;
	return nullptr;
}

/// Whether the buttons these pictures sit on are dark ones.
bool NightOutside() {
	return QApplication::palette().color(QPalette::Button).lightness() < 128;
}

/// How light a picture's ink is, over what it actually paints and no more.
int Ink(QImage picture) {
	picture = picture.convertToFormat(QImage::Format_ARGB32);
	qint64 weight = 0, light = 0;
	for (int y = 0; y < picture.height(); ++y) {
		auto const *const line = reinterpret_cast<const QRgb *>(picture.constScanLine(y));
		for (int x = 0; x < picture.width(); ++x) {
			const int alpha = qAlpha(line[x]);
			if (alpha == 0) continue;
			light += qint64(QColor(line[x]).lightness()) * alpha;
			weight += alpha;
		}
	}
	return weight == 0 ? 255 : int(light / weight);
}

/// Aegisub's pictures are drawn for a light window: black line art, with a colour here and there --
/// the red A of the colour buttons, the green tick. Aegisub itself never meets a dark window, so it
/// says nothing about this, but Qt follows the system's, and on a dark one the black all but
/// disappears: the colour buttons keep their red A and lose their black B, which reads as a picture
/// cut in half. Turn such a picture's lightness about, keeping its hue and how strong its colour is,
/// and the black becomes white while the red A stays a red A and the green tick a green tick.
///
/// Only the pictures that are dark to begin with: the ones Aegisub draws in colour -- the white page
/// of New, the folder of Open, the floppy of Save -- are plain enough on a dark window as they are,
/// and turning those about would only put a black page where the white one was.
QImage AfterDark(QImage picture) {
	picture = picture.convertToFormat(QImage::Format_ARGB32);
	for (int y = 0; y < picture.height(); ++y) {
		auto *const line = reinterpret_cast<QRgb *>(picture.scanLine(y));
		for (int x = 0; x < picture.width(); ++x) {
			const QRgb pixel = line[x];
			const int alpha = qAlpha(pixel);
			if (alpha == 0) continue;
			int hue = 0, colourfulness = 0, lightness = 0;
			QColor(qRed(pixel), qGreen(pixel), qBlue(pixel)).getHsl(&hue, &colourfulness, &lightness);
			const QColor turned = QColor::fromHsl(std::max(hue, 0), colourfulness, 255 - lightness);
			line[x] = qRgba(turned.red(), turned.green(), turned.blue(), alpha);
		}
	}
	return picture;
}

/// A picture that knows both ways round and picks when it is drawn, so that a window turning dark
/// or light while the program is open is followed without the bars being built again.
class TwoWays : public QIconEngine {
public:
	TwoWays(QIcon day, QIcon night) : day_(std::move(day)), night_(std::move(night)) {}

	void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State state) override {
		Now().paint(painter, rect, Qt::AlignCenter, mode, state);
	}

	QPixmap pixmap(QSize const &size, QIcon::Mode mode, QIcon::State state) override {
		return Now().pixmap(size, mode, state);
	}

	QPixmap scaledPixmap(QSize const &size, QIcon::Mode mode, QIcon::State state, qreal scale) override {
		// What comes in is in the screen's own pixels; QIcon asks in the window's.
		const QSize asked(qRound(size.width() / scale), qRound(size.height() / scale));
		return Now().pixmap(asked, scale, mode, state);
	}

	QSize actualSize(QSize const &size, QIcon::Mode mode, QIcon::State state) override {
		return Now().actualSize(size, mode, state);
	}

	QList<QSize> availableSizes(QIcon::Mode mode, QIcon::State state) override {
		return Now().availableSizes(mode, state);
	}

	bool isNull() override { return day_.isNull(); }
	QIconEngine *clone() const override { return new TwoWays(day_, night_); }
	QString key() const override { return QStringLiteral("subbl"); }

private:
	QIcon const &Now() const { return NightOutside() ? night_ : day_; }

	QIcon day_;
	QIcon night_;
};

}   // namespace

QIcon Icon(const char *name) {
	static QHash<QByteArray, QIcon> made;   // the pictures are unpacked once and kept
	const QByteArray key(name);
	const auto found = made.constFind(key);
	if (found != made.constEnd()) return found.value();

	QList<QImage> images;
	if (const Packed *one = Find(name)) {
		for (const Picture &picture : one->pictures) {
			QImage image;
			if (image.loadFromData(picture.data, int(picture.size), "PNG")) images.append(image);
		}
	}
	// The smallest picture says for the whole set, so that one size of a picture is not turned about
	// while another of the same picture is not.
	const bool too_dark = !images.isEmpty() && Ink(images.constFirst()) < 100;

	QIcon day;
	QIcon night;
	for (QImage const &image : images) {
		day.addPixmap(QPixmap::fromImage(image));
		if (too_dark) night.addPixmap(QPixmap::fromImage(AfterDark(image)));
	}
	QIcon icon;
	if (!day.isNull()) icon = QIcon(new TwoWays(day, too_dark ? night : day));
	made.insert(key, icon);
	return icon;
}

bool HaveIcon(const char *name) { return Find(name) != nullptr; }

}   // namespace subbl_qt
