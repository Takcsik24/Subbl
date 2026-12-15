#include "shapes.h"

namespace subbl {
namespace {

// The ellipse control offset: half the box times kappa (0.5523), so four beziers make a circle.
// Written out in the drawings below rather than computed, because they are plain text.

std::vector<Shape> const &Table() {
	static const std::vector<Shape> shapes = {
	    {"rectangle", "Rectangle",
	     "m 0 0 l 100 0 l 100 100 l 0 100",
	     {{4, 4, 92, 92}}},

	    {"rectangle90", "Rectangle rotated 90\xc2\xb0",
	     // the rectangle's own corners turned a quarter turn about the middle of the box, so the
	     // drawing says which of the two it is; what the eye sees is the room it is given, which is
	     // the rectangle's the other way up
	     "m 100 0 l 100 100 l 0 100 l 0 0",
	     {{4, 4, 92, 92}},
	     2.0 / 3, 3.0 / 2},

	    {"connected", "Connected rectangles",
	     // Two boxes one above the other, the upper one stepped to the right, as in the panel the
	     // owner sent: the rectangle turned a quarter turn, as "rectangle90" is, twice over. They
	     // step sideways by four tenths of a box and overlap by three tenths down, so the pair is
	     // 1.4 boxes across and 1.7 down, which in this box is 71.5 x 58.8 each.
	     "m 28.5 0 l 100 0 l 100 58.8 l 71.5 58.8 l 71.5 100 l 0 100 l 0 41.2 l 28.5 41.2",
	     // a text line in each box, as the sample panel has it: the upper box is the one stepped right
	     {{32.5, 4, 63.5, 50.8}, {4, 45.2, 63.5, 50.8}},
	     1.4 * 2 / 3.0, 1.7 * 3 / 2.0},

	    {"rounded", "Rounded rectangle",
	     "m 15 0 l 85 0 b 93.3 0 100 6.7 100 15 l 100 85 b 100 93.3 93.3 100 85 100 "
	     "l 15 100 b 6.7 100 0 93.3 0 85 l 0 15 b 0 6.7 6.7 0 15 0",
	     {{6, 5, 88, 90}}},

	    {"oval", "Oval",
	     "m 0 50 b 0 22.4 22.4 0 50 0 b 77.6 0 100 22.4 100 50 "
	     "b 100 77.6 77.6 100 50 100 b 22.4 100 0 77.6 0 50",
	     {{14.6, 14.6, 70.8, 70.8}}},   // the largest rectangle inside the ellipse

	    {"speech", "Speech bubble",
	     // an oval over the top four fifths, with a tail down to the bottom left corner
	     "m 0 40 b 0 17.9 22.4 0 50 0 b 77.6 0 100 17.9 100 40 b 100 62.1 77.6 80 50 80 "
	     "l 44 80 l 18 100 l 30 78.6 b 12 74.5 0 58.4 0 40",
	     {{14.6, 11.7, 70.8, 56.6}}},

	    {"thought", "Thought bubble",
	     // seven bumps around an ellipse, with two puffs trailing to the bottom left
	     "m 50 5.3 b 74.4 -3.1 74.4 -3.1 81 16.6 b 104.9 25.8 104.9 25.8 88.6 42 "
	     "b 94 61.9 94 61.9 67.2 62.3 b 50 77.9 50 77.9 32.8 62.3 "
	     "b 6 61.9 6 61.9 11.4 42 b -4.9 25.8 -4.9 25.8 19 16.6 b 25.6 -3.1 25.6 -3.1 50 5.3 "
	     "m 16.5 84 b 16.5 79.9 19.9 76.5 24 76.5 b 28.1 76.5 31.5 79.9 31.5 84 "
	     "b 31.5 88.1 28.1 91.5 24 91.5 b 19.9 91.5 16.5 88.1 16.5 84 "
	     "m 6.5 95.5 b 6.5 93 8.5 91 11 91 b 13.5 91 15.5 93 15.5 95.5 "
	     "b 15.5 98 13.5 100 11 100 b 8.5 100 6.5 98 6.5 95.5",
	     {{18, 12, 64, 46}}},   // the ellipse the bumps sit on, less the scallops

	    {"shout", "Shout burst",
	     // twelve spikes between a 50 unit outer radius and a 30 unit inner one
	     "m 100 50 l 71 58 l 96 75 l 65 71 l 82 96 l 55 79 l 60 100 l 44 79 l 36 100 "
	     "l 33 76 l 18 96 l 24 69 l 4 75 l 22 55 l 0 50 l 22 45 l 4 25 l 24 31 l 18 4 "
	     "l 33 24 l 36 0 l 44 21 l 60 0 l 55 21 l 82 4 l 65 29 l 96 25 l 71 42",
	     {{29, 29, 42, 42}}},   // the square inside the inner radius

	    {"caption", "Caption box",
	     // a narration plate: a rectangle with its corners cut off
	     "m 8 0 l 92 0 l 100 8 l 100 92 l 92 100 l 8 100 l 0 92 l 0 8",
	     {{4, 4, 92, 92}}},
	};
	return shapes;
}

}

std::vector<Shape> const &Shapes() { return Table(); }

Shape const *FindShape(std::string_view id) {
	for (auto const &shape : Table())
		if (shape.id == id) return &shape;
	return nullptr;
}

Shape const *FindShapeByDrawing(std::string_view drawing) {
	for (auto const &shape : Table())
		if (shape.drawing == drawing) return &shape;
	return nullptr;
}

}
