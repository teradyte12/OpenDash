#include "PlayerFireBoostSprite.h"

#include "axmol/2d/ActionInstant.h"
#include "axmol/2d/ActionInterval.h"

#include "GameToolbox/getTextureString.h"

USING_NS_AX;

// PlayerFireBoostSprite::init (0x502480): CCSprite::initWithFile("fireBoost_001.png"), anchor (0.5, 1)
PlayerFireBoostSprite* PlayerFireBoostSprite::create()
{
	auto* s = new PlayerFireBoostSprite();
	if (s && s->initWithFile(GameToolbox::getTextureString("fireBoost_001.png")))
	{
		s->autorelease();
		s->setStretchEnabled(false);
		s->setAnchorPoint({0.5f, 1.f});
		return s;
	}
	delete s;
	return nullptr;
}

// 0x5024e0
void PlayerFireBoostSprite::loopFireAnimation()
{
	stopAllActions();
	runAction(RepeatForever::create(
		Sequence::create(ScaleTo::create(0.06f, m_size * 1.2f, m_size), ScaleTo::create(0.06f, m_size * 0.6f, m_size * 1.5f), nullptr)));
}

// inlined in PlayerObject::updateSwingFire (0x4f9080)
void PlayerFireBoostSprite::animateFireIn()
{
	stopAllActions();
	runAction(Sequence::create(ScaleTo::create(0.06f, m_size * 0.6f, m_size * 1.5f),
							   CallFunc::create([this]() { loopFireAnimation(); }), nullptr));
}

void PlayerFireBoostSprite::animateFireOut()
{
	stopAllActions();
	runAction(ScaleTo::create(0.4f, 0.01f, 0.01f));
}
