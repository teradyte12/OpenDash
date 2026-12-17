#include "LevelCell.h"
#include "GameToolbox/conv.h"

#include <cmath>
#include <fmt/format.h>
#include <fmt/printf.h>

#include "ButtonSprite.h"
#include "CreatorDestinations.h"
#include "MenuItemToggler.h"
#include "axmol/base/EventDispatcher.h"
#include "GameToolbox/gdsave.h"
#include "GDMenu.h"
#include "GJGameLevel.h"
#include "GameStatsManager.h"
#include "GameLevelManager.h"
#include "GJChestSprite.h"
#include "GDParticleSystem.h"
#include "axmol/2d/ActionInterval.h"
#include "axmol/2d/ActionInstant.h"
#include "axmol/ui/Scale9Sprite.h"
#include "LevelInfoLayer.h"
#include "LevelTools.h"
#include "MenuItemSpriteExtra.h"
#include "OnlineUI.h"
#include "MusicDownloadManager.h"
#include "ProfilePage.h"
#include "AlertLayer.h"
#include "axmol/2d/DrawNode.h"
#include "axmol/2d/Label.h"
#include "axmol/2d/Layer.h"
#include "axmol/2d/Sprite.h"
#include "axmol/2d/Transition.h"
#include "axmol/base/Director.h"
#include "axmol/platform/RenderView.h"
#include "GameToolbox/getTextureString.h"
#include "GameToolbox/nodes.h"

USING_NS_AX;

LevelCell* LevelCell::create(GJGameLevel* level, float width, float height)
{
	auto ret = new (std::nothrow) LevelCell(" ", width, height);
	if (ret && ret->init(level, width, height))
	{
		ret->autorelease();
		return ret;
	}
	AX_SAFE_DELETE(ret);
	return nullptr;
}

// CustomListView::getCellHeight (0x145920): 50 for list types 26 / 29 / 37
LevelCell* LevelCell::createCompact(GJGameLevel* level, float width, int listPosition, bool picker)
{
	auto ret = new (std::nothrow) LevelCell(" ", width, 50.f);
	if (!ret)
		return nullptr;
	ret->_compactView = true;
	ret->_compactNoIndex = picker;
	ret->_pickerMode = picker;
	ret->_listPosition = listPosition;
	if (ret->init(level, width, 50.f))
	{
		ret->autorelease();
		return ret;
	}
	AX_SAFE_DELETE(ret);
	return nullptr;
}

std::string LevelCell::intToShortString(int value)
{
	return GameToolbox::intToShortString(value, false);
}

int LevelCell::getBaseCurrency(int stars)
{
	static const int kTable[10] = {0, 40, 60, 100, 140, 180, 220, 280, 340, 400};
	return (stars >= 1 && stars <= 10) ? kTable[stars - 1] : 0;
}

// updateBGColor (:132132-132164): odd rows (194,114,62), even rows (161,88,44)
// 0x148990
LevelCell::LevelCell(char const* identifier, float width, float height) : TableViewCell(identifier, width, height) {}

LevelCell::~LevelCell()
{
	if (_songListener)
		MusicDownloadManager::getInstance()->removeListener(this);
	AX_SAFE_RELEASE(_separators);
}

void LevelCell::axDraw(Renderer* renderer, const Mat4& transform, uint32_t flags)
{
	TableViewCell::axDraw(renderer, transform, flags);
	if (_noSeparators)
		return;
	if (!_separators)
	{
		_separators = DrawNode::create();
		_separators->retain();
	}
	const float w = m_width, h = m_height;
	const Color lineColor(Color32(0, 0, 0, 75));
	float px = 1.f;   // one framebuffer pixel in points (glLineWidth is in pixels)
	if (auto view = Director::getInstance()->getRenderView()) px = 1.f / std::max(0.01f, view->getScaleY());
	_separators->clear();
	_separators->drawLine({1.f, h}, {w - 1.f, h}, lineColor, px, DrawNode::EndType::Butt, DrawNode::EndType::Butt);
	_separators->drawLine({1.f, 0.f}, {w - 1.f, 0.f}, lineColor, px, DrawNode::EndType::Butt, DrawNode::EndType::Butt);
	_separators->setGlobalZOrder(getGlobalZOrder());
	_separators->axDraw(renderer, transform, flags);
}

void LevelCell::updateBGColor(int row)
{
	m_backgroundLayer->setColor((row & 1) ? Color32(194, 114, 62) : Color32(161, 88, 44));
	m_backgroundLayer->setOpacity(255);
}

// GJDifficultySprite::updateFeatureStateFromLevel (:508874-508905) + updateFeatureState (:508781)
static const char* featureCoinFrame(GJGameLevel* level)
{
	if (level->_epic <= 0 && level->_featureScore <= 0) return nullptr;
	if (level->_epic <= 0) return "GJ_featuredCoin_001.png";
	if (level->_epic == 1) return "GJ_epicCoin_001.png";
	if (level->_epic == 2) return "GJ_epicCoin2_001.png";
	return "GJ_epicCoin3_001.png";
}

