#include "OptionsLayer.h"
#include "AlertLayer.h"
#include "GameToolbox/rand.h"
#include "ButtonSprite.h"
#include "GameManager.h"
#include "GameStatsManager.h"
#include "MenuItemSpriteExtra.h"
#include "MenuItemToggler.h"
#include "Slider.h"
#include "GameToolbox/audio.h"
#include "axmol/2d/Menu.h"
#include "GDMenu.h"
#include "axmol/base/Director.h"
#include "DropDownLayer.h"
#include "AccountLoginLayer.h"
#include "GameToolbox/network.h"
#include "GameSettingsLayer.h"
#include "ParentalOptionsLayer.h"
#include "TutorialLayer.h"
#include "VideoOptionsLayer.h"
#include "DialogLayer.h"
#include "SecretLayer.h"
#include "axmol/2d/Transition.h"
#include "axmol/base/Director.h"
#include "axmol/platform/Application.h"
#include "axmol/scene/Scene.h"
#include "GameToolbox/getTextureString.h"
#include "axmol/2d/ActionInstant.h"
#include "axmol/2d/ActionInterval.h"
#include "axmol/2d/Label.h"
#include "axmol/2d/Sprite.h"

#include <cmath>
#include <cstdlib>
#include <memory>
#include <new>

USING_NS_AX;

namespace
{
// OpenDash (not in GD): before logging in, a warning about using a GD account in a game RobTop did not make; logged-in
// players go straight to the account page
void openAccount()
{
	if (GameToolbox::accountID() != 0)
	{
		AccountLayer::create()->showLayer();
		return;
	}
#ifdef __EMSCRIPTEN__
	const char* how = "Your <cy>password</c> stays on this device, but your <cy>login key</c> (which can act as your account) "
		"reaches GD's servers through <cy>opendashweb.com</c>. It is passed on and not stored.";
#else
	const char* how = "Your <cy>password</c> stays on this device: OpenDash sends the same <cy>login key</c> as the real game, "
		"straight to GD's servers.";
#endif
	auto alert = AlertLayer::create("Warning",
		std::string("OpenDash is <cr>not made by RobTop</c> and not endorsed by RobTop Games. Logging in with your GD "
		"account is at your <cr>own risk</c>.\n") + how, "Cancel", "Continue", 380.f, nullptr, nullptr);
	alert->setBtn2Callback([alert](Node*) {
		alert->close();
		AccountLayer::create()->showLayer();
	});
	alert->show();
}
}

OptionsLayer* OptionsLayer::create()
{
	auto layer = new (std::nothrow) OptionsLayer();
	if (layer && layer->init("Settings", 220.f, false))
	{
		layer->autorelease();
		layer->showLayer();
		return layer;
	}
	AX_SAFE_DELETE(layer);
	return nullptr;
}

