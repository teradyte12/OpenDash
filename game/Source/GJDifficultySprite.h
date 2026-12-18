#pragma once

#include <string>

#include "axmol/2d/Sprite.h"

class GJGameLevel;

// GD GJDifficultySprite (2.2091): a difficulty face, with the feature coin (and the mythic particles) behind it.
// name: GD's GJDifficultyName (0 short, 1 long: the demon faces 6-10 with their name); feature state: GD's
// GJFeatureState (0 none, 1 featured, 2 epic, 3 legendary, 4 mythic)
class GJDifficultySprite : public ax::Sprite
{
public:
	// 0x3aaf10 (init inlined)
	static GJDifficultySprite* create(int difficulty, int name);
	// 0x3ab000
	static std::string getDifficultyFrame(int difficulty, int name);

	bool init(int difficulty, int name);
	// 0x3ab0e0: the children stay centred
	OD_HOOKABLE void updateDifficultyFrame(int difficulty, int name);
	// 0x3ab1f0
	OD_HOOKABLE void updateFeatureState(int state);
	// (inlined in LevelInfoLayer::updateLabelValues 0x424940 and LevelCell::loadCustomLevelCell)
	void updateFeatureStateFromLevel(GJGameLevel* level);
	static int featureStateOf(GJGameLevel* level);

	int _featureState = 0;   // m_featureState

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/GJDifficultySprite.inc>
#endif
};
