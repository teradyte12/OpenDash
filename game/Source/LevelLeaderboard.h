#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "PopupLayer.h"
#include "GameLevelManager.h"
#include "axmol/math/Vec2.h"

class GJGameLevel;
class LoadingCircle;
class MenuItemSpriteExtra;
class TextArea;

namespace ax
{
	class LayerColor;
}

// GD GJLocalScore: one entry of a level's local best times / points (LevelLeaderboard::getLocalScores 0x429b30)
struct LocalLevelScore
{
	int value = 0;          // +0x38: ms (type 0) or points (type 1)
	int type = 0;           // +0x3c: the leaderboard mode
	bool current = false;   // +0x40: the last completed run's value
};

// GD LevelLeaderboard (init :558382): friends / top / weekly (+ local for platformer) tabs over a
// 340 x 220 score list; logged out = the "Create an account" text and no request.
class LevelLeaderboard : public PopupLayer, public GameLevelManager::LeaderboardDelegate
{
public:
	static LevelLeaderboard* create(GJGameLevel* level, int type, int mode);
	void show(Transitions = kScaleUp) override;
	void close() override;
	~LevelLeaderboard() override;
	OD_HOOKABLE bool init(GJGameLevel* level, int type, int mode);

private:
	void loadScores(bool force);
	void setupLeaderboard(const std::vector<ax::RefPtr<GJUserScore>>* scores, const std::vector<LocalLevelScore>* local = nullptr);
	void loadLeaderboardFinished(const std::vector<ax::RefPtr<GJUserScore>>& scores, const std::string& key) override;
	void loadLeaderboardFailed(const std::string& key) override;
	void releaseDelegate();
	void reloadLeaderboard(int type, int mode);
	MenuItemSpriteExtra* getSpriteButton(const char* frame, std::function<void(ax::Node*)> callback, ax::Node* menu, float scale,
		ax::Vec2 offset, int bg);
	void onDeleteLocalScores();
	void deleteLocalScores();
	std::string key() const;

	GJGameLevel* _level = nullptr;
	int _type = 1, _mode = 0;
	bool _platformer = false;
	ax::LayerColor* _list = nullptr;
	LoadingCircle* _loading = nullptr;
	TextArea* _error = nullptr;
	MenuItemSpriteExtra* _updateBtn = nullptr;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/LevelLeaderboard.inc>
#endif
};
