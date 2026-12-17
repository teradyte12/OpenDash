// CustomSFXWidget (0x1601f0)
#include "CustomSFXWidget.h"

#include <cmath>
#include <cstdio>
#include <fmt/printf.h>

#include "AlertLayer.h"
#include "CustomSongWidget.h"
#include "GameManager.h"
#include "GDMenu.h"
#include "MenuItemSpriteExtra.h"
#include "MusicDownloadManager.h"
#include "OnlineUI.h"
#include "axmol/2d/ActionInstant.h"
#include "axmol/2d/ActionInterval.h"
#include "axmol/2d/Label.h"
#include "axmol/2d/Sprite.h"
#include "axmol/2d/SpriteFrameCache.h"
#include "axmol/ui/Scale9Sprite.h"
#include "GameToolbox/audio.h"
#include "GameToolbox/getTextureString.h"
#include "GameToolbox/nodes.h"

USING_NS_AX;

namespace
{
	void setFrame(MenuItemSpriteExtra* item, const char* frame)
	{
		if (auto spr = dynamic_cast<Sprite*>(item->m_pSprite))
			if (auto f = SpriteFrameCache::getInstance()->getSpriteFrameByName(frame)) spr->setSpriteFrame(f);
	}

	MenuItemSpriteExtra* frameItem(const char* frame, float scale, std::function<void(Node*)> cb)
	{
		auto spr = Sprite::createWithSpriteFrameName(frame);
		spr->setScale(scale);
		return OnlineUI::item(spr, std::move(cb));
	}

	float scaledWidth(Node* n) { return n->getContentSize().width * n->getScale(); }

	// 0x481930: bytes as "%0.1f %s" with B / KB / MB
	std::string sizeString(int bytes)
	{
		static const char* units[] = {"B", "KB", "MB"};
		int unit = 0;
		float value = (float)bytes;
		for (float i = (float)bytes * 0.0009765625f; std::round(i) >= 1.f; i = i * 0.0009765625f)
		{
			if (unit >= 2)
				break;
			value = i;
			++unit;
		}
		return fmt::sprintf("%0.1f %s", value, units[unit]);
	}
}

CustomSFXWidget::~CustomSFXWidget()
{
	MusicDownloadManager::getInstance()->removeListener(this);
}

// 0x160070
CustomSFXWidget* CustomSFXWidget::create(SFXInfoObject* sfx, CustomSFXDelegate* delegate, bool a, bool, bool, bool, bool e, bool f, bool g)
{
	auto ret = new (std::nothrow) CustomSFXWidget();
	if (ret && ret->init(sfx, delegate, a, true, true, false, e, f, g))
	{
		ret->autorelease();
		return ret;
	}
	AX_SAFE_DELETE(ret);
	return nullptr;
}

