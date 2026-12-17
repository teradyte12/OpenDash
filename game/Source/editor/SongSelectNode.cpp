// GD 2.2091's SongSelectNode (0x167d80) - see SongSelectNode.h
#include "SongSelectNode.h"

#include <algorithm>

#include "ButtonSprite.h"
#include "CustomSongWidget.h"
#include "GJGameLevel.h"
#include "GameManager.h"
#include "GameToolbox/getTextureString.h"
#include "LevelEditorLayer.h"
#include "LevelTools.h"
#include "MenuItemSpriteExtra.h"
#include "MenuItemToggler.h"
#include "MusicDownloadManager.h"
#include "axmol/2d/Label.h"
#include "axmol/2d/Menu.h"
#include "axmol/2d/Sprite.h"
#include "axmol/ui/Scale9Sprite.h"
#include "fmt/format.h"

using namespace ax;

namespace
{
	const std::string font(const char* name) { return GameToolbox::getTextureString(name); }
}

// 0x167c40
SongSelectNode* SongSelectNode::create(int songID, bool customSong, gdobj::GDLevelSettings* settings, int selectType, Vec2 pos, Node* parent,
									   Menu* menu, bool noLabel)
{
	auto* r = new SongSelectNode();
	if (!r->init(songID, customSong, settings, selectType, pos, parent, menu, noLabel))
	{
		delete r;
		return nullptr;
	}
	r->autorelease();
	return r;
}

// 0x167d80
bool SongSelectNode::init(int songID, bool customSong, gdobj::GDLevelSettings* settings, int selectType, Vec2 pos, Node* parent, Menu* menu,
						  bool noLabel)
{
	if (!Node::init()) return false;
	_songID = songID;
	_settings = settings;
	_custom = selectType == 1 ? true : selectType == 2 ? false : customSong;
	const Vec2 title = pos + Vec2(-65.f, 60.f);
	if (!noLabel)
	{
		auto* l = Label::createWithBMFont(font("goldFont.fnt"), "Select Song:");
		parent->addChild(l);
		l->setPosition(title);
		l->setScale(0.8f);
		_selectSongObjects.push_back(l);
	}
	auto* box = ui::Scale9Sprite::create(font("square02_001.png"), ax::Rect(0.f, 0.f, 80.f, 80.f));
	box->setOpacity(75);
	box->setContentSize({300.f, 90.f});
	parent->addChild(box, -1);
	box->setPosition(Vec2(pos.x, title.y - 58.f));
	_selectSongObjects.push_back(box);
	_audioLabel = Label::createWithBMFont(font("bigFont.fnt"), " ");
	parent->addChild(_audioLabel);
	_audioLabel->setPosition(box->getPosition());
	_normalSongObjects.push_back(_audioLabel);
	if (!_custom) updateAudioLabel();
	const float labelY = _audioLabel->getPosition().y;
	auto arrow = [&](const char* frame, float dx, std::function<void()> cb) {
		auto* s = Sprite::createWithSpriteFrameName(frame);
		s->setScale(1.2f);
		auto* b = MenuItemSpriteExtra::create(s, [cb](Node*) { cb(); });
		fitItemToScaledSprite(b);
		menu->addChild(b);
		_normalSongObjects.push_back(b);
		b->setPosition(menu->convertToNodeSpace(Vec2(pos.x + dx, labelY)));
		b->setSizeMult(2.f);
	};
	arrow("edit_leftBtn_001.png", -120.f, [this] { audioPrevious(nullptr); });
	arrow("edit_rightBtn_001.png", 120.f, [this] { audioNext(nullptr); });
	auto modeButton = [&](const char* text, ButtonSprite** spriteOut) {
		auto* s = ButtonSprite::create(text, 40, 0, 0.4f, false, font("bigFont.fnt"), font("GJ_button_01.png"), 20.f);
		auto* b = MenuItemSpriteExtra::create(s, [this](Node* n) { onSongMode(n->getTag()); });
		b->setSizeMult(1.1f);
		menu->addChild(b);
		*spriteOut = s;
		return b;
	};
	_normalButton = modeButton("Normal", &_normalSprite);
	_normalButton->setPosition(menu->convertToNodeSpace(Vec2(pos.x + 40.f, title.y - 1.f)));
	_normalButton->setTag(1);
	_customButton = modeButton("Custom", &_customSprite);
	_customButton->setPosition(_normalButton->getPosition() + Vec2(62.f, 0.f));
	_customButton->setTag(2);
	if (selectType != 0)
	{
		_normalButton->setVisible(false);
		_normalButton->setEnabled(false);
		_customButton->setVisible(false);
		_customButton->setEnabled(false);
	}
	auto* select = ButtonSprite::create("Select Custom song", 140, 0, 0.8f, true, font("bigFont.fnt"), font("GJ_button_04.png"), 30.f);
	_selectButton = MenuItemSpriteExtra::create(select, [this](Node*) { onOpenCustomSong(); });
	menu->addChild(_selectButton);
	_selectButton->setPosition(menu->convertToNodeSpace(box->getPosition()));
	_changeSongObjects.push_back(_selectButton);
	_changeButton = MenuItemSpriteExtra::create(Sprite::createWithSpriteFrameName("GJ_changeSongBtn_001.png"), [this](Node*) { onOpenCustomSong(); });
	menu->addChild(_changeButton);
	_changeButton->setPosition(menu->convertToNodeSpace(box->getPosition() + Vec2(127.f, -20.f)));
	_changeSongObjects.push_back(_changeButton);
	_songWidget = CustomSongWidget::create(_custom && _songID != 0 ? _songID : 0, this, false, true, false, false, true, false, 0, false, false);
	parent->addChild(_songWidget);
	_songWidget->setPosition(box->getPosition());
	_selectSongObjects.push_back(_songWidget);
	onSongMode(_custom ? _customButton->getTag() : _normalButton->getTag());
	return true;
}

