#pragma once
#include "axmol/2d/Sprite.h"

// GD PlayerFireBoostSprite (0x5023e0): the flame sprite of the robot boost and the three swing flames
class PlayerFireBoostSprite : public ax::Sprite
{
  public:
	static PlayerFireBoostSprite* create();   // fireBoost_001.png, anchor (0.5, 1)

	void animateFireIn();          // ScaleTo(0.06, size * 0.6, size * 1.5), then loopFireAnimation
	void animateFireOut();         // ScaleTo(0.4, 0.01)
	void loopFireAnimation();      // 0x5024e0

	float m_size = 1.f;            // +0x258

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/PlayerFireBoostSprite.inc>
#endif
};
