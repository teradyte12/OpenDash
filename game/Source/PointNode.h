#pragma once
#include "axmol/base/Object.h"
#include "axmol/math/Vec2.h"

// GD PointNode (a CCObject): one point of HardStreak's m_pointArray. OpenDash's HardStreak keeps its points in a vector;
// the Geode API's m_pointArray holds these.
class PointNode : public ax::Object
{
public:
	// GD inline create (HardStreak::addPoint 0x3c0710): new, m_point = point, autoreleased
	static PointNode* create(ax::Vec2 point)
	{
		auto* node = new PointNode();
		node->init(point);
		node->autorelease();
		return node;
	}
	bool init(ax::Vec2 point)
	{
		_point = point;
		return true;
	}

	ax::Vec2 _point;   // GD m_point

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/PointNode.inc>
#endif
};
