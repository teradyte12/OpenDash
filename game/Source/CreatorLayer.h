#pragma once
#include "axmol/2d/Layer.h"
#include "axmol/scene/Scene.h"
#include "axmol/base/KeyboardEvent.h"
#include "DialogLayer.h"

namespace ax
{
	class Event;
	class Sprite;
	namespace ui
	{
		class InputField;
	}
}

// GD 2.209 CreatorLayer (init 0x134180): the Create hub with 15 buttons, the vault lock, the treasure-room door and the
// back arrow. +0x1b8 .. +0x1d8: the badge-carrying button sprites. A layer in the scene scene() makes, as in GD.
class CreatorLayer : public ax::Layer, public DialogDelegate {
public:
	static ax::Scene* scene();
	static CreatorLayer* create();
	OD_HOOKABLE bool init() override;
	void onEnter() override;
	~CreatorLayer() override;
	// CreatorLayer::sceneWillResume (2.2091 0x1397e0), run by onEnter (the first entry and every return to the scene)
	OD_HOOKABLE void sceneWillResume();

	// (GD's signature)
	void onSecretVault(ax::Object* sender = nullptr);
	void onTreasureRoom(ax::Object* sender = nullptr);
	// CreatorLayer::dialogClosed (2.2091 0x1396c0): tag 0 = the Keymaster's open-door dialog, tag 1 = onAdventureMap
	void dialogClosed(DialogLayer* dialog) override;

private:
	void onBack();
	void onButton(int index);
	void onMultiplayer();
	void onAdventureMap();
	void onChallenge();
	void checkChallengeBadge();
	void checkDailyBadges();   // FUN_139530
	void onDailyPage(int type);   // FUN_1382b0 / 138340 / 1383d0
	void onGauntlets();           // FUN_137a50

	ax::ui::InputField* _levelField = nullptr;
	ax::Sprite* _challengeSprite = nullptr;   // +0x1b8 (challenge button, badge via CreatorLayer::checkQuestsStatus)
	ax::Sprite* _dailySprite = nullptr;       // +0x1c0
	ax::Sprite* _weeklySprite = nullptr;      // +0x1c8
	ax::Sprite* _eventSprite = nullptr;       // +0x1d0
	ax::Sprite* _gauntletsSprite = nullptr;   // +0x1d8
	ax::Sprite* _secretDoorSprite = nullptr;  // +0x1b0 (m_secretDoorSprite: the treasure-room door)
	int _versusCounter = 0;                   // +0x1e4 (onMultiplayer dialog cycle; 0 in GD's create)
	int _vaultCounter = -1;                   // +0x1e0 (onSecretVault dialog cycle)


#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/CreatorLayer.inc>
#endif
};
