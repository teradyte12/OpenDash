#pragma once

// GD UserListDelegate (2.2091): GameLevelManager's m_userListDelegate. onGetUserListCompleted calls getUserListFinished
// (slot 0) or getUserListFailed (slot 1); userListChanged (slot 2) and forceReloadList (slot 3) follow follow / mute /
// block edits. All are empty in GD. The virtuals take GD's UserListType / GJErrorCode, so they are declared in the Geode
// mixin (UserListDelegate.toml). OpenDash's own screens use GJSocialManager::UserListDelegate; this one is for Geode mods
// (GameLevelManager.h).
class UserListDelegate
{
public:
#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/UserListDelegate.inc>
#endif
};
