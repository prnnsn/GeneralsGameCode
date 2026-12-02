/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// BezierSegment.h ////////////////////////////////////////////////////////////////////////////////
// John K McDonald, Jr.
// September 2002
// DO NOT DISTRIBUTE

#pragma once

#include "Common/STLTypedefs.h"
#include "Lib/BaseDefines.h"

#include <array>
#include "WWMath/SimVec4.h"

#define USUAL_TOLERANCE 1.0f

class BezierMath
{
public:
	using Vector = std::array<float, 4>;
	using Matrix = std::array<float, 16>;

	static Vector MakeVector(float x, float y, float z, float w) { return {x, y, z, w}; }

	static void Transform(Vector* out, const Vector* v, const Matrix* m)
	{
#if USE_DETERMINISTIC_MATH
		const float x = (*v)[0], y = (*v)[1], z = (*v)[2], w = (*v)[3];
		(*out)[0] = ((x * (*m)[0] + y * (*m)[4]) + z * (*m)[8]) + w * (*m)[12];
		(*out)[1] = ((x * (*m)[1] + y * (*m)[5]) + z * (*m)[9]) + w * (*m)[13];
		(*out)[2] = ((x * (*m)[2] + y * (*m)[6]) + z * (*m)[10]) + w * (*m)[14];
		(*out)[3] = ((x * (*m)[3] + y * (*m)[7]) + z * (*m)[11]) + w * (*m)[15];
#else
		SimVec4::TransformPairwise(out->data(), v->data(), m->data());
#endif
	}

	static float Dot(const Vector* a, const Vector* b)
	{
#if USE_DETERMINISTIC_MATH
		return (((*a)[0] * (*b)[0] + (*a)[1] * (*b)[1]) + (*a)[2] * (*b)[2]) + (*a)[3] * (*b)[3];
#else
		return SimVec4::DotSequential(a->data(), b->data());
#endif
	}
};

class BezierSegment
{
	protected:
		static const BezierMath::Matrix s_bezBasisMatrix;
		Coord3D m_controlPoints[4];

	public:	// Constructors
		BezierSegment();
		BezierSegment(Real x0, Real y0, Real z0,
									Real x1, Real y1, Real z1,
									Real x2, Real y2, Real z2,
									Real x3, Real y3, Real z3);

		BezierSegment(Real cp[12]);


		BezierSegment(const Coord3D& cp0,
									const Coord3D& cp1,
									const Coord3D& cp2,
									const Coord3D& cp3);

		BezierSegment(Coord3D cp[4]);

	public:
		void evaluateBezSegmentAtT(Real tValue, Coord3D *outResult) const;
		void getSegmentPoints(Int numSegments, VecCoord3D *outResult) const;
		Real getApproximateLength(Real withinTolerance = USUAL_TOLERANCE) const;

		void splitSegmentAtT(Real tValue, BezierSegment &outSeg1, BezierSegment &outSeg2) const;

	public:	// He get's friendly access.
		friend class BezFwdIterator;
};