// loadCustomLevelCell (2.2091 0x149120): the rating, a demon's icon instead
static int difficultyIndex(GJGameLevel* level)
{
	if (level->_demon)
		return GJGameLevel::demonIconForDifficulty(level->_demonDifficulty);
	return level->getAverageDifficulty();
}

// LevelCell::loadLocalLevelCell (2.2091 0x14c7f0): a created level's row in My Levels - name, "Rev. N", View, then
// length / song / status in a row along the bottom
void LevelCell::loadLocalLevelCell()
{
	GJGameLevel* level = m_level;
	Node* menu = _mainMenu;
	const float w = m_width, h = m_height;
	const std::string bigFont = GameToolbox::getTextureString("bigFont.fnt");

	auto name = Label::createWithBMFont(bigFont, level->_levelName);
	m_mainLayer->addChild(name);
	name->setAnchorPoint({0.f, 0.5f});
	name->setScale(1.f);
	name->setPosition({12.f, h * 0.5f + 14.f});
	if (name->getContentSize().width > 200.f) name->setScale(200.f / name->getContentSize().width);
	name->setScale(std::min(name->getScale(), 0.8f));   // (0x14c952: then at most 0.8)

	// m_levelRev (+0x2ac, k46)
	const int rev = level->_coderKeys && level->_coderKeys->get("k46") ? level->_coderKeys->get("k46")->asInt() : 0;
	if (rev > 0)
	{
		auto revLabel = Label::createWithBMFont(GameToolbox::getTextureString("goldFont.fnt"), fmt::format("Rev. {}", rev));
		m_mainLayer->addChild(revLabel);
		revLabel->setAnchorPoint({0.f, 0.f});
		revLabel->setScale(0.4f);
		const float s = name->getScale();
		const Size ns = name->getContentSize();
		revLabel->setPosition(name->getPosition() + Vec2(ns.width * s + 10.f, -(ns.height * 0.5f) * s));
	}

	auto btnSprite = ButtonSprite::create("View", 50, 0, 0.6f, false, bigFont, GameToolbox::getTextureString("GJ_button_01.png"), 30.f);
	auto viewBtn = OnlineUI::item(btnSprite, [this](Node* n) { onClick(n); });
	// m_sizeMult 1.5, 1 when the level has a check box beside it (+0x34c)
	viewBtn->setSizeMult(level->_selectable ? 1.f : 1.5f);
	menu->addChild(viewBtn);
	_point = {(w - btnSprite->getContentSize().width * 0.5f) - 9.f, h * 0.5f};
	viewBtn->setPosition(_point - menu->getPosition());

	// length, song, status: icon (scale 0.7), label 9 px right (anchor (0, 0.5), scale min(limit / width, 0.4)), the
	// next icon 17 px after the label
	auto addLabel = [&](Sprite* icon, const std::string& text, float limit) {
		auto l = Label::createWithBMFont(bigFont, text);
		m_mainLayer->addChild(l);
		l->setAnchorPoint({0.f, 0.5f});
		l->setPosition(icon->getPosition() + Vec2(9.f, 0.f));
		l->setScale(std::min(limit / l->getContentSize().width, 0.4f));
		return l;
	};
	auto addIcon = [&](const char* frame, Vec2 pos) {
		auto s = Sprite::createWithSpriteFrameName(frame);
		m_mainLayer->addChild(s);
		s->setPosition(pos);
		s->setScale(0.7f);
		return s;
	};
	static const char* kLen[6] = {"Tiny", "Short", "Medium", "Long", "XL", "Plat."};
	auto timeIcon = addIcon("GJ_timeIcon_001.png", {name->getPosition().x + 9.f, 20.f});
	auto lenLabel = addLabel(timeIcon, (level->_length >= 0 && level->_length <= 5) ? kLen[level->_length] : "Tiny", 100.f);

	auto noteIcon = addIcon("GJ_noteIcon_001.png",
		lenLabel->getPosition() + Vec2(lenLabel->getScale() * lenLabel->getContentSize().width + 17.f, 0.f));
	std::string songName;
	if (level->_songID != 0)
	{
		auto info = MusicDownloadManager::getInstance()->getSongInfoObject(level->_songID);
		songName = info ? info->songName : "Unknown";
	}
	else
		songName = LevelTools::getAudioTitle(level->_officialSongID);
	auto songLabel = addLabel(noteIcon, songName, 100.f);

	auto infoIcon = addIcon("GJ_infoIcon_001.png",
		songLabel->getPosition() + Vec2(songLabel->getScale() * songLabel->getContentSize().width + 17.f, 0.f));
	const bool uploaded = level->_coderKeys && level->_coderKeys->get("k15") && level->_coderKeys->get("k15")->asBool();
	addLabel(infoIcon, uploaded ? "Uploaded" : level->_isVerified ? "Verified" : "Unverified", 60.f);
}

