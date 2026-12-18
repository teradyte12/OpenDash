#pragma once

namespace cocos2d { class CCArray; }

// GD LeaderboardManagerDelegate (2.2091): GameLevelManager's m_leaderboardManagerDelegate. onGetLeaderboardScoresCompleted
// (0x2384c0) and onGetLevelLeaderboardCompleted (0x239480) call loadLeaderboardFinished (slot 2) or loadLeaderboardFailed
// (slot 3). All are empty in GD. OpenDash's own screens use GameLevelManager::LeaderboardDelegate; this one is for Geode
// mods (GameLevelManager.h).
class LeaderboardManagerDelegate
{
public:
	virtual void updateUserScoreFinished() {}
	virtual void updateUserScoreFailed() {}
	virtual void loadLeaderboardFinished(cocos2d::CCArray* scores, char const* key) {}
	virtual void loadLeaderboardFailed(char const* key) {}

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/LeaderboardManagerDelegate.inc>
#endif
};
