#pragma once

class GJGameLevel;

// GD LevelDownloadDelegate (2.2091): GameLevelManager's m_levelDownloadDelegate. processOnDownloadLevelCompleted calls
// levelDownloadFinished (slot 0), a failed download levelDownloadFailed (slot 1); both are empty in GD. OpenDash's own
// screens use GameLevelManager::LevelDownloadDelegate; this one is for Geode mods (GameLevelManager.h).
class LevelDownloadDelegate
{
public:
	virtual void levelDownloadFinished(GJGameLevel* level) {}
	virtual void levelDownloadFailed(int response) {}

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/LevelDownloadDelegate.inc>
#endif
};
