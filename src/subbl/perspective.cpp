// The quad maths of the perspective tool. See perspective.h for where it comes from.

#include "perspective.h"

#include "vector3d.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace subbl {

namespace {
const float pi = 3.1415926536f;
const float deg2rad = pi / 180.f;
const float rad2deg = 180.f / pi;

void UnwrapQuadRel(std::vector<Vector2D> const &quad, float &x1, float &x2, float &x3, float &x4,
                   float &y1, float &y2, float &y3, float &y4) {
	x1 = quad[0].X();
	x2 = quad[1].X() - x1;
	x3 = quad[2].X() - x1;
	x4 = quad[3].X() - x1;
	y1 = quad[0].Y();
	y2 = quad[1].Y() - y1;
	y3 = quad[2].Y() - y1;
	y4 = quad[3].Y() - y1;
}
}

const char *const kAmbientPlaneKey = "_aegi_perspective_ambient_plane";

std::optional<std::string> AmbientPlaneText(std::vector<Vector2D> const &quad) {
	if (quad.size() != 4) return std::nullopt;
	std::string text;
	char buffer[64];
	for (int i = 0; i < 4; i++) {
		if (!std::isfinite(quad[i].X()) || !std::isfinite(quad[i].Y())) return std::nullopt;
		std::snprintf(buffer, sizeof buffer, "%.2f;%.2f", quad[i].X(), quad[i].Y());
		text += buffer;
		if (i < 3) text += "|";
	}
	return text;
}

std::optional<std::vector<Vector2D>> ParseAmbientPlane(std::string const &value) {
	std::vector<Vector2D> quad;
	size_t at = 0;
	for (int i = 0; i < 4; i++) {
		const size_t bar = value.find('|', at);
		const std::string field = value.substr(at, bar == std::string::npos ? std::string::npos : bar - at);
		const size_t semi = field.find(';');
		if (semi == std::string::npos) return std::nullopt;
		try {
			quad.emplace_back(std::stof(field.substr(0, semi)), std::stof(field.substr(semi + 1)));
		} catch (...) {
			return std::nullopt;
		}
		if (bar == std::string::npos) return i == 3 ? std::optional(quad) : std::nullopt;
		at = bar + 1;
	}
	return std::nullopt;   // more than four points
}

void Solve2x2(float a11, float a12, float a21, float a22, float b1, float b2, float &x1, float &x2) {
	// Simple pivoting
	if (std::abs(a11) < std::abs(a21)) {
		std::swap(b1, b2);
		std::swap(a11, a21);
		std::swap(a12, a22);
	}
	// LU decomposition
	// i = 1
	a21 = a21 / a11;
	// i = 2
	a22 = a22 - a21 * a12;
	// forward substitution
	float z1 = b1;
	float z2 = b2 - a21 * z1;
	// backward substitution
	x2 = z2 / a22;
	x1 = (z1 - a12 * x2) / a11;
}

Vector2D QuadMidpoint(std::vector<Vector2D> const &quad) {
	Vector2D diag1 = quad[2] - quad[0];
	Vector2D diag2 = quad[1] - quad[3];
	Vector2D b = quad[3] - quad[0];
	float center_la1, center_la2;
	Solve2x2(diag1.X(), diag2.X(), diag1.Y(), diag2.Y(), b.X(), b.Y(), center_la1, center_la2);
	return quad[0] + center_la1 * diag1;
}

