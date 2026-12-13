// Aegisub's Spline (spline.h), with the coordinate translation taken out: Subbl's visual tools work
// in script coordinates throughout, so a spline holds script units and only the drawing's own `\p`
// scale stands between it and the text of a `\clip`.
#pragma once

#include "spline_curve.h"

#include <string>
#include <vector>

namespace subbl_qt {

class Spline final : private std::vector<SplineCurve> {
	int scale = 1;       ///< 1 << (raw_scale - 1), the divisor of a `\clip(n, ...)` drawing
	int raw_scale = 1;

	Vector2D ToScript(Vector2D vec) const { return vec * scale; }
	Vector2D FromScript(Vector2D vec) const { return vec / scale; }

public:
	using std::vector<SplineCurve>::iterator;
	using std::vector<SplineCurve>::const_iterator;
	using std::vector<SplineCurve>::begin;
	using std::vector<SplineCurve>::end;
	using std::vector<SplineCurve>::rbegin;
	using std::vector<SplineCurve>::rend;
	using std::vector<SplineCurve>::size;
	using std::vector<SplineCurve>::empty;
	using std::vector<SplineCurve>::clear;
	using std::vector<SplineCurve>::push_back;
	using std::vector<SplineCurve>::emplace_back;
	using std::vector<SplineCurve>::pop_back;
	using std::vector<SplineCurve>::insert;
	using std::vector<SplineCurve>::erase;
	using std::vector<SplineCurve>::front;
	using std::vector<SplineCurve>::back;
	using std::vector<SplineCurve>::operator[];

	/// The drawing as a `\clip` writes it, in script units.
	std::string EncodeToAss() const;
	/// Read one back; the text is the inside of a `\clip`, without its scale.
	void DecodeFromAss(std::string const& str);

	void SetScale(int new_scale);
	int GetScale() const { return raw_scale; }

	/// Move one point of a curve, keeping the curves on either side joined to it.
	void MovePoint(iterator curve, int point, Vector2D pos);

	/// Every point of the whole spline, as pairs of floats, with where each closed path starts and
	/// how many points it has.
	std::vector<float> GetPointList(std::vector<int> &first, std::vector<int> &count);
	/// The points of one curve alone.
	std::vector<float> GetPointList(iterator curve);

	/// The point of the spline nearest `reference`, the curve it is on and how far along it.
	void GetClosestParametricPoint(Vector2D reference, iterator &curve, float &t, Vector2D &pt);
	Vector2D GetClosestPoint(Vector2D reference);

	/// Round the corners off, as Aegisub's smoothed freehand does.
	void Smooth(float smooth = 1.f);
};

}