// FUN_140148cc0: the level a safe row opens - a copy (FUN_140263800 copies the online fields, not +0x584) whose daily id
// is the row's +0x584 (GD keeps the id as a seed value: random offset, same value)
GJGameLevel* LevelCell::safeLevelCopy(GJGameLevel* level)
{
	auto copy = new GJGameLevel(*level);
	copy->_dailyNumber = level->_safeDailyID;
	copy->_safeDailyID = 0;
	return copy;
}

// FUN_140148d30 (LevelBrowserLayer's key unlock): the row is rebuilt; the old button's image scales up and fades out
// over 0.3 s with a one-shot particle burst
void LevelCell::playUnlockEffect()
{
	if (!_button || !m_mainLayer) return;
	Node* image = _button->getSprite();
	if (!image) return;
	const Vec2 world = _button->getParent()->convertToWorldSpace(_button->getPosition());
	image->retain();
	image->removeFromParentAndCleanup(false);
	loadFromLevel(m_level);
	m_mainLayer->addChild(image, 10);
	image->release();
	image->setPosition(m_mainLayer->convertToNodeSpace(world));
	image->runAction(Sequence::create(ScaleBy::create(0.3f, 1.4f), RemoveSelf::create(), nullptr));
	if (auto* bs = dynamic_cast<ButtonSprite*>(image))
	{
		for (Node* c : bs->getChildren())
			if (dynamic_cast<ui::Scale9Sprite*>(c)) c->runAction(FadeOut::create(0.3f));
		if (bs->getTopSprite()) bs->getTopSprite()->runAction(FadeOut::create(0.3f));
	}
	auto ps = GDParticleSystem::createFromString(
		"40a0a0.88a0.21a-1a90a180a5a5a48a82a0a0a0a0a0a0a7a2a0a360a0.411765a1a1a1a0a1a1a0a3a2a0a60a0a0a0.737255a0a0.160784a0a1a0a0"
		".16a0.1a0.51a0.12a0a0a0a0a0a0a0a2a1a1a0a0a166a0a0a0a0a0a0a0a0a1a1a0a0a0a0");
	if (!ps) return;
	ps->setAutoRemoveOnFinish(true);
	m_mainLayer->addChild(ps, 9);
	const Size is = image->getContentSize();
	ps->setPosVar({is.width * 0.5f + 5.f, is.height * 0.5f + 5.f});
	ps->resetSystem();
	ps->setPosition(image->getPosition());
	ps->setStartColor(Color(1.f, 1.f, 1.f, 1.f));
	ps->setStartColorVar(Color(0.f, 0.f, 0.f, 1.f));
	ps->setEndColor(Color(1.f, 1.f, 1.f, 0.f));
}

// loadCustomLevelCell 0x149120: a safe row's % is its saved daily level's (getSavedDailyLevel(+0x584), when it is the
// same level id)
static int safePercent(GJGameLevel* level)
{
	GJGameLevel* d = GameLevelManager::getInstance()->getSavedDailyLevel(level->_safeDailyID);
	return d && d->_levelID == level->_levelID ? (int)d->_normalPercent : 0;
}

void LevelCell::addSelectToggle(Node* menu, const Vec2& buttonPos)
{
	if (!m_level->_selectable || _compactView) return;
	auto on = Sprite::createWithSpriteFrameName("GJ_checkOn_001.png");
	auto off = Sprite::createWithSpriteFrameName("GJ_checkOff_001.png");
	on->setScale(0.6f);
	off->setScale(0.6f);
	GJGameLevel* level = m_level;
	auto toggler = MenuItemToggler::create(off, on, [level](MenuItemToggler*) {
		level->_selected = !level->_selected;
		Director::getInstance()->getEventDispatcher()->dispatchCustomEvent("LevelSelectionChangedNotification");
	});
	toggler->toggle(level->_selected);
	toggler->setSizeMult(1.2f);
	menu->addChild(toggler);
	toggler->setPosition(buttonPos + Vec2(-50.f, 0.f) - menu->getPosition());
	_toggler = toggler;
}

bool LevelCell::init(GJGameLevel* level, float width, float height)
{
	if (!Layer::init())
		return false;
	setContentSize({width, height});
	loadFromLevel(level);
	return true;
}

// LevelCell::loadFromLevel (2.2091 0x148a80): builds (or rebuilds - FUN_140148d30 after a safe level is unlocked) the row
void LevelCell::loadFromLevel(GJGameLevel* level)
{
	// the row's own nodes go; m_backgroundLayer (the row colour) stays
	m_mainLayer->removeAllChildrenWithCleanup(true);
	if (_songListener)   // (its label is gone with the old row)
	{
		MusicDownloadManager::getInstance()->removeListener(this);
		_songListener = false;
	}
	_toggler = nullptr;
	_button = nullptr;
	m_level = level;

	auto menu = GDMenu::create();
	_mainMenu = menu;
	m_mainLayer->addChild(menu, 3);   // LevelCell::loadFromLevel 0x148a80: m_mainMenu stays at the centre

	if (level->_levelType == 2)
		loadLocalLevelCell();
	else
		loadCustomLevelCell();
	if (!_compactView)
		addSelectToggle(_mainMenu, _point);
}

