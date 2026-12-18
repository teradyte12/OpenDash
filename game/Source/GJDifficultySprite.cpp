#include "GJDifficultySprite.h"

#include <fmt/format.h>

#include "axmol/2d/SpriteFrameCache.h"
#include "GDParticleSystem.h"
#include "GJGameLevel.h"

using namespace ax;

// 0x3aaf10
GJDifficultySprite* GJDifficultySprite::create(int difficulty, int name)
{
	auto ret = new GJDifficultySprite();
	if (ret->init(difficulty, name))
	{
		ret->autorelease();
		return ret;
	}
	delete ret;
	return nullptr;
}

bool GJDifficultySprite::init(int difficulty, int name)
{
	return Sprite::initWithSpriteFrameName(getDifficultyFrame(difficulty, name));
}

// 0x3ab000
std::string GJDifficultySprite::getDifficultyFrame(int difficulty, int name)
{
	std::string frame = fmt::format("difficulty_{:02}_", difficulty);
	frame += name == 1 && static_cast<unsigned>(difficulty - 6) <= 4 ? "btn2_001.png" : "btn_001.png";
	if (difficulty == -1) frame = "difficulty_auto_btn_001.png";
	return frame;
}

// 0x3ab0e0
void GJDifficultySprite::updateDifficultyFrame(int difficulty, int name)
{
	setSpriteFrame(SpriteFrameCache::getInstance()->getSpriteFrameByName(getDifficultyFrame(difficulty, name)));
	const Size size = getContentSize();
	const Vec2 center(size.width * 0.5f, size.height * 0.5f);
	for (auto child : getChildren()) child->setPosition(center);
}

// 0x3ab1f0: the coin behind the face (z -2), the mythic one with a particle system (z -1)
void GJDifficultySprite::updateFeatureState(int state)
{
	if (state == _featureState) return;
	_featureState = state;
	removeAllChildren();
	if (_featureState == 0) return;

	const char* coin = "GJ_featuredCoin_001.png";
	switch (_featureState)
	{
	case 4: coin = "GJ_epicCoin3_001.png"; break;
	case 3: coin = "GJ_epicCoin2_001.png"; break;
	case 2: coin = "GJ_epicCoin_001.png"; break;
	}
	auto sprite = Sprite::createWithSpriteFrameName(coin);
	addChild(sprite, -2);
	sprite->setPosition(getContentSize().width * 0.5f, getContentSize().height * 0.5f);

	if (_featureState == 4)
	{
		auto particle = GDParticleSystem::createFromString(
			"30a-1a1.3a0.2a20a90a0a10a5a20a20a0a0a8a0a0a0a4a1a0a0a0a0a1a0a1a0a1a0a1a1a0a0a0a0a0.784314a0a1a0a1a0a0.27a0a0.27"
			"a0a0a0a0a0a0a0a0a2a1a0a0a0a0a0a0a0.25a0a0a0a0a0a0a0a0a0a0a0");
		addChild(particle, -1);
		particle->setScale(0.9f);
		particle->resetSystem();
		particle->setPosition(getContentSize().width * 0.5f, getContentSize().height * 0.5f);
		for (int i = 0; i < 5; i++) particle->update(0.15f);
	}
}

// m_isEpic >= 3 mythic, 2 legendary, 1 epic; else m_featured > 0 featured
int GJDifficultySprite::featureStateOf(GJGameLevel* level)
{
	if (level->_featureScore <= 0 && level->_epic <= 0) return 0;
	if (level->_epic <= 0) return 1;
	if (level->_epic >= 3) return 4;
	return level->_epic >= 2 ? 3 : 2;
}

void GJDifficultySprite::updateFeatureStateFromLevel(GJGameLevel* level)
{
	updateFeatureState(featureStateOf(level));
}