// 0x1686f0: "%02d: %s", at most 200 wide, at most 0.8
void SongSelectNode::updateAudioLabel()
{
	_audioLabel->setString(fmt::format("{:02}: {}", _songID + 1, LevelTools::getAudioTitle(_songID)));
	const float w = _audioLabel->getContentSize().width;
	_audioLabel->setScale(200.f / w <= 0.8f ? 200.f / w : 0.8f);
}

// 0x1687e0
void SongSelectNode::audioNext(ax::Object*)
{
	if (_songID == 21) return;
	_changed = true;
	_songID = std::clamp(_songID + 1, 0, 21);
	updateAudioLabel();
}

// 0x168820
void SongSelectNode::audioPrevious(ax::Object*)
{
	if (_songID == 0) return;
	_changed = true;
	_songID = std::clamp(_songID - 1, 0, 21);
	updateAudioLabel();
}

// 0x168880
void SongSelectNode::onSongMode(int songMode)
{
	const bool custom = songMode == 2;
	if (_custom != custom)
	{
		_custom = custom;
		_songID = 0;
		_changed = true;
		if (songMode != 2) updateAudioLabel();
	}
	_normalSprite->updateBGImage(font(custom ? "GJ_button_04.png" : "GJ_button_01.png"));
	_customSprite->updateBGImage(font(custom ? "GJ_button_01.png" : "GJ_button_04.png"));
	for (Node* n : _normalSongObjects) n->setVisible(!custom);
	for (Node* n : _changeSongObjects) n->setVisible(custom);
	_songWidget->updateSongObject(_custom ? _songID : 0);
	updateWidgetVisibility();
}

void SongSelectNode::updateWidgetVisibility()
{
	const int song = _custom ? _songID : 0;
	_songWidget->setVisible(_custom && song != 0);
	_selectButton->setVisible(_custom && song == 0);
	_changeButton->setVisible(_custom && song != 0);
}

// 0x168b30: the Terms of Use first (gv 0016; FLAlert_Clicked 0x168d60 sets it and goes on)
void SongSelectNode::onOpenCustomSong()
{
	if (GameManager::getInstance()->getGameVariable("0016")) showCustomSongSelect();
	else CustomSongWidget::showTOS([this] { showCustomSongSelect(); });
}

void SongSelectNode::showCustomSongSelect()
{
	showCustomSongLayer(_songID, [this](int id) { songIDChanged(id); }, [this] { customSongLayerClosed(); });
}

void SongSelectNode::customSongLayerClosed() { onSongMode(_customButton->getTag()); }

void SongSelectNode::songIDChanged(int id)
{
	_changed = true;
	_songID = id;
}

int SongSelectNode::getActiveSongID() { return _songID; }

// the song's file, else the level's (GJGameLevel::getAudioFileName 0x264790 of the settings' level)
std::string SongSelectNode::getSongFileName()
{
	if (_songID) return MusicDownloadManager::getInstance()->pathForSong(_songID);
	auto* ed = dynamic_cast<LevelEditorLayer*>(PlayLayer::getInstance());
	GJGameLevel* level = ed ? ed->getLevel() : nullptr;
	if (!_settings || !level) return "";
	if (level->_songID) return MusicDownloadManager::getInstance()->pathForSong(level->_songID);
	return LevelTools::getAudioFilename(level->_officialSongID);
}

gdobj::GDLevelSettings* SongSelectNode::getLevelSettings() { return _settings; }
