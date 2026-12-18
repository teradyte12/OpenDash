#pragma once

// GD FriendRequestDelegate (2.2091): GameLevelManager's m_friendRequestDelegate. onGetFriendRequestsCompleted (0x254400)
// calls setupPageInfo (slot 2), then loadFRequestsFinished (slot 0), or loadFRequestsFailed (slot 1). All are empty in
// GD. loadFRequestsFailed takes GD's GJErrorCode, so the virtuals are declared with the Geode API.
// OpenDash's own screens use GJSocialManager::FriendRequestDelegate; this one is for Geode
// mods (GameLevelManager.h).
class FriendRequestDelegate
{
public:
#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/FriendRequestDelegate.inc>
#endif
};
