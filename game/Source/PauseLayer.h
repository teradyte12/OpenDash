#pragma once

#include <vector>

#include "axmol/2d/Layer.h"
#include "axmol/base/KeyboardEvent.h"
#include "GameManager.h"
#include "GDArrayRef.h"

class GameObject;
class Slider;
class SliderThumb;
class MenuItemSpriteExtra;
class GDMenu;
class TimeSpeedControl;
namespace ax
{
	class Label;
	class Menu;
	class Sprite;
}

// GD 2.2091 PauseLayer (a CCBlockLayer; PC customSetup 0x4d68e0). Everything but the hide-UI toggle lives in a content
// layer (+0x278) that slides off screen when the UI is hidden.
class PauseLayer : public ax::LayerColor, public VolumeChangeDelegate
{
public:
	static PauseLayer* create(bool unfocused);
	~PauseLayer() override;

	// GD's button callbacks, with GD's signature (the button as sender)
	OD_HOOKABLE void onResume(ax::Object* sender = nullptr);         // 0x4dac50
	OD_HOOKABLE void onNormalMode(ax::Object* sender = nullptr);     // 0x4dab90
	OD_HOOKABLE void onPracticeMode(ax::Object* sender = nullptr);   // 0x4daac0
	OD_HOOKABLE void onRestart(ax::Object* sender = nullptr);        // 0x4dae30
	OD_HOOKABLE void onRestartFull(ax::Object* sender = nullptr);    // 0x4daf60
	// PauseLayer::onTryEdit / onEdit / goEdit (PC 2.2091 0x4db090 / 0x4db250 / 0x4db450): the editor button
	void onTryEdit(ax::Object* sender = nullptr);
	OD_HOOKABLE void onEdit(ax::Object* sender = nullptr);
	OD_HOOKABLE void goEdit();
	void tryQuit();
	OD_HOOKABLE void onQuit(ax::Object* sender = nullptr);           // 0x4db760
	void onToggleUI();
	void onSideButtonPressed(MenuItemSpriteExtra* item);
	// PauseLayer::onChangeStartpos (0x4d93c0): the sender's tag -1 / +1 = the arrows, a null sender refreshes the label
	OD_HOOKABLE void onChangeStartpos(ax::Object* sender);
	void onShowStartposBrowser();
	void onCreateStartpos();
	void startPosSelected(int index);        // StartPosBrowserDelegate
	void createStartPosPopupClosed();        // CreateStartPosPopupDelegate
	// 0x1822f0 / 0x182390; the sender is the SliderThumb
	OD_HOOKABLE void musicSliderChanged(ax::Object* sender);
	OD_HOOKABLE void sfxSliderChanged(ax::Object* sender);
	void volumeChanged() override;           // VolumeChangeDelegate (GameManager +0x3d8)
	void keyBackClicked();
	// 0x4db900 (CCKeyboardDelegate::keyDown, GD's enumKeyCodes are the Windows virtual keys)
	OD_HOOKABLE void keyDown(ax::gd::enumKeyCodes key, double timestamp) override;
	bool handleAction(int action, bool down);

	// PauseLayer::customSetup (PC 2.2091 0x4d68e0): public and out of line
	OD_HOOKABLE virtual void customSetup();   // (virtual as in GD)
	// PauseLayer::init(bool) (inlined into create on Windows)
	OD_HOOKABLE bool init(bool unfocused);

private:
	void setupSessionProgressBar();
	void setupLegacyProgressBars();
	void setupPlatformerLabels(bool tracksPercent);
	void checkQuestsStatus();
	GameObject* getQueuedStartPos() const;
	void exitLayer();

	bool _unfocused = false;                 // +0x248
	bool _keyBackLatch = false;              // +0x249: keyBackClicked latch (cleared when the exit alert is cancelled)
	bool _uiHidden = false;                  // +0x24a
	ax::Label* _startPosLabel = nullptr;     // +0x250
	int _startPosIndex = 0;                  // +0x258: 0 = none, else 1-based index into _startPosObjects
	std::vector<GameObject*> _startPosObjects;   // +0x260 getStartPosObjectsForCurrentMode
	bool _startPosChanged = false;           // +0x268: the selector was touched -> resume switches to the queued one
	TimeSpeedControl* _timeControl = nullptr;// +0x270
	ax::Layer* _content = nullptr;           // +0x278
	Slider* _musicSlider = nullptr;          // +0x280
	Slider* _sfxSlider = nullptr;            // +0x288
	ax::Menu* _hideMenu = nullptr;           // +0x290
	ax::Sprite* _questsSprite = nullptr;     // +0x298
	bool _quitting = false;                  // OpenDash: onQuit ran (the exit takes a moment while the menu is still up)

	GDArrayRef _gdStartPositions;   // the GD API's m_startPositions: _startPosObjects + what mods add

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/PauseLayer.inc>
#endif
};
