#include "GhostTrailEffect.h"

#include "BaseGameLayer.h"
#include "PlayerObject.h"
#include "axmol/2d/ActionInstant.h"
#include "axmol/2d/ActionInterval.h"
#include "axmol/2d/Sprite.h"

USING_NS_AX;

// GhostTrailEffect::create (0x76a80)
GhostTrailEffect* GhostTrailEffect::create()
{
	auto* ret = new (std::nothrow) GhostTrailEffect();
	if (ret && ret->init())
	{
		ret->autorelease();
		return ret;
	}
	AX_SAFE_DELETE(ret);
	return nullptr;
}

// GhostTrailEffect::init (0x76b70): hidden, blend {GL_ONE, GL_ONE_MINUS_SRC_ALPHA}, white, opacity 255, scale 1
bool GhostTrailEffect::init()
{
	setVisible(false);
	m_blendFunc = BlendFunc::ALPHA_PREMULTIPLIED;
	m_color = Color32(255, 255, 255, 255);
	m_opacity = 255.f;
	m_playerScale = 1.f;
	return true;
}

void GhostTrailEffect::doBlendAdditive()
{
	m_blendFunc = BlendFunc::ADDITIVE;
}

void GhostTrailEffect::runWithTarget(Sprite* sprite, float snapshotInterval, float fadeInterval, float duration,
									 float ghostScale, bool scaleTwice)
{
	m_iconSprite = sprite;
	m_snapshotInterval = snapshotInterval;
	m_fadeInterval = fadeInterval;
	if (ghostScale <= 0.1f)
		ghostScale = 0.1f;
	m_scaleTwice = scaleTwice;
	m_ghostScale = ghostScale;
	schedule(AX_SCHEDULE_SELECTOR(GhostTrailEffect::trailSnapshot), snapshotInterval);
	if (duration > 0.f)
		runAction(Sequence::create(DelayTime::create(duration), CallFunc::create([this] { stopTrail(); }), nullptr));
}

// stopTrail (PlayerObject::toggleGhostEffect 0x4fd180 inlines it)
void GhostTrailEffect::stopTrail()
{
	if (m_delegate)
	{
		using Callback = void (*)(void*, GhostTrailEffect*);
		(*static_cast<Callback**>(m_delegate))[0](m_delegate, this);
	}
	unscheduleAllCallbacks();
	stopAllActions();
	removeFromParentAndCleanup(true);
}

// trailSnapshot (0x76bd0): a copy of the icon sprite's frame at the target's position (plus m_position through the icon
// sprite, in world units), rotation and flip; scale = the icon's x m_playerScale (y negated while the player's scale y
// is negative); added under the target's z order to the object layer (else the target's parent). It fades from
// m_opacity to 0 over m_fadeInterval and shrinks to x m_ghostScale; with m_scaleTwice it fades in and out over half
// the interval each while growing from m_playerScale x m_ghostScale to 1 and back.
void GhostTrailEffect::trailSnapshot(float)
{
	Sprite* target = m_playerObject ? static_cast<Sprite*>(m_playerObject) : m_iconSprite;
	Sprite* copy = Sprite::createWithTexture(m_iconSprite->getTexture());
	if (SpriteFrame* frame = m_iconSprite->getSpriteFrame())
		copy->setSpriteFrame(frame);
	copy->setBlendFunc(m_blendFunc);
	Vec2 pos = target->getPosition();
	if (m_position.x != 0.f || m_position.y != 0.f)
		pos = pos + (m_iconSprite->convertToWorldSpace(m_position) - m_iconSprite->convertToWorldSpace(Vec2(0.f, 0.f)));
	const float scaleX = m_iconSprite->getScaleX() * m_playerScale;
	float scaleY = m_iconSprite->getScaleY() * m_playerScale;
	if (m_playerObject && m_playerObject->getScaleY() < 0.f)
		scaleY = scaleY * -1.f;
	copy->setPosition(pos);
	copy->setFlippedX(target->isFlippedX());
	copy->setFlippedY(target->isFlippedY());
	copy->setRotation(target->getRotation());
	copy->setColor(m_color);
	copy->setScaleX(scaleX);
	copy->setScaleY(scaleY);
	Node* parent = m_objectLayer ? m_objectLayer : target->getParent();
	// the object layer sorts by packed keys (BaseGameLayer::packGdZ): one GD z order below the target's
	BaseGameLayer* bgl = BaseGameLayer::getInstance();
	const int z = (bgl && parent == bgl->objectLayer())
					  ? BaseGameLayer::packGdZ(BaseGameLayer::gdZOfKey(target->getLocalZOrder()) - 1, 0, 0)
					  : target->getLocalZOrder() - 1;
	parent->addChild(copy, z);
	const uint8_t opacity = static_cast<uint8_t>(static_cast<int>(m_opacity));
	if (!m_scaleTwice)
	{
		copy->setOpacity(opacity);
		copy->runAction(Sequence::create(FadeTo::create(m_fadeInterval, 0), RemoveSelf::create(true), nullptr));
		if (m_ghostScale == 1.f)
			return;
		const float sy = copy->getScaleY() * m_ghostScale * m_playerScale;
		const float sx = copy->getScaleX() * m_ghostScale * m_playerScale;
		copy->runAction(ScaleTo::create(m_fadeInterval, sx, sy));
		return;
	}
	copy->setOpacity(0);
	copy->setScale(m_playerScale * m_ghostScale);
	copy->runAction(Sequence::create(FadeTo::create(m_fadeInterval * 0.5f, opacity), FadeTo::create(m_fadeInterval * 0.5f, 0),
									 RemoveSelf::create(true), nullptr));
	if (m_ghostScale == 1.f)
		return;
	copy->runAction(Sequence::create(ScaleTo::create(m_fadeInterval * 0.5f, 1.f),
									 ScaleTo::create(m_fadeInterval * 0.5f, m_playerScale * m_ghostScale), nullptr));
}