Vector2D XYToUV(std::vector<Vector2D> const &quad, Vector2D xy) {
	float x1, x2, x3, x4, y1, y2, y3, y4;
	UnwrapQuadRel(quad, x1, x2, x3, x4, y1, y2, y3, y4);
	float x = xy.X() - x1;
	float y = xy.Y() - y1;
	// Dumped from Mathematica
	float u = -(((x3*y2 - x2*y3)*(x4*y - x*y4)*(x4*(-y2 + y3) + x3*(y2 - y4) + x2*(-y3 + y4)))/(x3*x3*(x4*y2*y2*(-y + y4) + y4*(x*y2*(y2 - y4) + x2*(y - y2)*y4)) + x3*(x4*x4*y2*y2*(y - y3) + 2*x4*(x2*y*y3*(y2 - y4) + x*y2*(-y2 + y3)*y4) + x2*y4*(x2*(-y + y3)*y4 + 2*x*y2*(-y3 + y4))) + y3*(x*x4*x4*y2*(y2 - y3) + x2*x4*x4*(y2*y3 + y*(-2*y2 + y3)) - x2*x2*(x4*y*(y3 - 2*y4) + x4*y3*y4 + x*y4*(-y3 + y4)))));
	float v = ((x2*y - x*y2)*(x4*y3 - x3*y4)*(x4*(y2 - y3) + x2*(y3 - y4) + x3*(-y2 + y4)))/(x3*(x4*x4*y2*y2*(-y + y3) + x2*y4*(2*x*y2*(y3 - y4) + x2*(y - y3)*y4) - 2*x4*(x2*y*y3*(y2 - y4) + x*y2*(-y2 + y3)*y4)) + x3*x3*(x4*y2*y2*(y - y4) + y4*(x2*(-y + y2)*y4 + x*y2*(-y2 + y4))) + y3*(x*x4*x4*y2*(-y2 + y3) + x2*x4*x4*(2*y*y2 - y*y3 - y2*y3) + x2*x2*(x4*y*(y3 - 2*y4) + x4*y3*y4 + x*y4*(-y3 + y4))));
	return Vector2D(u, v);
}

Vector2D UVToXY(std::vector<Vector2D> const &quad, Vector2D uv) {
	float x1, x2, x3, x4, y1, y2, y3, y4;
	UnwrapQuadRel(quad, x1, x2, x3, x4, y1, y2, y3, y4);
	float u = uv.X();
	float v = uv.Y();
	// Also dumped from Mathematica
	float d = (x4*((-1 + u + v)*y2 + y3 - v*y3) + x3*(y2 - u*y2 + (-1 + v)*y4) + x2*((-1 + u)*y3 - (-1 + u + v)*y4));
	float x = (v*x4*(x3*y2 - x2*y3) + u*x2*(x4*y3 - x3*y4)) / d;
	float y = (v*y4*(x3*y2 - x2*y3) + u*y2*(x4*y3 - x3*y4)) / d;
	return Vector2D(x + x1, y + y1);
}

std::vector<Vector2D> MakeRect(Vector2D a, Vector2D b) {
	return std::vector<Vector2D>({
		Vector2D(a.X(), a.Y()),
		Vector2D(b.X(), a.Y()),
		Vector2D(b.X(), b.Y()),
		Vector2D(a.X(), b.Y()),
	});
}

