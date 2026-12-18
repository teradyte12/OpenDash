#pragma once

#include <string_view>

#include "axmol/2d/Layer.h"
#include "axmol/2d/Sprite.h"
#include "axmol/base/Vector.h"
#include "GDArrayRef.h"
#include "axmol/base/KeyboardEvent.h"
#include "axmol/2d/Menu.h"

#include "DropDownLayer.h"

class PlayLayer;
class MenuItemSpriteExtra;
class TextArea;

// GD EndLevelLayer (2.2091 customSetup 0x203d90): the level-complete panel, a GJDropDownLayer (" ", 230) that PlayLayer::
// showEndLayer adds at z 1001 and shows with showLayer(false). m_mainLayer = _dropLayer.
class EndLevelLayer : public DropDownLayer {
private:
	PlayLayer* _playlayer = nullptr;   // +0x260 m_playLayer (cleared by onMenu / goEdit)
	bool _exiting = false;             // +0x26b m_exiting: Replay, Menu, Edit and Restart Checkpoint run once, one of them
	bool _hidden = false;              // m_hidden (onHideLayer)

	// the numbers customSetup reads off the PlayLayer
	int _jumps = 0;
	int _attempts = 0;
	int _time = 0;
	bool _platformer = false;          // PlayLayer +0x317e: the time is getPlayTimerMilli, the points (+0x864) follow it
	int _playMilli = 0;
	int _points = 0;
	bool _practice = false;            // PlayLayer +0x32e0
	bool _editorLevel = false;         // level +0x4c4 == 2
	int _levelType = 0;                // level +0x4c4

	bool _isUser = false;              // +0x268 m_notLocal: levelType != 1 -> user coins
	bool _coinsVerified = false;       // +0x269
	bool _animateCoins = false;        // m_animateCoins
	bool _endEffectPlayed = false;     // m_endEffectPlayed
	ax::Node* _mainLayer = nullptr;    // m_mainLayer (= _dropLayer)
	ax::Menu* _sideMenu = nullptr;     // +0x270 m_sideMenu
	ax::Vector<ax::Sprite*> _coinsToAnimate;   // m_coinsToAnimate: coins picked up this run (added by playCoinEffect)
	ax::Vec2 _starsPos, _orbsPos, _diamondsPos;
	int _orbs = 0;
	int _stars = 0;                    // m_stars: the level's stars, only on its first star completion
	int _moons = 0;
	int _diamonds = 0;
	bool _secretKey = false;
	bool _moonLevel = false;           // levelLength 5 (platformer) -> moons instead of stars

	void setupCoins();
	std::string getCoinString();       // 0x205c80
	void playStarEffect(float delay);
public:   // public as in GD
	void playCoinEffect(float delay);
private:
	void playCurrencyEffect(float delay);
	void playDiamondEffect(float delay);
public:
	void coinEnterFinished(ax::Vec2 pos);   // 0x2071c0
private:
	void rewardEnterFinished(ax::Vec2 pos, ax::Color32 circleColor);   // star / currency / diamondEnterFinished
	void playEndEffect();
public:
	OD_HOOKABLE void onReplay(ax::Object* sender = nullptr);   // 0x2061b0
private:
	void onMenu();                // 0x2063c0
	void onEdit();                // 0x206540
	void goEdit();                // 0x206640
	void onHideLayer();           // 0x206710
public:
	OD_HOOKABLE void onRestartCheckpoint(ax::Object* sender = nullptr);   // 0x206800
private:
	void onLevelLeaderboard();    // 0x2059c0
	void onDeathTracker();        // 0x205c40
	void keyDown(ax::EventKeyboard::KeyCode key);   // 0x2080c0
public:
	// EndLevelLayer::customSetup (0x203d90), run by DropDownLayer::init
	OD_HOOKABLE void customSetup() override;
	static EndLevelLayer* create(PlayLayer* pl);
	// EndLevelLayer::getEndText (0x208110): one of the end screen's random lines; "Do Not..." (gv 0095) picks from the long list
	static std::string_view getEndText();
	// EndLevelLayer::showLayer (0x205fe0)
	OD_HOOKABLE void showLayer(bool instant);

	GDArrayRef _gdCoinsToAnimate;   // the GD API's m_coinsToAnimate: _coinsToAnimate + what mods add

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/EndLevelLayer.inc>
#endif
};
// GD RetryLevelLayer (2.2091 customSetup 0x5609b0): shown on death with Auto-Retry (gv 0026) off outside practice - a
// GJDropDownLayer (" ", 230) with the level name, progress, "Attempt N", jumps, time and Replay / Menu in m_mainMenu.
// m_mainLayer = _dropLayer.
class RetryLevelLayer : public DropDownLayer
{
public:
	static RetryLevelLayer* create(PlayLayer* pl);
	// RetryLevelLayer::customSetup (0x5609b0), run by DropDownLayer::init
	OD_HOOKABLE void customSetup() override;
	OD_HOOKABLE void showLayer(bool instant);                  // 0x561410
	OD_HOOKABLE void onReplay(ax::Object* sender = nullptr);   // 0x561590
	OD_HOOKABLE void onMenu(ax::Object* sender = nullptr);   // 0x5616b0

	ax::Menu* _mainMenu = nullptr;   // m_mainMenu: Replay / Menu

private:
	PlayLayer* _playLayer = nullptr;
	ax::Node* _mainLayer = nullptr;
	bool _exiting = false;   // m_exitingMenu (keyBackClicked: once)

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/RetryLevelLayer.inc>
#endif
};
