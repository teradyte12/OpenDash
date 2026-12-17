#pragma once

#include <string>

#include "MenuItemSpriteExtra.h"

// GD InfoAlertButton (2.2091 create 0x3cd630, activate 0x3cd830): a GJ_infoIcon_001 item (size mult 1.5) whose press
// shows FLAlertLayer(m_title, m_description, "OK", width 430, m_scroll, text scale m_textScale), read at the press.
// `scrolling` = the scrolling alert of height `height` (FLAlertLayer +0x24c / +0x248).
class InfoAlertButton : public MenuItemSpriteExtra
{
public:
	static InfoAlertButton* create(const std::string& title, const std::string& desc, float scale, bool scrolling = false,
		float height = 0.f, float textScale = 1.f);
	void activate() override;

	std::string m_title;
	std::string m_description;
	float m_textScale = 1.f;
	bool m_scroll = false;
	float _scrollHeight = 0.f;

private:
	using MenuItemSpriteExtra::MenuItemSpriteExtra;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/InfoAlertButton.inc>
#endif
};
