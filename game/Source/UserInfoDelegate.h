#pragma once

class GJUserScore;

// GD UserInfoDelegate (2.2091): GameLevelManager's m_userInfoDelegate. onGetGJUserInfoCompleted calls getUserInfoFinished
// (slot 0) or getUserInfoFailed (slot 1); userInfoChanged (slot 2) follows an edit of the stored user. All are empty in GD.
// OpenDash's own screens use GJSocialManager::UserInfoDelegate; this one is for Geode mods (GameLevelManager.h).
class UserInfoDelegate
{
public:
	virtual void getUserInfoFinished(GJUserScore* score) {}
	virtual void getUserInfoFailed(int id) {}
	virtual void userInfoChanged(GJUserScore* score) {}

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/UserInfoDelegate.inc>
#endif
};
