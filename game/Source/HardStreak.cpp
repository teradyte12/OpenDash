#include "HardStreak.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

USING_NS_AX;

HardStreak* HardStreak::create()
{
	auto pRet = new (std::nothrow) HardStreak();
	if (pRet && pRet->init())
	{
		pRet->autorelease();
		return pRet;
	}
	AX_SAFE_DELETE(pRet);
	return nullptr;
}

bool HardStreak::init()
{
	if (!DrawNode::init())
		return false;

	// firstSetup seeds a point at the origin and a head at (10,10), then ENDS with reset()
	// (:389753-389769): the streak starts with no points at all.
	_currentPoint = {10.f, 10.f};
	reset();
	return true;
}

// HardStreak::addPoint (0x3c0710): a point within 0.1 of the last one is not added. The caller commits vertices only
// at direction / gravity / scale changes (PlayerObject::placeStreakPoint); the head segment stretches live in between.
void HardStreak::addPoint(Vec2 point)
{
	if (!_points.empty())
	{
		const Vec2 d = _points.back() - point;
		if (d.x * d.x + d.y * d.y < 0.01f) return;
	}
	_points.push_back(point);
}

void HardStreak::reset()
{
	clear();
	_points.clear();
}

void HardStreak::stopStroke()
{
	unscheduleUpdate();
	_drawStreak = false;
	reset();
}

void HardStreak::resumeStroke()
{
	_drawStreak = true;
	scheduleUpdate();
	updateStroke(0.f);
}

void HardStreak::clearBehindXPos(float x)
{
	// Drop points fully behind the left screen edge, always keeping the segment that straddles
	// it (and at least one point) so the trail still reaches off-screen.
	while (_points.size() > 1 && _points[1].x < x)
		_points.erase(_points.begin());
}

void HardStreak::clearAboveXPos(float x)
{
	while (_points.size() > 1 && _points[1].x > x)
		_points.erase(_points.begin());
}

// cocos2d::CCPoint::normalize (libcocos2d): a zero vector becomes (1, 0); otherwise each component divided by the length
static Vec2 gdNormalize(const Vec2& v)
{
	const float len = std::sqrt(v.y * v.y + v.x * v.x);
	if (len == 0.f) return Vec2(1.f, 0.f);
	return Vec2(v.x / len, v.y / len);
}

// CCPoint::getLength / ccpDistance
static float gdLength(const Vec2& v) { return std::sqrt(v.y * v.y + v.x * v.x); }

// HardStreak::updateStroke (0x3bfb60): the points in node space (a point closer than 0.1 to the previous one is dropped), the
// live head last; an open tip more than 10 from the point before is pulled back 4 along the segment. Each point gets a
// mitre vector from the normals of its two segments, scaled by 1 / cos of the half angle (4 past cos 0.25); every segment
// is a quad between its ends' mitres x half the width (width at least 1). The last segment is left out when it is
// shorter than 3 x the mitre's reach along it. Two passes unless solid: the node colour at 6 x size, then white at
// 2 x size and 0.65 x the opacity; both widths x the music pulse.
void HardStreak::updateStroke(float)
{
	if (!_drawStreak)
		return;
	clear();
	if (_points.empty())
		return;
	if (getOpacity() == 0)
		return;

	const int passes = 2 - (_isSolid ? 1 : 0);
	const Vec2 nodePos = getPosition();
	std::vector<Vec2> pts;
	pts.reserve(_points.size() + 1);
	auto push = [&pts](const Vec2& p) {
		if (!pts.empty())
		{
			const Vec2 d = pts.back() - p;
			if (!(d.y * d.y + d.x * d.x > 0.01f))
				return;
		}
		pts.push_back(p);
	};
	for (const Vec2& p : _points)
		push(p - nodePos);
	push(_currentPoint - nodePos);

	const int n = static_cast<int>(pts.size());
	if (n < 2)
		return;
	if (!_isFlipped && gdLength(pts[n - 2] - pts[n - 1]) > 10.f)
		pts[n - 1] = pts[n - 1] - gdNormalize(pts[n - 1] - pts[n - 2]) * 4.f;

	std::vector<Vec2> normals(n - 1);
	for (int i = 0; i < n - 1; ++i)
	{
		const Vec2 d = gdNormalize(pts[i + 1] - pts[i]);
		normals[i] = Vec2(-d.y, d.x);
	}
	std::vector<Vec2> mitres(n);
	for (int i = 0; i < n; ++i)
	{
		const Vec2 a = normals[i ? i - 1 : 0];
		const Vec2 b = normals[i == n - 1 ? n - 2 : i];
		const Vec2 sum = a + b;
		const float len = gdLength(sum);
		if (0.001f > len)
		{
			mitres[i] = a;
			continue;
		}
		const Vec2 dir = sum * (1.f / len);
		const float cosHalf = a.y * dir.y + a.x * dir.x;
		mitres[i] = dir * (cosHalf > 0.25f ? 1.f / cosHalf : 4.f);
	}

	const Vec2 tipDir = gdNormalize(pts[n - 1] - pts[n - 2]);
	const float tipReach = std::fabs(tipDir.y * mitres[n - 2].y + tipDir.x * mitres[n - 2].x) * 3.f * _waveSize * _pulseSize;
	const bool skipLast = tipReach > gdLength(pts[n - 2] - pts[n - 1]);

	for (int pass = 0; pass < passes; ++pass)
	{
		const Color32 c = pass ? Color32(255, 255, 255, 255) : getColor();
		const float width = (pass ? _waveSize + _waveSize : _waveSize * 6.f) * _pulseSize;
		const float half = std::max(1.f, width) * 0.5f;
		float alpha = static_cast<float>(getOpacity()) / 255.f;
		if (pass)
			alpha = alpha * 0.65f;
		const Color color(static_cast<float>(c.r) / 255.f, static_cast<float>(c.g) / 255.f, static_cast<float>(c.b) / 255.f, alpha);
		for (int i = 0; i < n - 1; ++i)
		{
			if (skipLast && i == n - 2)
				continue;
			const Vec2 o0 = mitres[i] * half;
			const Vec2 o1 = mitres[i + 1] * half;
			const Vec2 quad[4] = {pts[i] - o0, pts[i] + o0, pts[i + 1] + o1, pts[i + 1] - o1};
			appendQuad(quad, color);
		}
	}
}