// LevelCell::loadCustomLevelCell (2.2091 0x149120): an online level's row
void LevelCell::loadCustomLevelCell()
{
	GJGameLevel* level = m_level;
	Node* menu = _mainMenu;
	const float w = m_width, h = m_height;
	const std::string bigFont = GameToolbox::getTextureString("bigFont.fnt");

	const int stars = level->_stars;
	const int coins = std::min(level->_coins, 3);
	const bool isDaily = level->_dailyNumber > 0;

	// a compact row (2.2091 0x149120): the list position at (16, h / 2), the row shifted right 15 (left 5 without it)
	float indexShift = 0.f;
	if (_compactView)
	{
		indexShift = _compactNoIndex ? -5.f : 15.f;
		if (!_compactNoIndex)
		{
			auto index = Label::createWithBMFont(bigFont, fmt::format("{}", _listPosition));
			m_mainLayer->addChild(index);
			GameToolbox::limitLabelWidth(index, 20.f, 0.45f, 0.f);
			index->setPosition({16.f, h * 0.5f});
		}
	}

	// level name (:131148-131177; compact: (shift + 50, h / 2 + 16), at most 120 wide / 0.5)
	auto nameLabel = Label::createWithBMFont(bigFont, level->_levelName);
	m_mainLayer->addChild(nameLabel);
	nameLabel->setAnchorPoint({0.f, 0.5f});
	nameLabel->setScale(1.f);
	if (_compactView)
	{
		nameLabel->setPosition({indexShift + 50.f, h * 0.5f + 16.f});
		GameToolbox::limitLabelWidth(nameLabel, 120.f, 0.5f, 0.f);
	}
	else
	{
		nameLabel->setPosition({50.f, h * 0.5f + 30.f});
		GameToolbox::limitLabelWidth(nameLabel, 190.f, 0.8f, 0.f);
	}
	const Vec2 namePos = nameLabel->getPosition();
	const float nameW = nameLabel->getContentSize().width * nameLabel->getScale();

	// button caption / frame (:131198-131222). 2.2091: a safe row's saved level is getSavedDailyLevel(+0x584) when it
	// is the same level id
	GJGameLevel* saved = level;
	if (level->_safeDailyID > 0)
		if (GJGameLevel* d = GameLevelManager::getInstance()->getSavedDailyLevel(level->_safeDailyID); d && d->_levelID == level->_levelID)
			saved = d;
	std::string caption, frame;
	if (!saved->_levelString.empty())
		caption = "View", frame = "GJ_button_01.png";
	else if (level->_gameVersion <= 22)
		caption = "Get It", frame = "GJ_button_02.png";
	else
		caption = "NA", frame = "GJ_button_04.png";
	if (_pickerMode)
		caption = "Use", frame = "GJ_button_01.png";

	// The safe's levels (2.2091 loadCustomLevelCell 0x149120): +0x584 (key 65) = daily / weekly / event id. Locked = neither "dstar_" completed
	// nor unlocked with keys (GS_33, FUN_1402e7080); weekly / event unlocked, star-completed, chest not taken (0x2e68b0) shows the chest
	const int safeID = level->_safeDailyID;
	bool safeLocked = false, safeChest = false;
	if (safeID > 0)
	{
		safeLocked = !GameStatsManager::hasCompletedDailyStarKey(safeID) && !GameStatsManager::isInGS33(safeID);
		safeChest = safeID > 100000 && GameStatsManager::isInGS33(safeID) && GameStatsManager::hasCompletedDailyStarKey(safeID)
			&& !GameStatsManager::hasCompletedDailyLevel(safeID);
	}

	// play button (:131223-131286; 2.2091 0x149c99-0x14a2d6 for the safe's two)
	Node* btnSprite;
	float dailyShift = 0.f;
	bool completed = false;
	int btnTag = 0;
	float btnWidth = -1.f;   // (the chest: the item is sized 66 x 30 and the position uses that width)
	if (isDaily)
	{
		auto s = Sprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
		s->setScale(0.7f);
		btnSprite = s;
		dailyShift = 18.f;
		completed = level->_orbCompletion >= 100;
	}
	else if (safeLocked)
	{
		// tag 5: "%i" keys (goldFont, 0.7) + GJ_bigKey_001 (0.72) side by side in an empty cascading sprite, 3 apart,
		// the key 2 lower, on a GJ_button_05 ButtonSprite (width 58, height 20, scale 1)
		const int keys = safeID > 200000 ? 5 : safeID > 100000 ? 3 : 1;
		auto count = Label::createWithBMFont(GameToolbox::getTextureString("goldFont.fnt"), fmt::format("{}", keys));
		count->setScale(0.7f);
		auto key = Sprite::createWithSpriteFrameName("GJ_bigKey_001.png");
		key->setScale(0.72f);
		auto box = Sprite::create();
		box->setCascadeColorEnabled(true);
		box->setCascadeOpacityEnabled(true);
		const float bw0 = count->getContentSize().width * count->getScale() + 3.f + key->getContentSize().width * key->getScale();
		const float bh0 = key->getContentSize().height * key->getScale();
		box->setContentSize({bw0, bh0});
		box->addChild(count);
		box->addChild(key);
		// GameToolbox::alignItemsHorisontally({count, key}, 3, centre): left to right around the centre
		{
			const float cw = count->getContentSize().width * count->getScale();
			const float kw = key->getContentSize().width * key->getScale();
			float x = bw0 * 0.5f - (cw + 3.f + kw) * 0.5f;
			count->setPosition({x + cw * 0.5f, bh0 * 0.5f});
			x += cw + 3.f;
			key->setPosition({x + kw * 0.5f, bh0 * 0.5f});
		}
		key->setPosition(key->getPosition() + Vec2(0.f, -2.f));
		btnSprite = ButtonSprite::create(box, 58, 0, 20.f, 1.f, false, GameToolbox::getTextureString("GJ_button_05.png"), false);
		btnTag = 5;
		completed = false;
	}
	else if (safeChest)
	{
		// tag 6: GJChestSprite type 3 at 0.3, centred in a 66 x 30 item
		auto chest = GJChestSprite::create(3);
		chest->setScale(0.3f);
		btnSprite = chest;
		btnTag = 6;
		btnWidth = 66.f;
		completed = true;
	}
	else
	{
		btnSprite = ButtonSprite::create(caption, _compactView ? 40 : 50, 0, 0.6f, true, bigFont, GameToolbox::getTextureString(frame), 30.f);
		// completed: GameStatsManager::hasCompletedLevel, or a safe level's "dstar_" key (FUN_1402e7190)
		completed = safeID > 0 ? GameStatsManager::hasCompletedDailyStarKey(safeID) : GameStatsManager::hasCompletedLevel(level);
	}
	auto playBtn = OnlineUI::item(btnSprite, [this](Node* n) { onClick(n); });
	playBtn->setSizeMult(isDaily ? 1.f : 1.4f);
	playBtn->setTag(btnTag);
	_button = playBtn;
	menu->addChild(playBtn);
	if (btnWidth > 0.f)
	{
		playBtn->setContentSize({btnWidth, 30.f});
		btnSprite->setPosition({btnWidth * 0.5f, 15.f});
	}
	// (0x149d70: the sprite's unscaled content width)
	const float bw = btnWidth > 0.f ? btnWidth : btnSprite->getContentSize().width;
	_point = {(w - bw * 0.5f) - 9.f + dailyShift, h * 0.5f};
	playBtn->setPosition(_point - menu->getPosition());

	// creator (:131380-131433)
	int accountID = level->_accountID;
	// compact: no "By ", at most 80 wide / 0.45, 5 right of the name
	auto creatorLabel = Label::createWithBMFont(GameToolbox::getTextureString("goldFont.fnt"),
		(_compactView ? "" : "By ") + level->_levelCreator);
	GameToolbox::limitLabelWidth(creatorLabel, _compactView ? 80.f : 140.f, _compactView ? 0.45f : 0.7f, 0.f);
	const float creatorW = creatorLabel->getContentSize().width * creatorLabel->getScale();
	const Vec2 creatorPos = _compactView ? Vec2(namePos.x + nameW + creatorW * 0.5f + 5.f, namePos.y)
										 : Vec2(namePos.x + creatorW * 0.5f + 2.f, namePos.y - 22.f);
	auto creatorBtn = OnlineUI::item(creatorLabel, [accountID](Node*) {
		if (accountID > 0) ProfilePage::create(accountID, false)->show();   // onViewProfile (:126938)
	});
	menu->addChild(creatorBtn);
	creatorBtn->setPosition(creatorPos - menu->getPosition());
	if (accountID == 0)
	{
		creatorLabel->setColor({90, 255, 255});
		creatorBtn->setEnabled(false);
	}

	// song (:131434-131490)
	std::string songName;
	bool songMissing = false;
	if (level->_songID != 0)
	{
		auto info = MusicDownloadManager::getInstance()->getSongInfoObject(level->_songID);
		songName = info ? info->songName : "Unknown";
		songMissing = !info;
	}
	else
		songName = LevelTools::getAudioTitle(level->_officialSongID);
	// SongInfoObject +0x1b0 (the server's key 11, or the music library's type): 1 NCS, 2 Chompo; its logo before the name,
	// which moves right and narrows
	// (compact: (name x + 1, h / 2 - 1), at most 150 wide / 0.36)
	Vec2 songPos = _compactView ? Vec2(namePos.x + 1.f, h * 0.5f - 1.f) : Vec2(namePos.x + 2.f, h * 0.5f - 12.f);
	float songWidth = _compactView ? 150.f : 195.f;
	const float songScale = _compactView ? 0.36f : 0.45f;
	if (const SongInfo* lib = level->_songID != 0 ? MusicDownloadManager::getInstance()->getSongInfoObject(level->_songID) : nullptr;
		lib && (lib->isLibrary ? lib->libraryType : lib->nongType) > 0)
	{
		const int libType = lib->isLibrary ? lib->libraryType : lib->nongType;
		auto logo = Sprite::createWithSpriteFrameName(libType == 2 ? "chompo_small_001.png" : "ncs_small_001.png");
		m_mainLayer->addChild(logo);
		Vec2 logoPos = songPos + Vec2(14.f, -1.f);
		if (libType == 2)
		{
			logoPos += Vec2(3.f, -0.5f);
			songPos.x += 40.f;
			songWidth -= 20.f;
		}
		else
		{
			songPos.x += 34.f;
			songWidth -= 15.f;
		}
		logo->setPosition(logoPos);
	}
	auto songLabel = Label::createWithBMFont(bigFont, songName);
	songLabel->setAnchorPoint({0.f, 0.5f});
	songLabel->setPosition(songPos);
	GameToolbox::limitLabelWidth(songLabel, songWidth, songScale, 0.f);
	// GD shows "Unknown" when MusicDownloadManager has no SongInfoObject (getSongName :270058); a saved level without
	// one fetches the info here, once
	if (songMissing && level->_songID > 0)
	{
		const int songID = level->_songID;
		_songListener = true;
		auto mdm = MusicDownloadManager::getInstance();
		mdm->addListener(this, {.infoLoaded = [songLabel, songID, songWidth, songScale](const SongInfo& info) {
			if (info.songID != songID)
				return;
			auto shown = MusicDownloadManager::getInstance()->getSongInfoObject(songID);
			songLabel->setString(shown ? shown->songName : info.songName);
			songLabel->setScale(1.f);
			GameToolbox::limitLabelWidth(songLabel, songWidth, songScale, 0.f);
		}});
		mdm->getSongInfo(songID, false);
	}
	songLabel->setColor(level->_songID <= 0 ? Color32(40, 210, 255) : Color32(255, 130, 255));
	m_mainLayer->addChild(songLabel);

	// difficulty node + face (:131491-131553)
	const int diff = difficultyIndex(level);
	auto diffNode = Node::create();
	m_mainLayer->addChild(diffNode, 2);
	diffNode->setPosition({26.f, h * 0.5f});
	// compact: scale 0.7, 18 right (2 left without the index) and 1 up; the coins are not under it
	if (_compactView)
	{
		diffNode->setScale(0.7f);
		diffNode->setPosition(diffNode->getPosition() + Vec2(_compactNoIndex ? -2.f : 18.f, 1.f));
	}
	const bool coinsBelow = coins > 0 && !_compactView;
	float vy = 0.f;
	if (stars > 0) vy += coinsBelow ? 14.f : 5.f;
	else vy += coinsBelow ? 5.f : 0.f;
	if (isDaily) vy += 10.f;
	const std::string faceFrame = level->_auto ? std::string("difficulty_auto_btn_001.png") : fmt::format("difficulty_{:02}_btn_001.png", diff);
	auto face = createDifficultyFace ? createDifficultyFace(faceFrame.c_str()) : Sprite::createWithSpriteFrameName(faceFrame);
	diffNode->addChild(face, 3);
	face->setPosition({0.f, vy});
	if (const char* coinFrame = featureCoinFrame(level))
	{
		auto fc = Sprite::createWithSpriteFrameName(coinFrame);
		face->addChild(fc, -2);
		fc->setPosition(face->getContentSize() / 2);
	}

	// stars / moons (:131551-131585)
	if (stars > 0)
	{
		auto star = Sprite::createWithSpriteFrameName(level->_length == 5 ? "moon_small01_001.png" : "star_small01_001.png");
		diffNode->addChild(star);
		star->setPosition({8.f, vy - 30.f});
		auto count = Label::createWithBMFont(bigFont, fmt::format("{}", stars));
		diffNode->addChild(count);
		count->setAnchorPoint({1.f, 0.5f});
		count->setPosition(star->getPosition() + Vec2(-8.f, 0.f));
		count->setScale(0.4f);
		// :131552 (2.2091: a safe level reads its "dstar_" key, FUN_1402e7190)
		if (safeID > 0 ? GameStatsManager::hasCompletedDailyStarKey(safeID) : GameStatsManager::hasCompletedStarLevel(level))
			count->setColor({255, 255, 50});
	}

	// user coins (:131630-131741)
	for (int i = 0; i < coins; i++)
	{
		float x = 0.f;
		if (i == 0) x = coins == 2 ? -5.f : coins > 2 ? -10.f : 0.f;
		else if (i == 1) x = coins == 2 ? 5.f : 0.f;
		else x = 10.f;
		auto coin = Sprite::createWithSpriteFrameName("usercoin_small01_001.png");
		if (_compactView)
		{
			// compact: in the row at 0.7, 18 after the song name
			m_mainLayer->addChild(coin);
			coin->setScale(0.7f);
			const float songRight = songLabel->getContentSize().width * songLabel->getScale() + 18.f;
			coin->setPosition(songLabel->getPosition() + Vec2(coin->getScale() * x + songRight, 0.f));
		}
		else
		{
			diffNode->addChild(coin);
			const float y = isDaily ? vy - 60.f : stars > 0 ? vy - 45.5f : vy - 31.5f;
			coin->setPosition({x, y});
		}
		// :131683-131691: collected = a user coin or a pending one (unverified level), by getCoinKey(i + 1)
		const std::string coinKey = level->getCoinKey(i + 1);
		const bool hasCoin = GameStatsManager::hasUserCoin(coinKey) || GameStatsManager::hasPendingUserCoin(coinKey);
		if (!level->_verifiedCoins)
			coin->setColor(hasCoin ? Color32(255, 175, 75) : Color32(165, 113, 48));
		else if (!hasCoin)
			coin->setColor({165, 165, 165});
	}

	// stat row (:131742-131937; compact: icons 0.4, labels 0.3, gaps 0.8x, the row at y 8.5)
	const float iconScale = _compactView ? 0.4f : 0.6f, textScale = _compactView ? 0.3f : 0.4f;
	const float statY = _compactView ? 8.5f : 14.f;
	const float gap = (stars > 0 ? 18.f : 25.f) * (_compactView ? 0.8f : 1.f);
	auto timeIcon = Sprite::createWithSpriteFrameName("GJ_timeIcon_001.png");
	m_mainLayer->addChild(timeIcon);
	timeIcon->setPosition({namePos.x + (_compactView ? 6.f : 9.f), statY});
	timeIcon->setScale(iconScale);
	auto dlIcon = Sprite::createWithSpriteFrameName("GJ_downloadsIcon_001.png");
	m_mainLayer->addChild(dlIcon);
	dlIcon->setScale(iconScale);
	auto likeIcon = Sprite::createWithSpriteFrameName(level->_likes < 0 ? "GJ_dislikesIcon_001.png" : "GJ_likesIcon_001.png");
	m_mainLayer->addChild(likeIcon);
	likeIcon->setScale(iconScale);

	static const char* kLen[6] = {"Tiny", "Short", "Medium", "Long", "XL", "Plat."};
	auto lenLabel = Label::createWithBMFont(bigFont, (level->_length >= 0 && level->_length <= 5) ? kLen[level->_length] : "XL");
	lenLabel->setAnchorPoint({0.f, 0.5f});
	m_mainLayer->addChild(lenLabel);
	lenLabel->setPosition(timeIcon->getPosition() + Vec2(10.f, 0.f));
	lenLabel->setScale(textScale);
	GameToolbox::limitLabelWidth(lenLabel, 50.f, textScale, 0.f);

	dlIcon->setPosition({lenLabel->getPositionX() + lenLabel->getContentSize().width * lenLabel->getScale() + gap, timeIcon->getPositionY()});
	auto dlLabel = Label::createWithBMFont(bigFont, intToShortString(level->_downloads));
	dlLabel->setAnchorPoint({0.f, 0.5f});
	m_mainLayer->addChild(dlLabel);
	dlLabel->setPosition(dlIcon->getPosition() + Vec2(9.f, 0.f));
	dlLabel->setScale(textScale);
	GameToolbox::limitLabelWidth(dlLabel, 45.f, textScale, 0.f);

	likeIcon->setPosition({dlLabel->getPositionX() + dlLabel->getContentSize().width * dlLabel->getScale() + gap, timeIcon->getPositionY()});
	auto likeLabel = Label::createWithBMFont(bigFont, intToShortString(level->_likes));
	likeLabel->setAnchorPoint({0.f, 0.5f});
	m_mainLayer->addChild(likeLabel);
	likeLabel->setPosition(likeIcon->getPosition() + Vec2(10.f, 0.f));
	likeLabel->setScale(textScale);
	GameToolbox::limitLabelWidth(likeLabel, 45.f, textScale, 0.f);
	// the right edge of the last stat label
	float statRight = likeLabel->getPositionX() + likeLabel->getContentSize().width * likeLabel->getScale();

	if (stars > 1)
	{
		auto orb = Sprite::createWithSpriteFrameName("currencyOrbIcon_001.png");
		m_mainLayer->addChild(orb);
		orb->setScale(iconScale);
		orb->setPosition({likeLabel->getPositionX() + likeLabel->getContentSize().width * likeLabel->getScale() + gap, timeIcon->getPositionY()});
		// :131887-131900: getBaseCurrencyForLevel + (int)(base / 4), getAwardedCurrencyForLevel (the paid-% dict)
		const int base = GameStatsManager::getBaseCurrencyForLevel(level);
		const int total = base + (int)(base / 4.f);
		const int awarded = GameStatsManager::getAwardedCurrencyForLevel(level);
		auto orbLabel = Label::createWithBMFont(bigFont, total <= awarded ? fmt::format("{}", total) : fmt::format("{}/{}", awarded, total));
		orbLabel->setAnchorPoint({0.f, 0.5f});
		m_mainLayer->addChild(orbLabel);
		orbLabel->setPosition(orb->getPosition() + Vec2(10.f, 0.f));
		orbLabel->setScale(textScale);
		GameToolbox::limitLabelWidth(orbLabel, 45.f, textScale, 0.f);
		// 2.2091 loadCustomLevelCell 0x149120 (v423): a safe level unlocked with keys, or not
		// star-completed, greys an unfinished count (150, 150, 150); a full count is (100, 255, 255)
		const bool safeGrey = safeID > 0 && (GameStatsManager::isInGS33(safeID) || !GameStatsManager::hasCompletedDailyStarKey(safeID));
		if (safeGrey && total > awarded) orbLabel->setColor({150, 150, 150});
		else if (total == awarded) orbLabel->setColor({100, 255, 255});
		statRight = orbLabel->getPositionX() + orbLabel->getContentSize().width * orbLabel->getScale();
	}
	likeIcon->setPosition(likeIcon->getPosition() + Vec2(0.f, 1.f));

	// percent / completed (:131938-131997). Compact: centred under the list position at (16, 10), or without the index
	// left-aligned 6 before the stat row's end gap
	Vec2 pctPos{namePos.x + nameW + 10.f, namePos.y - 1.f};
	const bool pctLeft = !_compactView || _compactNoIndex;
	if (_compactView)
		pctPos = _compactNoIndex ? Vec2(statRight + gap - 6.f, statY + 1.f) : Vec2(16.f, 10.f);
	if (completed)
	{
		auto check = Sprite::createWithSpriteFrameName("GJ_completesIcon_001.png");
		if (pctLeft) check->setAnchorPoint({0.f, 0.5f});
		m_mainLayer->addChild(check);
		check->setPosition(pctPos);
		check->setScale(_compactView ? 0.5f : 0.8f);
	}
	else if (const int pctValue = safeID > 0 ? safePercent(level) : (int)level->_normalPercent; pctValue != 0)
	{
		auto pct = Label::createWithBMFont(GameToolbox::getTextureString("goldFont.fnt"), fmt::format("{}%", pctValue));
		m_mainLayer->addChild(pct, 10);
		pct->setScale(_compactView ? 0.4f : 0.6f);
		if (pctLeft) pct->setAnchorPoint({0.f, 0.5f});
		pct->setPosition(pctPos + Vec2(_compactView ? 1.f : 0.f, 0.f));
	}

	// collaboration / high object icons (:132007-132036; compact at 0.8)
	const float badgeScale = _compactView ? 0.8f : 1.f;
	Vec2 badge{creatorPos.x + creatorW * 0.5f + badgeScale * 6.f, creatorPos.y - 1.f};
	if (level->_copiedID != 0)
	{
		auto collab = Sprite::createWithSpriteFrameName("collaborationIcon_001.png");
		collab->setAnchorPoint({0.f, 0.5f});
		m_mainLayer->addChild(collab);
		collab->setPosition(badge);
		collab->setScale(badgeScale);
		badge.x += 15.f;
	}
	if (level->_objects > 40000)
	{
		auto high = Sprite::createWithSpriteFrameName("highObjectIcon_001.png");
		high->setAnchorPoint({0.f, 0.5f});
		m_mainLayer->addChild(high, 10);
		high->setPosition(badge);
		high->setScale(badgeScale);
	}
}