std::vector<Vector2D> QuadFromText(LineGeometry const &geom) {
	const float screen_z = float(kScreenZ);
	const float textwidth = std::max(geom.bbox.second.X() - geom.bbox.first.X(), 1.f);
	const float textheight = std::max(geom.bbox.second.Y() - geom.bbox.first.Y(), 1.f);
	double shiftx = 0., shifty = 0.;

	switch ((geom.align - 1) % 3) {
	case 1: shiftx = -textwidth / 2; break;
	case 2: shiftx = -textwidth; break;
	default: break;
	}
	switch ((geom.align - 1) / 3) {
	case 0: shifty = -textheight; break;
	case 1: shifty = -textheight / 2; break;
	default: break;
	}

	// The rectangle is never allowed to be flat: a line with no text at all measures zero wide, and a
	// quad with no width has diagonals that never cross, which turns the midpoint -- and everything
	// drawn from it -- into not a number. The fork clamps these two for the alignment shift already.
	std::vector<Vector2D> textrect =
	    MakeRect(geom.bbox.first, geom.bbox.first + Vector2D(textwidth, textheight));
	std::vector<Vector2D> quad;
	for (int i = 0; i < 4; i++) {
		Vector2D p = textrect[i];
		// Apply \fax and \fay
		p = Vector2D(p.X() + p.Y() * geom.fax, p.X() * geom.fay + p.Y());
		// Translate to alignment point
		p = p + Vector2D(float(shiftx), float(shifty));
		// Apply scaling
		p = Vector2D(p.X() * geom.fsc.X() / 100.f, p.Y() * geom.fsc.Y() / 100.f);
		// Translate relative to origin
		p = p + geom.pos - geom.org;
		// Rotate ZXY
		Vector3D q(p);
		q = q.RotateZ(-geom.angle_z * deg2rad);
		q = q.RotateX(-geom.angle_x * deg2rad);
		q = q.RotateY(geom.angle_y * deg2rad);
		// Project
		q = (screen_z / (q.Z() + screen_z)) * q;
		// Move to origin
		quad.push_back(q.XY() + geom.org);
	}
	return quad;
}