// HardStreak::appendQuad (0x3c0560): six vertices (0 1 2, 0 2 3), zero texcoords, the colour as bytes (ccc4BFromccc4F: x 255,
// truncated). The trail keeps Axmol's DrawNode shader, which multiplies the node's displayed opacity in again: alpha is
// divided by it
void HardStreak::appendQuad(const Vec2* vertices, const Color& color)
{
	auto toByte = [](float f) { return static_cast<float>(static_cast<uint8_t>(static_cast<int>(f * 255.f))); };
	const float shaderOp = static_cast<float>(getDisplayedOpacity());
	const Color col(toByte(color.r) / 255.f, toByte(color.g) / 255.f, toByte(color.b) / 255.f,
					shaderOp > 0.f ? toByte(color.a) / shaderOp : 0.f);
	const Tex2F t0(0.f, 0.f);
	for (int k : {0, 1, 2, 0, 2, 3})
		_triangles.push_back(V2F_T2F_C4F{vertices[k], t0, col});
	_trianglesDirty = true;
}

// cocos2d-x 2.2 CCDrawNode::drawPolygon without a border (GD libcocos2d 0x13270): GD's antialias strip is fully opaque,
// so every polygon comes out 0.5 units fatter on each side (axmol's drawSolidPoly fills the bare polygon).
void HardStreak::gdDrawPolygon(const Vec2* v, int count, const Color& fill)
{
	auto perp = [](const Vec2& p) { return Vec2(-p.y, p.x); };
	auto normalize = [](const Vec2& p) {   // ccpNormalize: a zero vector becomes (1, 0)
		const float len = p.getLength();
		return len == 0.f ? Vec2(1.f, 0.f) : p / len;
	};
	Vec2 off[8], nrm[8];
	count = std::min(count, 8);
	for (int i = 0; i < count; i++)
	{
		const Vec2& v0 = v[(i - 1 + count) % count];
		const Vec2& v1 = v[i];
		const Vec2& v2 = v[(i + 1) % count];
		const Vec2 n1 = normalize(perp(v1 - v0));
		const Vec2 n2 = normalize(perp(v2 - v1));
		off[i] = (n1 + n2) * (float)(1.0 / ((double)n1.dot(n2) + 1.0));
		nrm[i] = n2;
	}
	auto tri = [&](const Vec2& a, const Tex2F& ta, const Vec2& b, const Tex2F& tb, const Vec2& c, const Tex2F& tc) {
		_triangles.push_back(V2F_T2F_C4F{a, ta, fill});
		_triangles.push_back(V2F_T2F_C4F{b, tb, fill});
		_triangles.push_back(V2F_T2F_C4F{c, tc, fill});
	};
	const Tex2F t0(0.f, 0.f);
	for (int i = 0; i < count - 2; i++)
		tri(v[0] - off[0] * 0.5f, t0, v[i + 1] - off[i + 1] * 0.5f, t0, v[i + 2] - off[i + 2] * 0.5f, t0);
	for (int i = 0; i < count; i++)
	{
		const int j = (i + 1) % count;
		const Tex2F tn(nrm[i].x, nrm[i].y);
		const Vec2 inner0 = v[i] - off[i] * 0.5f, inner1 = v[j] - off[j] * 0.5f;
		const Vec2 outer0 = v[i] + off[i] * 0.5f, outer1 = v[j] + off[j] * 0.5f;
		tri(inner0, t0, inner1, t0, outer1, tn);
		tri(inner0, t0, outer0, tn, outer1, tn);
	}
	_trianglesDirty = true;
}

HardStreak* HardStreak::createDuplicate()
{
	HardStreak* d = HardStreak::create();
	if (!d) return nullptr;
	d->setBlendFunc(getBlendFunc());
	d->_currentPoint = _currentPoint;
	d->_waveSize = _waveSize;
	d->_pulseSize = _pulseSize;
	d->_isSolid = _isSolid;
	d->_isFlipped = _isFlipped;
	d->setOpacity(getOpacity());
	d->setColor(getColor());
	d->_points = _points;
	if (getParent()) getParent()->addChild(d, getLocalZOrder());
	d->setPosition(getPosition());
	d->resumeStroke();
	return d;
}