// 0x1601f0
bool CustomSFXWidget::init(SFXInfoObject* sfx, CustomSFXDelegate* delegate, bool showDelete, bool showPlay, bool showDownload, bool,
						   bool compact, bool favourite, bool customActions)
{
	if (!Node::init())
		return false;
	if (sfx)
		_object = std::make_unique<SFXInfo>(*sfx);
	_delegate = delegate;
	_showDelete = showDelete;
	_showPlay = showPlay;
	_showDownload = showDownload;
	_compact = compact;
	_customActions = customActions;
	// a custom entry is registered when the custom SFX dictionary holds it; one that is not (a level's) has no heart
	const bool registered = _object && MusicDownloadManager::getInstance()->isRegisteredCustomSFX(*_object);
	_favoriteAllowed = favourite && _object && !_object->folder && (_object->customID == 0 || registered);
	const bool folder = _object && _object->folder;
	const bool selected = _object && _object->id > 0 && _delegate && _delegate->getActiveSFXID() == _object->id &&
						  _delegate->getActiveCustomSFXID() == _object->customID;

	ui::Scale9Sprite* bg = nullptr;
	if (!compact)
	{
		bg = ui::Scale9Sprite::create(GameToolbox::getTextureString((folder || selected) ? "GJ_square06.png" : "GJ_square01.png"),
									  Rect(0.f, 0.f, 80.f, 80.f));
		bg->setOpacity(255);
		bg->setContentSize({320.f, 50.f});
		addChild(bg, -2);
	}
	const float folderX = folder ? 50.f : 0.f;

	// CustomSFXRowMenu
	_menu = GDMenu::create();
	_menu->setPosition(Vec2::zero);
	addChild(_menu);

	_title = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), "SFX Title");
	_idLabel = Label::createWithBMFont(GameToolbox::getTextureString("chatFont.fnt"), "SFX ID");
	_idLabel->setColor(folder ? Color32(255, 255, 255) : Color32(0, 0, 0));
	_idLabel->setOpacity(200);
	_error = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), "Error");
	_error->setColor(Color32(255, 50, 25));
	_error->setVisible(false);
	addChild(_title);
	addChild(_idLabel);
	addChild(_error);
	_title->setAnchorPoint({0.f, 0.5f});
	_error->setAnchorPoint({0.f, 0.5f});
	_idLabel->setAnchorPoint({0.f, 0.5f});
	float btnScale;
	if (compact)
	{
		_title->setPosition({-160.f, 0.f});
		_idLabel->setScale(0.4f);
		btnScale = 0.4f;
	}
	else
	{
		_title->setPosition({folderX - 150.f, 9.f});
		_error->setPosition(_title->getPosition() + Vec2(1.f, -18.f));
		_idLabel->setPosition({folderX - 149.f, -9.f});
		_idLabel->setScale(0.5f);
		btnScale = 0.585f;
	}

	_download = frameItem("GJ_downloadBtn_001.png", btnScale, [this](Node*) { onDownload(); });
	_menu->addChild(_download);
	_download->setSizeMult(1.1f);
	_cancel = frameItem("GJ_cancelDownloadBtn_001.png", btnScale, [this](Node*) { onCancelDownload(); });
	_menu->addChild(_cancel);
	_cancel->setSizeMult(1.1f);
	// (updateSFXInfo always hides the trash button again)
	_delete = frameItem("GJ_trashBtn_001.png", btnScale, [this](Node*) { onDelete(); });
	_menu->addChild(_delete);
	_delete->setSizeMult(1.2f);
	_select = frameItem("GJ_selectSongBtn_001.png", btnScale, [this](Node*) { onSelect(); });
	_menu->addChild(_select);
	_select->setSizeMult(1.2f);
	_play = frameItem("GJ_playMusicBtn_001.png", btnScale, [this](Node*) { onPlayback(); });
	_menu->addChild(_play);
	if (compact)
	{
		_download->setPosition({155.f, 0.f});
		_play->setPosition(_download->getPosition());
	}
	else
	{
		_download->setPosition({141.f, 0.f});
		_play->setPosition({141.f, 1.f});
	}
	_cancel->setPosition(_download->getPosition());
	const float step = -(float)(8 * !compact + 20);
	_delete->setPosition(_download->getPosition() + Vec2(step + step, 0.f));
	_select->setPosition(_download->getPosition() + Vec2(step, 0.f));

	if (!folder && _delegate && _delegate->showsSFXInfoButton())
	{
		auto spr = Sprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
		spr->setScale(_idLabel->getContentSize().height * _idLabel->getScale() * 1.4f / spr->getContentSize().height);
		_info = OnlineUI::item(spr, [this](Node*) { onShowInfo(); });
		_menu->addChild(_info);
		_info->setSizeMult(1.4f);
	}
	if (_favoriteAllowed)
	{
		_favorite = frameItem("gj_heartOff_001.png", compact ? 0.4f : 0.765f, [this](Node*) { onToggleFavorite(); });
		_menu->addChild(_favorite);
		_favorite->setSizeMult(1.2f);
		_favorite->setPosition(_download->getPosition() + Vec2(step + step, 0.f));
	}
	if (_customActions && _object)
	{
		if (registered)
		{
			// options (sfxEditCustomObject), then the selection check in the custom tree
			const int n = 2 + (_favoriteAllowed ? 1 : 0);
			auto opt = Sprite::createWithSpriteFrameName("sideBtn_options_001.png");
			opt->setScale(btnScale * _select->m_pSprite->getContentSize().height / opt->getContentSize().height);
			_options = OnlineUI::item(opt, [this](Node*) {
				if (_object && _delegate)
					_delegate->sfxEditCustomObject(_object.get());   // 0x1621c0
			});
			_menu->addChild(_options);
			_options->setSizeMult(1.2f);
			_options->setPosition(_download->getPosition() + Vec2((float)n * step, 0.f));
			if (_delegate && _delegate->inCustomSFXTree())
			{
				const bool on = _delegate->isCustomEntrySelected(_object->customID);
				_check = frameItem(on ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png", compact ? 0.4f : 0.65f, [this](Node*) {
					if (!_object)
						return;
					if (_delegate)
						_delegate->sfxToggleCustomSelect(_object.get());   // 0x1621e0
					updateSFXInfo();
				});
				_menu->addChild(_check);
				_check->setSizeMult(1.2f);
				_check->setPosition(_download->getPosition() + Vec2((float)(n + 1) * step, 0.f));
			}
		}
		else if (!folder)
		{
			// plus: sfxAddToFolder
			_plus = frameItem("GJ_plusBtn_001.png", compact ? 0.3f : 0.495f, [this](Node*) {
				if (_object && _delegate)
					_delegate->sfxAddToFolder(_object.get());   // 0x1621a0
			});
			_menu->addChild(_plus);
			_plus->setSizeMult(1.2f);
			_plus->setPosition(_download->getPosition() + Vec2(step * 3.f, 0.f));
		}
	}
	if (folder)
	{
		auto icon = Sprite::createWithSpriteFrameName("folderIcon_001.png");
		if (_compact)
			icon->setScale(0.5f);
		auto iconItem = OnlineUI::item(icon, [this](Node*) { onSelect(); });
		_menu->addChild(iconItem);
		iconItem->setPosition({_compact ? -150.f : -130.f, 2.f});
		auto arrow = Sprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
		arrow->setFlippedX(true);
		arrow->setScale(_compact ? 0.4f : 0.8f);
		auto arrowItem = OnlineUI::item(arrow, [this](Node*) { onSelect(); });
		arrowItem->setSizeMult(1.2f);
		_menu->addChild(arrowItem);
		arrowItem->setPosition(_download->getPosition() + Vec2(0.f, 1.f));
		if (_compact)
			_title->setPosition(_title->getPosition() + Vec2(28.f, 0.f));
	}

	_timeIcon = Sprite::createWithSpriteFrameName("GJ_timeIcon_001.png");
	_timeIcon->setScale(_compact ? 0.55f : 0.7f);
	_timeIcon->setOpacity(150);
	_timeIcon->setVisible(false);
	addChild(_timeIcon);

	if (bg && (folder || selected))
	{
		auto overlay = ui::Scale9Sprite::create(GameToolbox::getTextureString("GJ_square07.png"), Rect(0.f, 0.f, 80.f, 80.f));
		overlay->setContentSize({320.f, 50.f});
		addChild(overlay, -1);
		bg->setColor(folder ? Color32(214, 145, 96) : Color32(255, 178, 61));
	}

	_groove = Sprite::create(GameToolbox::getTextureString("slidergroove.png"));
	addChild(_groove, 3);
	_bar = Sprite::create(GameToolbox::getTextureString("sliderBar.png"));
	Texture2D::TexParams params{};
	params.minFilter = rhi::SamplerFilter::LINEAR;
	params.magFilter = rhi::SamplerFilter::LINEAR;
	params.sAddressMode = rhi::SamplerAddressMode::REPEAT;
	params.tAddressMode = rhi::SamplerAddressMode::REPEAT;
	_bar->getTexture()->setTexParameters(params);
	_groove->addChild(_bar, -1);
	_bar->setAnchorPoint({0.f, 0.f});
	_bar->setPosition({2.f, 4.f});
	_groove->setPosition({0.f, _error->getPositionY()});
	_groove->setScaleX(0.6f);
	_groove->setScaleY(0.4f);
	updateProgressBar(0);

	hideLoadingArt();
	if (_object)
	{
		_error->setVisible(false);
		_sfxID = _object->id;
	}
	updateSFXInfo();
	MusicDownloadManager::Listener l;
	l.sfxFinished = [this](int id) { downloadSFXFinished(id); };
	l.sfxFailed = [this](int id) { downloadSFXFailed(id, 0); };
	l.songStateChanged = [this] { updateSFXInfo(); };   // songStateChanged 0x1625e0
	MusicDownloadManager::getInstance()->addListener(this, std::move(l));
	if (_sfxID && MusicDownloadManager::getInstance()->isRunningActionForSongID(_sfxID))
		startMonitorDownload();
	return true;
}

