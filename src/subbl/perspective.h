// Subbl core: the quad maths of the perspective tool (requirements section 7).
//
// Ported from arch1t3cht's Aegisub fork (branch migration06, src/visual_tool_perspective.cpp),
// which is where the perspective tool lives until it reaches upstream Aegisub. The maths is kept
// as it is there, down to the two expressions dumped out of Mathematica; what is left out is the
// wx side of it: the features, the toolbar and the writing of tags, which are Subbl's own.
#pragma once

#include "vector2d.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace subbl {

/// How far the viewer sits from the plane libass projects onto. Aegisub works it out from the
/// script and layout resolutions; Subbl has no layout resolution, so it is the plain 312.5 that
/// matches the 2500/8 the rest of the tools project with.
constexpr double kScreenZ = 312.5;

/// Where `\org` goes when the quad is turned back into tags.
enum class OrgMode {
	Center,   ///< always the middle of the quad; the default
	NoFax,    ///< a point where `\fax` can be zero, when there is one
	Keep,     ///< wherever `\org` is now
};

/// Solves a 2x2 system by LU decomposition with simple pivoting, as the fork does.
void Solve2x2(float a11, float a12, float a21, float a22, float b1, float b2, float &x1, float &x2);

/// Where the diagonals of a quad cross.
Vector2D QuadMidpoint(std::vector<Vector2D> const &quad);

/// The quad's own coordinates of a point, (0,0) at the first corner and (1,1) at the third, and
/// back again. The two carry the perspective, so a point keeps its place on the plane.
Vector2D XYToUV(std::vector<Vector2D> const &quad, Vector2D xy);
Vector2D UVToXY(std::vector<Vector2D> const &quad, Vector2D uv);

/// The four corners of the rectangle between `a` and `b`, clockwise from `a`.
std::vector<Vector2D> MakeRect(Vector2D a, Vector2D b);

/// Everything the tool reads off a line and writes back to it. The quad and these are two ways of
/// saying the same thing, and the tool turns each into the other.
struct LineGeometry {
	float angle_x = 0, angle_y = 0, angle_z = 0;   ///< \frx \fry \frz
	float fax = 0, fay = 0;                        ///< \fax \fay
	Vector2D fsc{100, 100};                        ///< \fscx \fscy
	Vector2D org, pos;                             ///< \org and \pos, in script units
	Vector2D bord, shad;                           ///< \xbord \ybord and \xshad \yshad
	int align = 2;                                 ///< \an
	/// The box the line's text covers before any of the above is applied. Text starts at (0,0); a
	/// drawing is wherever its outline is.
	std::pair<Vector2D, Vector2D> bbox{Vector2D(0, 0), Vector2D(0, 0)};
};

/// The extradata key the fork keeps the surrounding plane under, so that a line opened again has
/// the same plane as when it was left. The name is the fork's, so files pass between the two.
extern const char *const kAmbientPlaneKey;

/// The plane as it is written in the extradata ("x;y|x;y|x;y|x;y"), and back again. Nothing comes
/// back when the text is not four points, or when a corner is not a finite number.
std::optional<std::string> AmbientPlaneText(std::vector<Vector2D> const &quad);
std::optional<std::vector<Vector2D>> ParseAmbientPlane(std::string const &value);

/// Where the line's four corners land on the screen: `TextToPersp` in the fork, without the part
/// that reads the line. Clockwise from the top left of the text.
std::vector<Vector2D> QuadFromText(LineGeometry const &geom);

/// The tags that put the line in `quad`: `InnerToText` in the fork, without the part that writes
/// them. `geom` is read for the text box, the border and the shadow, and the rest of it is filled
/// in. False when the numbers came out infinite or not a number, which leaves `geom` unusable.
bool TextFromQuad(std::vector<Vector2D> const &quad, LineGeometry &geom, OrgMode org_mode);

}
