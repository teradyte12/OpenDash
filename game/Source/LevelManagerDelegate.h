#pragma once
#include <string>

namespace cocos2d { class CCArray; }

// GD LevelManagerDelegate (2.2091): GameLevelManager's m_levelManagerDelegate. onGetOnlineLevelsCompleted (0x22b650)
// calls setupPageInfo (slot 4) with the reply's "total:offset:count", then loadLevelsFinished(levels, key) (slot 1);
// a failed reply calls loadLevelsFailed(key) (slot 3). The two-argument forms pass type 0 on (0xd2ad0 / 0xd2ae0).
// OpenDash's own screens use GameLevelManager::LevelManagerDelegate; this one is for Geode mods (GameLevelManager.h).
class LevelManagerDelegate
{
public:
	virtual void loadLevelsFinished(cocos2d::CCArray* levels, char const* key);
	virtual void loadLevelsFailed(char const* key);
	virtual void loadLevelsFinished(cocos2d::CCArray* levels, char const* key, int type);
	virtual void loadLevelsFailed(char const* key, int type);
	virtual void setupPageInfo(std::string info, char const* key);

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/LevelManagerDelegate.inc>
#endif
};
