#pragma once
#include <string>
#include <vector>

#include "axmol/2d/Layer.h"
#include "GameLevelManager.h"
#include "GDArrayRef.h"

class LoadingCircle;
class MenuItemSpriteExtra;
class GJGameLevel;
class CustomSongWidget;

namespace ax
{
	class Scene;
	class Label;
	class Sprite;
	class Menu;
}

// GD LevelInfoLayer (init :248859-249931, setupLevelInfo :248597, updateLabelValues
// :248076, setupProgressBars :246915, onPlay :247297): the page of one online level.
class GJDifficultySprite;
class LevelInfoLayer : public ax::Layer, public GameLevelManager::LevelDownloadDelegate
{
public:
	static LevelInfoLayer* create(GJGameLevel* level);
	static LevelInfoLayer* create(GJGameLevel* level, bool challenge);
	static ax::Scene* scene(GJGameLevel* level);
	// LevelInfoLayer::init (2.2091 0x41be90). GD stores challenge (+0x2c0) and branches on it; OpenDash keeps the flag
	// but ports none of those branches (its callers pass false)
	OD_HOOKABLE bool init(GJGameLevel* level, bool challenge);
	~LevelInfoLayer() override;
	void onEnter() override;
	void onExit() override;

	OD_HOOKABLE void levelDownloadFinished(GJGameLevel* level) override;   // 0x420980
	OD_HOOKABLE void updateLabelValues();   // 0x424940
	OD_HOOKABLE void setupProgressBars();   // 0x41f820
	OD_HOOKABLE void setupPlatformerStats();   // 0x41f3a0
	void onLevelLeaderboard();
	void levelDownloadFailed(int response) override;

	// GameToolbox::pointsToString: thousands separated with ","
	static std::string pointsToString(int value);

private:
	// 0x41fc00: bar, percentage label, title label
	ax::Sprite* createProgressBar(ax::Vec2 pos, int percent, ax::Color32 color, const char* title, const char* text);
	void setupLevelInfo();
	bool shouldDownloadLevel() const;
public:   // public as in GD
	void onEnterTransitionDidFinish() override;
private:
	void downloadLevel();
public:
	OD_HOOKABLE void onPlay(ax::Object* sender = nullptr);
	OD_HOOKABLE void playStep3();   // 0x4223f0
private:
	void playLevel();
	void showSongWarning();
public:
	OD_HOOKABLE void onBack(ax::Object* sender = nullptr);
	OD_HOOKABLE void tryCloneLevel(ax::Object* sender = nullptr);
	OD_HOOKABLE void confirmClone(ax::Object* sender = nullptr);
private:
	void clearPlayCircles();

	GJGameLevel* _level = nullptr;
	bool _challenge = false;              // GD m_challenge (init's second argument)
	LoadingCircle* _loading = nullptr;
	ax::Menu* _playMenu = nullptr;
	MenuItemSpriteExtra* _playBtn = nullptr;
	CustomSongWidget* _songWidget = nullptr;
	MenuItemSpriteExtra* _likeBtn = nullptr;
	std::vector<ax::Node*> _playCircles;
	int _cloneAttempts = 0;
	MenuItemSpriteExtra* _cloneBtn = nullptr;   // GD m_cloneBtn (2.2091 +0x260): shown only for a copyable level
	void updateCloneBtn();
	bool _isPlaying = false;
	bool _silentRefresh = false;   // a background re-download of an old saved copy (its 2.2 timestamp was never parsed)
	bool _songWarningAccepted = false;    // level +688
	bool _highObjectsAccepted = false;    // level +776

	ax::Vec2 _diffPos;                    // +456
	GJDifficultySprite* _diffFace = nullptr;   // m_difficultySprite
	ax::Sprite* _starIcon = nullptr;
	ax::Label* _starLabel = nullptr;
	float _starLabelY = 0.f;              // +464
	ax::Label* _lengthLabel = nullptr;    // [96]
	ax::Label* _downloadsLabel = nullptr; // [98]
	ax::Label* _likesLabel = nullptr;     // [99]
	ax::Label* _orbsLabel = nullptr;      // [100]
	ax::Sprite* _likesIcon = nullptr;     // [104]
	ax::Sprite* _orbIcon = nullptr;       // [105]
	std::vector<ax::Node*> _coins;        // [91]
	ax::Label* _exactLengthLabel = nullptr;   // 2.2091 +0x238 (last: the members before it keep their offsets)

	GDArrayRef _gdCoins;   // the GD API's m_coins: _coins + what mods add

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/LevelInfoLayer.inc>
#endif
};
