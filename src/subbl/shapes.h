// Subbl core: the bubble shapes (wx-free). Requirements section 9.
//
// Every shape is an ASS drawing in a 100 x 100 box, so a bubble is that drawing scaled with \fscx and
// \fscy: with the box 100 units wide, \fscx is the bubble's width in page pixels and \fscy its height.
// Each shape also carries the rectangle its text may use (requirements section 10), in the same box.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace subbl {

/// A rectangle in a shape's own 100 x 100 box, or in page pixels once scaled.
struct ShapeRect {
	double x = 0, y = 0, width = 0, height = 0;

	double CentreX() const { return x + width / 2; }
	double CentreY() const { return y + height / 2; }
};

struct Shape {
	std::string_view id;        ///< what settings and commands call it, never translated
	std::string_view name;      ///< English name; the UI puts it through T()
	std::string_view drawing;   ///< the ASS drawing commands, in a 100 x 100 box
	/// Where its text may go: one rectangle inside the shape, in the same box. A shape made of more
	/// than one box has one for each, in reading order, and a bubble of it holds a text line per box,
	/// as the panels these are copied from do.
	std::vector<ShapeRect> text_areas;
	/// How big a new bubble of this shape is beside a new rectangle, which is 1 x 1. A shape that is
	/// not a plain box needs its own room: the rectangle turned on its side is as tall as the
	/// rectangle is wide, and the pair of joined boxes is wider than one of them.
	double width_scale = 1;
	double height_scale = 1;
};

/// The shapes "Add bubble" offers, in the order they are shown.
std::vector<Shape> const &Shapes();
/// The shape with that id, or nullptr.
Shape const *FindShape(std::string_view id);
/// The shape whose drawing this is, or nullptr for a drawing Subbl did not make.
Shape const *FindShapeByDrawing(std::string_view drawing);

}