// OptionsLayer::customSetup (2.2091 0x4cae60): seven GJ_button_01 buttons, 130 wide in the top two rows, 78 in the bottom
// one (Account, How To Play / Options, Graphics / Rate, Parent, Help); the vault lock; the Music / SFX sliders; the
// Menu Music toggle (gv 0122). Everything goes into m_mainLayer; the vault menu, which also holds the toggle, last.
void OptionsLayer::customSetup()
{
	const Vec2 win = Director::getInstance()->getVisibleSize();
	auto gm = GameManager::getInstance();

	// goldFont / GJ_button_01 buttons around (W/2, H/2 + 80)
	_optionsMenu = GDMenu::create();
	const Vec2 base = _optionsMenu->convertToNodeSpace(Vec2(win.x * 0.5f, win.y * 0.5f + 80.f));
	auto button = [this](const char* text, int width, std::function<void(Node*)> cb) {
		auto spr = ButtonSprite::create(text, width, 0, 1.f, true, GameToolbox::getTextureString("goldFont.fnt"),
										GameToolbox::getTextureString("GJ_button_01.png"), 0.f);
		auto item = MenuItemSpriteExtra::create(spr, cb);
		_optionsMenu->addChild(item);
		return item;
	};
	auto accountBtn = button("Account", 130, [](Node*) { openAccount(); });   // onAccount (OpenDash: a warning first)
	auto howToPlayBtn = button("How To Play", 130, [](Node*) { TutorialLayer::create()->show(); });   // onHelp
	auto optionsBtn = button("Options", 130, [](Node*) { GameSettingsLayer::create()->show(); });     // onOptions
	auto graphicsBtn = button("Graphics", 130, [](Node*) { VideoOptionsLayer::create()->show(); });   // onVideo
	auto rateBtn = button("Rate", 78, [](Node*) { onRate(); });
	auto parentBtn = button("Parent", 78, [](Node*) { ParentalOptionsLayer::create()->show(); });     // onParental
	// onSupport: the Settings drop-down leaves, and OptionsLayer::layerHidden then opens SupportLayer
	auto helpBtn = button("Help", 78, [this](Node*) {
		hideLayer();
		Director::getInstance()->getRunningScene()->runAction(Sequence::create(
			DelayTime::create(0.5f), CallFunc::create([]() { SupportLayer::create()->showLayer(); }), nullptr));
	});
	accountBtn->setPosition(base + Vec2(-79.f, 0.f));
	howToPlayBtn->setPosition(base + Vec2(79.f, 0.f));
	optionsBtn->setPosition(base + Vec2(-79.f, -40.f));
	graphicsBtn->setPosition(base + Vec2(79.f, -40.f));
	rateBtn->setPosition(base + Vec2(-105.f, -80.f));
	parentBtn->setPosition(base + Vec2(0.f, -80.f));
	helpBtn->setPosition(base + Vec2(105.f, -80.f));
	_dropLayer->addChild(_optionsMenu, 1);

	// the vault lock at (W - 20, H - 18): GJ_lock_open once 10 of stat "12" are collected, else a grey lock with the 10
	// needed (coin icon 0.5, "10" at 0.4)
	auto vaultMenu = GDMenu::create();
	const bool unlocked = GameStatsManager::getStat("12") >= 10;
	auto lockSpr = Sprite::createWithSpriteFrameName(unlocked ? "GJ_lock_open_001.png" : "GJ_lockGray_001.png");
	auto vault = MenuItemSpriteExtra::create(lockSpr, [this](Node*) { onSecretVault(); });
	vaultMenu->addChild(vault);
	vault->setPosition(vaultMenu->convertToNodeSpace(Vec2(win.x - 20.f, win.y - 18.f)));
	if (!unlocked)
	{
		const Size lockSize = lockSpr->getContentSize();
		auto coin = Sprite::createWithSpriteFrameName("GJ_coinsIcon2_001.png");
		lockSpr->addChild(coin);
		coin->setPosition({lockSize.width * 0.5f + 7.5f, lockSize.height * 0.5f - 21.f});
		coin->setScale(0.5f);
		auto cost = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), "10");
		lockSpr->addChild(cost);
		cost->setPosition({lockSize.width * 0.5f - 7.5f, lockSize.height * 0.5f - 21.f});
		cost->setScale(0.4f);
	}
	vault->setSizeMult(1.5f);   // +372 (m_fSizeMult); the press scale stays 1.26

	// "Music" at (W/2, H/2 - 34) with its slider 20 below (tag 0), "SFX" 40 below it with its slider (tag 1); the slider
	// values are the saved volumes (GameManager _bgVolume / _sfxVolume)
	auto musicLabel = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), "Music");
	_dropLayer->addChild(musicLabel);
	musicLabel->setPosition({win.x * 0.5f, win.y * 0.5f - 34.f});
	musicLabel->setScale(0.6f);

	_musicSlider = Slider::create([this](SliderThumb* t) { musicSliderChanged(t); });
	_musicSlider->setBarVisibility(true);
	_dropLayer->addChild(_musicSlider);
	_musicSlider->setPosition(musicLabel->getPosition() + Vec2(0.f, -20.f));
	_musicSlider->setTag(0);
	_musicSlider->setValue(gm->_bgVolume);

	auto sfxLabel = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), "SFX");
	_dropLayer->addChild(sfxLabel);
	sfxLabel->setPosition(musicLabel->getPosition() + Vec2(0.f, -40.f));
	sfxLabel->setScale(0.6f);

	_sfxSlider = Slider::create([this](SliderThumb* t) { sfxSliderChanged(t); });
	_sfxSlider->setBarVisibility(true);
	_dropLayer->addChild(_sfxSlider);
	_sfxSlider->setPosition(sfxLabel->getPosition() + Vec2(0.f, -20.f));
	_sfxSlider->setTag(1);
	_sfxSlider->setValue(gm->_sfxVolume);

	// Menu Music (gv 0122 is the off switch): a checkbox in the vault menu, ticked while the music plays, 0.6 with a 0.35
	// label above it (in m_mainLayer), at the Music label + (145, -35). createToggleButton places the checkbox through
	// the menu's parent, so the menu is in m_mainLayer meanwhile; it is then added again as GD adds it, last.
	_dropLayer->addChild(vaultMenu);
	createToggleButton("Menu\nMusic", [this](MenuItemToggler*) { onMenuMusic(); }, !gm->getGameVariable("0122"), vaultMenu,
					   musicLabel->getPosition() + Vec2(145.f, -35.f), _dropLayer, 0.6f, 0.35f, 0.f, {0.f, 2.f},
					   "bigFont.fnt", true);
	vaultMenu->retain();
	vaultMenu->removeFromParent();
	_dropLayer->addChild(vaultMenu);
	vaultMenu->release();
}