// LevelCell::onClick (0x14d200): the row's button (its tag: 5 / 6 the safe's key / chest). GameLevelManager::gotoLevelPage
// opens a created level (levelType 2) in EditLevelLayer.
void LevelCell::onClick(ax::Object* sender)
{
	GJGameLevel* level = m_level;
	const int btnTag = sender ? static_cast<Node*>(sender)->getTag() : 0;
	if (_pickerMode)
	{
		if (_cellAction) _cellAction(this, 1);
		return;
	}
	// list type 29 (a level list being edited): the row's up / down / flip / delete buttons (tags 1-4) send actions
	// 3 / 4 / 5 / 2 to the list's delegate
	if (static_cast<int>(m_listType) == 29 && btnTag != 0)
	{
		static constexpr int kActions[] = {3, 4, 5, 2};
		if (btnTag < 1 || btnTag > 4) return;
		if (_cellAction) _cellAction(this, kActions[btnTag - 1]);
		return;
	}
	if (level->_gameVersion > 22)
	{
		AlertLayer::create("Unavailable", "Please update your application to download this level.", "Close", nullptr)->show();
		return;
	}
	// tags 5 / 6 -> the list's delegate, cellPerformedAction(cell, listType, 9 / 10)
	if (btnTag == 5 || btnTag == 6)
	{
		if (_cellAction) _cellAction(this, btnTag == 5 ? 9 : 10);
		return;
	}
	if (level->_levelType == 2)
	{
		CreatorDestinations::editLevel(level);
		return;
	}
	// a safe level opens as its daily (FUN_140148cc0)
	GJGameLevel* page = level->_safeDailyID > 0 ? safeLevelCopy(level) : level;
	Director::getInstance()->pushScene(TransitionFade::create(0.5f, LevelInfoLayer::scene(page)));
}