bool TextFromQuad(std::vector<Vector2D> const &quad, LineGeometry &geom, OrgMode org_mode) {
	const float screen_z = float(kScreenZ);
	Vector2D q0 = quad[0], q1 = quad[1], q2 = quad[2], q3 = quad[3];

	// Find a parallelogram projecting to the quad. This is independent of translation.
	float z1, z3;
	Vector2D diag = q2 - q0;
	Vector2D side2 = q1 - q2;
	Vector2D side3 = q3 - q2;
	Solve2x2(side2.X(), side3.X(), side2.Y(), side3.Y(), -diag.X(), -diag.Y(), z1, z3);

	Vector2D midpoint = QuadMidpoint(std::vector<Vector2D>({q0, q1, q2, q3}));

	if (org_mode == OrgMode::Center) {
		geom.org = midpoint;
	} else if (org_mode == OrgMode::NoFax) {
		Vector2D v1 = q1 - q0;
		Vector2D v3 = q3 - q0;
		// Look for a translation after which the quad will unproject to a rectangle.
		// Specifically, look for a vector t such that this happens after moving q0 to t.
		// The set of such vectors is cut out by the equation a (x^2 + y^2) - b1 x - b2 y + c
		// with the following coefficients.
		float a = (1 - z1) * (1 - z3);
		Vector2D b = z1 * v1 + z3 * v3 - z1 * z3 * (v1 + v3);
		float c = z1 * z3 * v1.Dot(v3) + (z1 - 1) * (z3 - 1) * screen_z * screen_z;

		// Our default value for t, which would put \org at the center of the quad.
		// We'll try to find a value for \org that's as close as possible to it.
		Vector2D t = q0 - midpoint;

		// Handle all the edge cases. These can actually come up in practice, like when
		// starting from text without any perspective.
		if (a == 0) {
			// If b = 0 we get a trivial or impossible equation, so just keep the previous \org.
			if (b.SquareLen() != 0) {
				// The equation cuts out a line. Find the point closest to the previous t.
				t = t + b * ((c - t.Dot(b)) / b.SquareLen());
			}
		} else {
			// The equation cuts out a circle.
			// Complete the square to find center and radius.
			Vector2D circleCenter = b / (2 * a);
			float sqradius = (b.SquareLen() / (4 * a) - c) / a;

			if (sqradius <= 0) {
				// This is actually very rare.
				geom.org = circleCenter;
			} else {
				// Find the point on the circle closest to the current \org.
				float radius = std::sqrt(sqradius);
				Vector2D center2t = t - circleCenter;
				if (center2t.Len() == 0) {
					t = circleCenter + Vector2D(radius, 0);
				} else {
					t = circleCenter + center2t / center2t.Len() * radius;
				}
			}
		}

		geom.org = q0 - t;
	}

	// Normalize to org
	q0 = q0 - geom.org;
	q1 = q1 - geom.org;
	q2 = q2 - geom.org;
	q3 = q3 - geom.org;

	Vector3D r0 = Vector3D(q0, screen_z);
	Vector3D r1 = z1 * Vector3D(q1, screen_z);
	Vector3D r2 = (z1 + z3 - 1) * Vector3D(q2, screen_z);
	Vector3D r3 = z3 * Vector3D(q3, screen_z);
	std::vector<Vector3D> r({r0, r1, r2, r3});

	// Find the z coordinate of the point projecting to the origin
	float orgla0, orgla1;
	Vector3D side0 = r1 - r0;
	Vector3D side1 = r3 - r0;
	Solve2x2(side0.X(), side1.X(), side0.Y(), side1.Y(), -r0.X(), -r0.Y(), orgla0, orgla1);
	float orgz = (r0 + orgla0 * side0 + orgla1 * side1).Z();

	// Normalize so the origin has z=screenZ, and move the screen plane to z=0
	for (int i = 0; i < 4; i++)
		r[i] = r[i] * screen_z / orgz - Vector3D(0, 0, screen_z);

	// Find the rotations
	Vector3D n = (r[1] - r[0]).Cross(r[3] - r[0]);
	float roty = std::atan(n.X() / n.Z());
	if (n.Z() < 0)
		roty += pi;
	n = n.RotateY(roty);
	float rotx = std::atan(n.Y() / n.Z());

	// Rotate into the z=0 plane
	for (int i = 0; i < 4; i++)
		r[i] = r[i].RotateY(roty).RotateX(rotx);

	Vector3D ab = r[1] - r[0];
	float rotz = std::atan(ab.Y() / ab.X());
	if (ab.X() < 0)
		rotz += pi;

	// Rotate to make the top side be horizontal
	for (int i = 0; i < 4; i++)
		r[i] = r[i].RotateZ(-rotz);

	// We now have a horizontal parallelogram in the plane, so find the shear and the dimensions
	ab = r[1] - r[0];
	Vector3D ad = r[3] - r[0];
	float rawfax = ad.X() / ad.Y();

	float quadwidth = ab.Len();
	float quadheight = std::abs(ad.Y());
	float scalex = quadwidth / std::max(geom.bbox.second.X() - geom.bbox.first.X(), 1.0f);
	float scaley = quadheight / std::max(geom.bbox.second.Y() - geom.bbox.first.Y(), 1.0f);
	Vector2D scale = Vector2D(scalex, scaley);

	float shiftv = geom.align <= 3 ? 1 : (geom.align <= 6 ? 0.5f : 0);
	float shifth = geom.align % 3 == 0 ? 1 : (geom.align % 3 == 2 ? 0.5f : 0);
	geom.pos = geom.org + r[0].XY() - geom.bbox.first * scale +
	           Vector2D(quadwidth * shifth, quadheight * shiftv);
	geom.angle_x = rotx * rad2deg;
	geom.angle_y = -roty * rad2deg;
	geom.angle_z = -rotz * rad2deg;
	Vector2D oldfsc = geom.fsc;
	geom.fsc = 100 * scale;
	geom.fax = rawfax * scaley / scalex;
	geom.fay = 0;

	geom.bord = geom.bord * geom.fsc / oldfsc;
	geom.shad = geom.shad * geom.fsc / oldfsc;

	// Give up if any of these numbers were invalid
	const float all[] = {geom.fax, geom.fsc.X(), geom.fsc.Y(), geom.angle_z, geom.angle_x,
	                     geom.angle_y, geom.bord.X(), geom.bord.Y(), geom.shad.X(), geom.shad.Y(),
	                     geom.org.X(), geom.org.Y(), geom.pos.X(), geom.pos.Y()};
	for (float f : all)
		if (!std::isfinite(f)) return false;
	return true;
}

}
