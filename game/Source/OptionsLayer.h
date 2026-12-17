#pragma once

#include "DropDownLayer.h"


namespace ax
{
	class Menu;
}
class Slider;
class SliderThumb;

// The "Settings" drop-down of the main menu (GD 2.2091 OptionsLayer : GJDropDownLayer, customSetup 0x4cae60); Options is
// GameSettingsLayer, Parent ParentalOptionsLayer, Help SupportLayer.
class OptionsLayer : public DropDownLayer {
public:
	// GJDropDownLayer::init("Settings", 220, false), then shown on the running scene
	static OptionsLayer* create();
	// OptionsLayer::customSetup (2.2091 0x4cae60), run by DropDownLayer::init
	OD_HOOKABLE void customSetup() override;

	ax::Menu* _optionsMenu = nullptr;   // m_optionsMenu
	Slider* _musicSlider = nullptr;     // m_musicSlider
	Slider* _sfxSlider = nullptr;       // m_sfxSlider
	int _lastVaultDialog = -1;          // m_lastVaultDialog

private:
	void onMenuMusic();                 // OptionsLayer::onMenuMusic (0x4cba10)
	// OptionsLayer::musicSliderChanged (0x4cbb20) / sfxSliderChanged (0x182390); the sender is the SliderThumb
	OD_HOOKABLE void musicSliderChanged(ax::Object* sender);
	OD_HOOKABLE void sfxSliderChanged(ax::Object* sender);
public:
	OD_HOOKABLE void onSecretVault(ax::Object* sender = nullptr);   // OptionsLayer::onSecretVault (0x4cbd30)
private:
	static void onRate();               // OptionsLayer::onRate (0x4cc4f0)

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/OptionsLayer.inc>
#endif
};
