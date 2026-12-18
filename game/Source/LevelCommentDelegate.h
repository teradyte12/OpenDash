#pragma once
#include <string>

namespace cocos2d { class CCArray; }

// GD LevelCommentDelegate (2.2091): GameLevelManager's m_levelCommentDelegate. onGetLevelCommentsCompleted (0x23c890) and
// onGetAccountCommentsCompleted (0x23d100) call setupPageInfo (slot 3) with the reply's "total:offset:count", then
// loadCommentsFinished (slot 0); a failed reply calls loadCommentsFailed (slot 1). All are empty in GD. OpenDash's own
// screens use GameLevelManager::CommentDelegate; this one is for Geode mods (GameLevelManager.h).
class LevelCommentDelegate
{
public:
	virtual void loadCommentsFinished(cocos2d::CCArray* comments, char const* key) {}
	virtual void loadCommentsFailed(char const* key) {}
	virtual void updateUserScoreFinished() {}
	virtual void setupPageInfo(std::string info, char const* key) {}

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/LevelCommentDelegate.inc>
#endif
};
