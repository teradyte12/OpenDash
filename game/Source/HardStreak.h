#pragma once

#include <vector>
#include <axmol/2d/DrawNode.h>
#include "axmol/base/RefPtr.h"
#include "CCDrawNode.h"
#ifdef OD_GEODE  // headers the GD API below uses
#    include <Geode/opendash/mixin/HardStreak.pre.inc>
#endif

// GD's wave trail node (HardStreak): committed points plus a live head, restroked every frame (two passes when not solid) as
// one mitred quad per segment (updateStroke 0x3bfb60 -> appendQuad 0x3c0560).
// With the Geode loader it is a CCDrawNode, as in GD (init stays DrawNode's: the trail's own shader setup).
#ifdef OD_GEODE_HOST
class HardStreak : public cocos2d::CCDrawNode
#else
class HardStreak : public ax::DrawNode
#endif
{
public:
	static HardStreak* create();

	void addPoint(ax::Vec2 point);          // commit a vertex (PlayerObject::placeStreakPoint)
	void reset();                           // clear geometry + all committed points
	void stopStroke();                      // stop redrawing (also resets)
	void resumeStroke();                    // start redrawing every frame
	void clearBehindXPos(float x);          // drop points that scrolled off the LEFT edge
	void clearAboveXPos(float x);           // mirror (right edge; reverse gameplay only)

	void updateStroke(float dt);            // rebuild the quads (scheduled per frame)
	// appendQuad (0x3c0560): the quad as two triangles (0 1 2, 0 2 3) in the colour's bytes (each channel x 255, truncated)
	OD_HOOKABLE void appendQuad(ax::Vec2 const* vertices, ax::Color const& color);
	// HardStreak::createDuplicate (:389785): same blend/head/sizes/flags/opacity/colour/points, added to
	// the same parent at the same z and position, stroking - the caller fades it out (createFadeOutDartStreak)
	HardStreak* createDuplicate();
	void update(float dt) override { updateStroke(dt); }

	ax::Vec2 _currentPoint;                 // live head: the player's position this frame
	float _waveSize = 1.f;                  // m_vehicleSize (1.0 normal, 0.6 mini)
	float _pulseSize = 1.f;                 // music pulse; scales BOTH passes' widths
	bool _isSolid = false;                  // single opaque pass (GD: white primary colour)
	bool _isFlipped = false;                // reverse gameplay swaps segment ends
	bool _drawStreak = false;               // master gate (activateStreak/stopStroke)

	// GD's CCDrawNode::drawPolygon with no border: inset fill + a 1-unit opaque rim (see HardStreak.cpp); a drawPolygon
	// call on the streak (Geode's CCDrawNode) lands here
	void gdDrawPolygon(const ax::Vec2* v, int count, const ax::Color& fill);

private:
	bool init() override;
	std::vector<ax::Vec2> _points;          // committed vertices, world space
	// the Geode API's m_pointArray (a CCArray of PointNode) and the points it holds
	ax::RefPtr<ax::Object> _gdPointArray;
	std::vector<ax::Vec2> _gdPointCache;


#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/HardStreak.inc>
#endif
};
