#include "InfoAlertButton.h"

#include "AlertLayer.h"
#include "axmol/2d/Sprite.h"

USING_NS_AX;

InfoAlertButton* InfoAlertButton::create(const std::string& title, const std::string& desc, float scale, bool scrolling,
	float height, float textScale)
{
	auto sprite = Sprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
	sprite->setScale(scale);
	auto* item = new (std::nothrow) InfoAlertButton("", sprite, nullptr);
	if (!item || !item->init())
	{
		AX_SAFE_DELETE(item);
		return nullptr;
	}
	item->setSizeMult(1.5f);
	item->m_title = title;
	item->m_description = desc;
	item->m_textScale = textScale;
	item->m_scroll = scrolling;
	item->_scrollHeight = height;
	item->autorelease();
	return item;
}

// 0x3cd830: only the alert (CCMenuItemSpriteExtra::activate is not called)
void InfoAlertButton::activate()
{
	if (!isEnabled())
		return;
	if (m_scroll)
		AlertLayer::createScrolling(m_title, m_description, "OK", "", 430.f, _scrollHeight, nullptr, nullptr)->show();
	else
		AlertLayer::create(m_title, m_description, "OK", 430.f, nullptr)->show();   // (m_textScale != 1 is not ported: AlertLayer has no such argument)
}