// OptionsLayer::onSecretVault (2.2091 0x4cbd30): below 10 user coins (stat "12") the Guard says one line (a random
// one 0..10 first, then the next each click, back to the first past the last); else The Vault (SecretLayer) fades in
void OptionsLayer::onSecretVault(ax::Object*)
{
	int& lastVaultDialog = _lastVaultDialog;
	if (GameStatsManager::getStat("12") >= 10)
	{
		Director::getInstance()->replaceScene(TransitionFade::create(0.5f, SecretLayer::scene()));
		return;
	}
	int index;
	if (lastVaultDialog >= 0)
		index = lastVaultDialog + 1;
	else
		index = (int)roundf((float)(GameToolbox::crand() % 32768) / 32767.f * 10.f);   // MSVC rand()
	lastVaultDialog = index;
	if (index > 10)
	{
		lastVaultDialog = 0;
		index = 0;
	}
	static const char* const kLines[11] = {"Go away!", "No!", "It's a secret...", "Stop it!", "Not allowed!", "Why u click?",
										   "Nothing to see here...", "Don't touch!", "Just, stop.", "No one seems to be home.",
										   "zzzZZZ..."};
	DialogObject* object = DialogObject::create("The Guard", kLines[index], 1, 1.f, false, Color32(255, 255, 255));
	DialogLayer* dialog = DialogLayer::createDialogLayer(object, {}, 1);
	addChild(dialog, 100);
	const Size win = Director::getInstance()->getVisibleSize();
	dialog->getMainLayer()->setPosition(Vec2(win.width * 0.5f, win.height * 0.5f));
	dialog->animateInRandomSide();
}

// OptionsLayer::onRate (2.2091 0x4cc4f0): the Steam recommendation page; GameManager m_ratedGame (+0x2cc, not saved)
// and m_hasRatedGame (+0x420, "hasRatedGame") are set
void OptionsLayer::onRate()
{
	Application::getInstance()->openURL("https://store.steampowered.com/recommended/recommendgame/322170");
	GameManager::getInstance()->set<bool>("hasRatedGame", true);
}

// OptionsLayer::onMenuMusic (GD 0x4c8820): flips gv 0122; the menu track stops when it is on, plays when it is off
void OptionsLayer::onMenuMusic()
{
	GameManager::getInstance()->toggleGameVariable("0122");
	GameManager::getInstance()->playMenuMusic();
}

// OptionsLayer::musicSliderChanged (0x4cbb20): below 0.03 is silence; the volume is kept for the menu track, which
// starts again when the volume leaves 0
void OptionsLayer::musicSliderChanged(ax::Object* sender)
{
	float v = static_cast<SliderThumb*>(sender)->getValue();
	if (v < 0.03f) v = 0.f;
	auto gm = GameManager::getInstance();
	const float old = gm->_bgVolume;
	gm->_bgVolume = v;
	GameToolbox::applyMenuMusicVolume();   // (FMODAudioEngine::setBackgroundMusicVolume: the playing menu track follows)
	if (old <= 0.f && v > 0.f)
		gm->playMenuMusic();
}

void OptionsLayer::sfxSliderChanged(ax::Object* sender)
{
	float v = static_cast<SliderThumb*>(sender)->getValue();
	if (v < 0.03f) v = 0.f;
	GameManager::getInstance()->_sfxVolume = v;
	GameToolbox::applyEffectsVolume();
}