void CustomSFXWidget::updateSFXObject(SFXInfoObject* sfx)
{
	unschedule("od_sfxProgress");
	hideLoadingArt();
	_error->setVisible(false);
	_object = sfx ? std::make_unique<SFXInfo>(*sfx) : nullptr;
	_sfxID = _object ? _object->id : 0;
	updateSFXInfo();
	if (_sfxID && MusicDownloadManager::getInstance()->isRunningActionForSongID(_sfxID))
		startMonitorDownload();
}

void CustomSFXWidget::updateLengthMod(float mod)
{
	_lengthMod = mod;
}

// 0x1630c0
float CustomSFXWidget::infoButtonWidth() const
{
	if (!_info)
		return 0.f;
	return scaledWidth(_info->m_pSprite) + 6.f;
}

// 0x1625f0
void CustomSFXWidget::updateSFXInfo()
{
	auto mdm = MusicDownloadManager::getInstance();
	if (!_object)
	{
		_title->setString("No SFX loaded");
		_idLabel->setString("");
	}
	else
	{
		_title->setString(_object->name);
		std::string text;
		if (_object->folder)
			text = fmt::sprintf("Files: %i", (int)_object->children.size());
		else if (!_compact)
			text = fmt::sprintf("ID: %i  Size: %s", _object->id, sizeString(_object->size));
		else
			text = fmt::sprintf("%i", _object->id);
		if (_object->duration > 0)
		{
			const float seconds = (float)_object->duration / 100.f;
			if (_lengthMod <= 0.f || _lengthMod == 1.f)
				text = fmt::sprintf("%s  (%.2f s)", text, seconds);
			else
				text = fmt::sprintf("%s  (%.2f s) (%.2f s)", text, seconds, seconds / _lengthMod);
		}
		_idLabel->setString(text);
	}

	if (!_object || _object->folder)
	{
		_download->setVisible(false);
		_cancel->setVisible(false);
		_select->setVisible(false);
		_play->setVisible(false);
		_delete->setVisible(false);
		hideLoadingArt();
	}
	else if (mdm->isSFXDownloaded(_object->id))
	{
		_download->setVisible(false);
		_cancel->setVisible(false);
		_delete->setVisible(_showDelete);
		if (_showDelete && _delegate)
		{
			_select->setVisible(true);
			if (_delegate->getActiveSFXID() == _object->id && _delegate->getActiveCustomSFXID() == _object->customID)
			{
				_select->setEnabled(false);
				setFrame(_select, "GJ_selectSongOnBtn_001.png");
			}
			else
			{
				_select->setEnabled(true);
				setFrame(_select, "GJ_selectSongBtn_001.png");
			}
		}
		else
		{
			_select->setVisible(false);
		}
		_play->setVisible(_showPlay);
		hideLoadingArt();
	}
	else
	{
		_select->setVisible(false);
		_play->setVisible(false);
		_delete->setVisible(false);
		const bool running = mdm->isRunningActionForSongID(_sfxID) || _downloadStarted;
		_download->setVisible(!running && _showDownload);
		_cancel->setVisible(running && _showDownload);
	}

	// the heart: the library id in MDLM_004, a custom entry's custom id in MDLM_011
	if (_favorite && _object)
	{
		const bool on = _object->customID <= 0 ? mdm->savedSet("MDLM_004").contains(_object->id)
											   : mdm->savedSet("MDLM_011").contains(_object->customID);
		setFrame(_favorite, on ? "gj_heartOn_001.png" : "gj_heartOff_001.png");
	}
	if (_check && _object && _delegate)
		setFrame(_check, _delegate->isCustomEntrySelected(_object->customID) ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png");

	// buttons on the row
	int buttons = 1;
	if (_favoriteAllowed || _options)
		buttons = 2;
	if (_plus || (_options && _favoriteAllowed))
		buttons = 3;
	if (_check)
		buttons = 3 + (_favoriteAllowed ? 1 : 0);
	if (_compact)
	{
		const int width = buttons < 4 ? (buttons == 3 ? 150 : 200) : 130;
		GameToolbox::limitLabelWidth(_title, (float)width, 0.4f, 0.f);
		_idLabel->setPosition(_title->getPosition() + Vec2(scaledWidth(_title) + 5.f, 0.f));
		_error->setPosition(_idLabel->getPosition());
		const float idWidth = _download->getPositionX() - (float)buttons * 20.f - 10.f - _idLabel->getPositionX() - infoButtonWidth();
		GameToolbox::limitLabelWidth(_idLabel, idWidth, 0.6f, 0.4f);
	}
	else
	{
		int width = 155;
		if (buttons < 4)
			width = buttons == 3 ? 185 : (buttons == 2 ? 210 : 240);
		float w = (float)width;
		if (_object && _object->folder)
			w += -50.f;
		GameToolbox::limitLabelWidth(_title, w, 0.5f, 0.f);
		GameToolbox::limitLabelWidth(_idLabel, 255.f - infoButtonWidth(), 0.6f, 0.45f);
	}
	if (_info)
		_info->setPosition(_idLabel->getPosition() + Vec2(scaledWidth(_idLabel) + infoButtonWidth() * 0.5f + 2.f, 0.f));
	_delete->setVisible(false);
}

// 0x161e50
void CustomSFXWidget::onDownload()
{
	_error->setVisible(false);
	if (!_object)
		return;
	if (!GameManager::getInstance()->getGameVariable("0016"))
	{
		// MusicDownloadManager::showTOS; "I Accept" (FLAlert_Clicked 0x163970) sets gv 0016 and downloads
		CustomSongWidget::showTOS([this] { onDownload(); });
		return;
	}
	showLoadingArt();
	_download->setVisible(false);
	_cancel->setVisible(true);
	_delete->setVisible(false);
	_downloadStarted = false;
	MusicDownloadManager::getInstance()->downloadSFX(_sfxID);
	startMonitorDownload();
}

// 0x161d90: GD drops the "d_<id>" action (a song key: the SFX download keeps running) and reports "Download canceled."
void CustomSFXWidget::onCancelDownload()
{
	downloadSFXFailed(_sfxID, 3);
}

// 0x162060
void CustomSFXWidget::onSelect()
{
	if (_object && _delegate)
		_delegate->sfxObjectSelected(_object.get());
}

// 0x162080: the heart toggles the library id in MDLM_004 (+0x290), a custom entry's custom id (> 1) in MDLM_011 (+0x2d0)
void CustomSFXWidget::onToggleFavorite()
{
	if (!_object)
		return;
	auto mdm = MusicDownloadManager::getInstance();
	const bool custom = _object->customID > 0;
	const int id = custom ? _object->customID : _object->id;
	if (id > (custom ? 1 : 0))
	{
		auto& set = mdm->savedSet(custom ? "MDLM_011" : "MDLM_004");
		if (!set.erase(id))
			set.insert(id);
		mdm->saveStateSoon();
	}
	updateSFXInfo();
}

// 0x161810
void CustomSFXWidget::onDelete()
{
	if (!_object)
		return;
	// FLAlert_Clicked 0x161950 does not look at the button: either one deletes the file
	auto del = [this](Node*) {
		if (!_object)
			return;
		GameToolbox::stopAllEffects();
		std::remove(MusicDownloadManager::getInstance()->pathForSFX(_object->id).c_str());
		updateSFXInfo();
		_error->setVisible(true);
		_error->setColor(Color32(255, 100, 0));
		_error->setString("SFX Deleted");
		GameToolbox::limitLabelWidth(_error, 230.f, 0.4f, 0.f);
	};
	auto alert = AlertLayer::create("Delete SFX", "Do you want to <cr>Delete</c> this SFX?", "Cancel", "Delete", 300.f, del, del);
	alert->setTag(3);
	alert->show();
}

// 0x162220
void CustomSFXWidget::onPlayback()
{
	if (!_object)
		return;
	GameToolbox::stopAllEffects();
	if (_delegate && _delegate->overridePlaySFX(_object.get()))
		return;
	GameToolbox::playEffect(MusicDownloadManager::getInstance()->pathForSFX(_object->id), 1.f, 1.f);
}

// 0x163130: "Sound Info" with the id, name and folder path (a registered custom entry: the library name and its custom
// folders; a level's custom entry: its shared folders)
void CustomSFXWidget::onShowInfo()
{
	if (!_object)
		return;
	auto mdm = MusicDownloadManager::getInstance();
	std::string name = _object->name;
	std::string path = _object->sharedPath;
	if (_object->customID > 0 && mdm->isRegisteredCustomSFX(*_object))
	{
		if (const SFXInfo* lib = mdm->getSFXObject(_object->id))
			name = lib->name;
		path = mdm->customSFXDisplayPath(*_object);
	}
	else if (path.empty())
	{
		int i = 0;
		for (const SFXInfo* f = mdm->getSFXFolderObjectForID(_object->folderID); f && i < 10; f = mdm->getSFXFolderObjectForID(f->folderID))
		{
			++i;
			path.insert(0, " \\ ");
			path.insert(0, f->name);
		}
	}
	for (size_t pos = path.find(" / "); pos != std::string::npos; pos = path.find(" / ", pos + 3)) path.replace(pos, 3, " \\ ");
	if (path.size() >= 3 && path.compare(path.size() - 3, 3, " \\ ") == 0)
		path.resize(path.size() - 3);
	AlertLayer::create("Sound Info", fmt::sprintf("%i: %s\n<cl>%s</c>", _object->id, name, path), "OK", 340.f, nullptr)->show();
}

// 0x161fb0
void CustomSFXWidget::startMonitorDownload()
{
	updateProgressBar(0);
	showLoadingArt();
	unschedule("od_sfxProgress");
	schedule([this](float dt) { updateDownloadProgress(dt); }, 0.033333335f, "od_sfxProgress");
}

// 0x162480: polls the "sfx_<id>" download
void CustomSFXWidget::updateDownloadProgress(float)
{
	const int progress = _object ? MusicDownloadManager::getInstance()->sfxDownloadProgress(_object->id) : -1;
	if (_object && progress != -1)
	{
		updateProgressBar(progress);
		return;
	}
	unschedule("od_sfxProgress");
	updateSFXInfo();
}

// 0x162550
void CustomSFXWidget::updateProgressBar(int percent)
{
	if (percent < 0)
		percent = 0;
	const float w = _groove->getContentSize().width - 4.f;
	_bar->setTextureRect(Rect(0.f, 0.f, std::fmin(w, ((float)percent / 100.f) * w), 8.f));
}

// 0x161b30
void CustomSFXWidget::showLoadingArt()
{
	if (!_timeIcon)
	{
		_groove->setVisible(true);
		return;
	}
	if (_compact)
		_timeIcon->setPosition(_idLabel->getPosition() + Vec2(scaledWidth(_idLabel) + 12.f + infoButtonWidth(), 0.f));
	else
		_timeIcon->setPosition(_title->getPosition() + Vec2(scaledWidth(_title) + 14.f, 0.f));
	_timeIcon->stopAllActions();
	_timeIcon->setOpacity(25);
	_timeIcon->runAction(FadeTo::create(0.2f, 175));
	_timeIcon->setVisible(true);
}

// 0x161cf0
void CustomSFXWidget::hideLoadingArt()
{
	if (_timeIcon && _timeIcon->isVisible())
	{
		_timeIcon->stopAllActions();
		_timeIcon->runAction(Sequence::create(FadeTo::create(0.2f, 0), Hide::create(), nullptr));
	}
	_groove->setVisible(false);
}

// 0x1637f0: plays the new sound unless gv 0143
void CustomSFXWidget::downloadSFXFinished(int sfxID)
{
	if (_sfxID == sfxID && _sfxID && !GameManager::getInstance()->getGameVariable("0143"))
		onPlayback();
}

// 0x163870
void CustomSFXWidget::downloadSFXFailed(int sfxID, int error)
{
	if (_sfxID != sfxID || !_sfxID)
		return;
	_error->setVisible(true);
	_error->setColor(Color32(255, 50, 25));
	const char* text;
	switch (error)
	{
	case 1: text = "Failed to fetch SFX info."; break;
	case 2: text = "SFX is not allowed for use."; break;
	case 3: text = "Download canceled."; break;
	default: text = "Download failed. Please try again later."; break;
	}
	_error->setString(text);
	GameToolbox::limitLabelWidth(_error, 230.f, 0.4f, 0.f);
	hideLoadingArt();
	unschedule("od_sfxProgress");
	_downloadStarted = false;
	updateSFXInfo();
}
