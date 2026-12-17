#pragma once

#include "axmol/scene/Node.h"
#include "axmol/base/Types.h"

namespace ax
{
class Sprite;
}
class PlayerObject;

// GD's GhostTrailEffect (2.2091): an invisible node that leaves a fading copy of a sprite behind on every snapshot (the
// player's echo trail, PlayerObject::toggleGhostEffect 0x4fd180). create 0x76a80, init 0x76b70, trailSnapshot 0x76bd0;
// runWithTarget, stopTrail and doBlendAdditive are inline on Windows.
class GhostTrailEffect : public ax::Node
{
public:
	static GhostTrailEffect* create();
	bool init() override;

	// {GL_SRC_ALPHA, GL_ONE}
	void doBlendAdditive();
	// the target sprite, snapshot every snapshotInterval s, each copy fading over fadeInterval; stops itself after
	// duration (> 0); ghostScale at least 0.1
	void runWithTarget(ax::Sprite* sprite, float snapshotInterval, float fadeInterval, float duration, float ghostScale,
					   bool scaleTwice);
	// tells the delegate, stops and removes the node (its copies fade out on their own)
	void stopTrail();
	void trailSnapshot(float dt);

	float m_snapshotInterval = 0.f;
	float m_fadeInterval = 0.f;
	float m_ghostScale = 0.f;
	bool m_scaleTwice = false;
	float m_playerScale = 0.f;
	ax::BlendFunc m_blendFunc{};
	ax::Sprite* m_iconSprite = nullptr;
	// the player the copies follow (position, rotation, flip, z order, parent); the icon sprite when unset
	PlayerObject* m_playerObject = nullptr;
	// where the copies go (the player's parent when unset)
	ax::Node* m_objectLayer = nullptr;
	float m_opacity = 0.f;
	// an object whose first virtual function stopTrail calls with this node
	void* m_delegate = nullptr;
	ax::Color32 m_color{0, 0, 0, 255};
	// offset in the icon sprite's space, added in world units (the robot / spider head: PlayerObject::update)
	ax::Vec2 m_position;
	bool m_unk194 = false;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/GhostTrailEffect.inc>
#endif
};
