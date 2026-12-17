// GD 2.2091's SetupSongTriggerPopup (0x5f25c0, object 1934), SetupSFXPopup (0x5dc700, object 3602) and the SFX popup's
// SetupReverbPopup (0x5dbc60)
#include "ObjectEditPopups.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "CustomSFXWidget.h"
#include "CustomSongWidget.h"
#include "EffectGameObject.h"
#include "GDObjectCode.h"
#include "GameManager.h"
#include "GameToolbox/audio.h"
#include "GameToolbox/nodes.h"
#include "LevelEditorLayer.h"
#include "MenuItemSpriteExtra.h"
#include "MenuItemToggler.h"
#include "MusicDownloadManager.h"
#include "SFXBrowser.h"
#include "SetupAudioTriggerPopup.h"
#include "SongSelectNode.h"
#include "axmol/2d/Menu.h"
#include "axmol/2d/Sprite.h"
#include "axmol/audio/AudioDecoder.h"
#include "axmol/audio/AudioDecoderManager.h"

using namespace ax;
using namespace trigpopup;

float gdPitchForIdx(int i);   // FMODAudioEngine::pitchForIdx (PlayLayer.cpp)

namespace
{
	LevelEditorLayer* editorLayer() { return dynamic_cast<LevelEditorLayer*>(PlayLayer::getInstance()); }

	// FMODAudioEngine::lengthForSound / getMusicLengthMS: the sound's length in ms, 0 when it cannot be read
	int soundLengthMS(const std::string& path)
	{
		if (path.empty()) return 0;
		AudioDecoder* dec = AudioDecoderManager::createDecoder(path);
		if (!dec) return 0;
		int ms = 0;
		if (dec->open(path) && dec->getSampleRate() > 0) ms = (int)((uint64_t)dec->getTotalFrames() * 1000 / dec->getSampleRate());
		AudioDecoderManager::destroyDecoder(dec);
		return ms;
	}

	// FMODAudioEngine::stopAllEffects (0x62520): the trigger sounds and playEffect's
	void stopAllEffects()
	{
		if (auto* ed = editorLayer()) ed->_fa.stopAllEffects();
		GameToolbox::stopAllEffects();
	}

	// FMODAudioEngine's music 0 (the editor's own): isMusicPlaying(0)
	bool musicPlaying()
	{
		auto* ed = editorLayer();
		return ed && ed->_fa.isMusicPlaying(0);
	}
	// m_backgroundMusicChannel stopped and the music volume / volumeMod / pitch maps cleared (stopAllMusic(true)'s body)
	void stopMusic()
	{
		if (auto* ed = editorLayer()) ed->_fa.stopAllMusic(true);
	}

	// 0x5f25c0
	class SetupSongTriggerPopup : public SetupAudioTriggerPopup
	{
	public:
		bool init(EdObj* obj, const std::vector<EdObj*>& objs)
		{
			if (!initTrigger(obj, objs, 440.0f, 300.0f, 1, 0.f)) return false;
			const Vec2 c = centre();
			begin();
			addTitle("Song Trigger");
			addHelpButton("Help", "Lets you start a specified <cg>song</c>.\nA single track can be active in each <cy>Channel</c> at a time.\n<cl>Start, End, FadeIn, and FadeOut</c> are in milliseconds.\n<cp>Prep</c> is used to ensure exact sync to a specified time as there may be some delay loading it normally. Use this option on a trigger to prepare the song before you want it to start, and then use <cr>Load Prep</c> when you want it to start. Note that only one Prep can be active at a time per channel.", 1.0f);
			addCloseButton("OK");
			createMultiTriggerItemsDefaultHorizontal();
			createToggleValueControl(0x18f, "Prep", c + Vec2(_width * 0.5f - 130.f, _height * 0.5f - 20.f), false, 0, 0, 1.0f);
			createToggleValueControl(400, "Load\nPrep", c + Vec2(_width * 0.5f - 60.f, _height * 0.5f - 20.f), false, 0, 2, 1.0f);
			_selectNode = SongSelectNode::create((int)getValue(0x188), true, nullptr, 1, Vec2(c.x, c.y + 55.f), _mainLayer, _buttonMenu, true);
			_mainLayer->addChild(_selectNode, 5);
			_selectNode->_songWidget->_playbackDelegate = [this](int songID) { onPlayback(songID); };
			updateLength();
			auto& g1 = groupItems(1);
			g1.insert(g1.end(), _selectNode->_selectSongObjects.begin(), _selectNode->_selectSongObjects.end());
			g1.insert(g1.end(), _selectNode->_changeSongObjects.begin(), _selectNode->_changeSongObjects.end());
			const Vec2 b(c.x, c.y + 10.f);
			vc(0x196, "Volume:", b + Vec2(-91.f, -39.f), 0.65f, false, 1, 6, false, 0.f, 2.f, 0, 0, 1, 2, false);
			vc(0x194, "Speed:", b + Vec2(91.f, -39.f), 0.65f, false, 2, 6, false, -12.f, 12.f, 0, 0, 1, 2, false);
			_limitValues[0x194] = true;
			_limitValues[0x196] = true;
			createToggleValueControl(0x19d, "Loop", b + Vec2(38.f, -93.f), false, 0, 0, 1.0f);
			createToggleValueControl(0x253, "Dont\nReset", b + Vec2(118.f, -93.f), false, 0, 0, 1.0f);
			vc(0x1b0, "Channel:", b + Vec2(-108.f, -93.f), 0.65f, true, 3, 10, true, 0.f, 4.f, 0, 2, 0, 2, false);
			_limitValues[0x1b0] = true;
			addTimeControls(-25.f);
			for (int tag = 0; tag < 2; tag++)
			{
				auto* s = Sprite::createWithSpriteFrameName("GJ_pauseEditorBtn_001.png");
				s->setScale(0.6f);
				auto* item = MenuItemSpriteExtra::create(s, [this](Node* n) { onSavePlaybackPos(n->getTag()); });
				fitItemToScaledSprite(item);
				item->setTag(tag);
				_buttonMenu->addChild(item);
				item->setPosition(_buttonMenu->convertToNodeSpace(c + Vec2(-185.f, tag == 0 ? -25.f : -64.f)));
				pageItems(1).push_back(item);
			}
			updateSongTimeSlider();
			createPageButtons(_width * 0.5f + 15.f);
			if (getValue(400) == 0.f) goToPage((int)getValue(0x1ab), false);
			else
			{
				goToPage(0, true);
				toggleGroup(2, true);
			}
			end();
			return true;
		}

		// 0x5f3950
		void onValueChanged(int tag, float value) override
		{
			SetupAudioTriggerPopup::onValueChanged(tag, value);
			if (tag == 400)
			{
				stopMusic();
				goToPage(0, value != 0.f);
				toggleGroup(2, true);
				if (value != 0.f) clearValue(0x18f);
			}
			else if (tag == 0x194)
				updateLength();
		}

		// 0x5f3aa0
		void onPageChanged() override
		{
			updateValue(0x1ab, (float)currentPage());
			if (!_selectNode) return;
			if (pagesHidden() || currentPage() >= 2) toggleGroup(1, false);
			else
			{
				toggleGroup(1, true);
				_selectNode->updateWidgetVisibility();
			}
		}

		// 0x5f3b20
		void onClose() override
		{
			if (musicPlaying()) stopMusic();
			if (auto* ed = editorLayer()) ed->_updateTriggersFlag = true;
			if (_selectNode->_changed) updateValue(0x188, (float)_selectNode->_songID);
			SetupAudioTriggerPopup::onClose();
		}

	private:
		// 0x5f3120: the song widget's m_lengthMod = the speed's pitch, then updateSongInfo (its BPM at that speed)
		void updateLength()
		{
			CustomSongWidget* w = _selectNode->_songWidget;
			if (!w) return;
			w->_lengthMod = gdPitchForIdx((int)getValue(0x194));
			w->updateSongInfo();
		}

		// 0x5f31b0: the song's length caps the Start / End sliders
		void updateSongTimeSlider()
		{
			if (_selectNode->_songID <= 0) return;
			const int len = soundLengthMS(MusicDownloadManager::getInstance()->existingSongPath(_selectNode->_songID));
			if (!len) return;
			setMaxValue(0x198, (float)len);
			setMaxValue(0x19a, (float)len);
			updateSlider(0x198);
			updateSlider(0x19a);
		}

		// 0x5f3390 (SongPlaybackDelegate): music 0 stops, else plays the song as the trigger is set
		void onPlayback(int songID)
		{
			if (musicPlaying()) stopMusic();
			else if (auto* ed = editorLayer())
			{
				const int start = (int)getValue(0x198), end = (int)getValue(0x19a), fadeIn = (int)getValue(0x199), fadeOut = (int)getValue(0x19b);
				const bool loop = getValue(0x19d) != 0.f;
				const float volume = getValue(0x196);
				const int speed = (int)getValue(0x194);
				GDAudio& fa = ed->_fa;
				fa.loadMusic(MusicDownloadManager::getInstance()->pathForSong(songID), gdPitchForIdx(speed), volume, loop, 0, false);
				fa.setMusicTimeMS(start, 0);
				fa.startMusic(start, end, fadeIn, fadeOut, loop, 0, false);
			}
			MusicDownloadManager::getInstance()->songStateChanged();
		}

		// 0x5f37b0: the music's position, else the trigger's time in the level, into Start (tag 0) or End (tag 1)
		void onSavePlaybackPos(int tag)
		{
			int t = 0;
			auto* ed = editorLayer();
			if (musicPlaying()) t = std::max(ed->editorMusicTimeMS(), 0);
			else if (ed && _gameObject)
				t = std::max((int)(ed->editorTimeForPos(_gameObject->getPosition(), 0, 0, false, false, false, 0) * 1000.f), 0);
			if (tag == 0) updateValue(0x198, (float)t);
			else if (tag == 1) updateValue(0x19a, (float)t);
		}

		SongSelectNode* _selectNode = nullptr;   // +0x400 m_songSelectNode
	};

	// 0x5dbc60: the SFX trigger's reverb preset (502) and its Enable (503); FMOD has one global reverb channel
	class SetupReverbPopup : public Popup
	{
	public:
		bool init(EdObj* obj, const std::vector<EdObj*>& objs)
		{
			if (!initTrigger(obj, objs, 320.0f, 140.0f, 2, 0.f)) return false;
			begin();
			addTitle("Edit Global Reverb");
			addCloseButton("OK");
			addHelpButton("Help", "Lets you change the <cg>Reverb</c> settings.\nThe sound engine has one global reverb channel. This means that two sounds with different reverb settings cannot be played simultaneously.", 1.0f);
			const Vec2 c = centre();
			createToggleValueControl(503, "Enable", c + Vec2(_width * 0.5f - 78.f, 24.f - _height * 0.5f), false, 0, 0, 1.0f);
			_label = Label::createWithBMFont(GameToolbox::getTextureString("goldFont.fnt"), "Reverb");
			_mainLayer->addChild(_label, 1);
			_label->setPosition(c + Vec2(0.f, 5.f));
			for (int tag = 1; tag >= 0; tag--)
			{
				auto* s = Sprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
				if (tag == 1) s->setFlippedX(true);
				s->setScale(0.8f);
				auto* item = MenuItemSpriteExtra::create(s, [this](Node* n) { onReverb(n->getTag()); });
				fitItemToScaledSprite(item);
				_buttonMenu->addChild(item);
				item->setPosition(_buttonMenu->convertToNodeSpace(_label->getPosition() + Vec2(tag == 1 ? 100.f : -100.f, 0.f)));
				item->setSizeMult(1.4f);
				item->setTag(tag);
			}
			updateReverbLabel();
			auto* s = Sprite::createWithSpriteFrameName("GJ_playMusicBtn_001.png");
			s->setScale(0.9f);
			auto* play = MenuItemSpriteExtra::create(s, [this](Node*) { onPlay(); });
			fitItemToScaledSprite(play);
			_buttonMenu->addChild(play);
			play->setPosition(_buttonMenu->convertToNodeSpace(c + Vec2(_width * 0.5f - 24.f, _height * 0.5f - 24.f)));
			end();
			return true;
		}

		// 0x5dc530
		void onClose() override
		{
			stopAllEffects();
			Popup::onClose();
		}

	private:
		// 0x5dc240: the trigger plays with its preset made the global one (the reverb DSP itself is not modelled)
		void onPlay()
		{
			stopAllEffects();
			if (!_gameObject) return;
			auto* ed = editorLayer();
			if (!ed) return;
			ed->_fa.updateReverb(_gameObject->gd->f<int>(0x7c8), false);
			ed->refreshObjectNodes(_gameObject);
			if (auto* t = dynamic_cast<EffectGameObject*>(_gameObject->main())) ed->playSFXTrigger(t, PlayLayer::audioKeys(t));
		}

		// 0x5dc340: tag 1 the next preset, else the previous, within 0..22
		void onReverb(int tag)
		{
			const int v = (int)getValue(502) + (tag == 1 ? 1 : -1);
			updateValue(502, (float)std::max(0, std::min(v, 22)));
			updateReverbLabel();
		}

		// 0x5dc3c0
		void updateReverbLabel()
		{
			_label->setString(GDAudio::reverbToString((int)getValue(502)));
			GameToolbox::limitLabelWidth(_label, 150.f, 0.8f, 0.f);
		}

		Label* _label = nullptr;   // +0x3e8
	};

	// 0x5dc700
	class SetupSFXPopup : public SetupAudioTriggerPopup, public CustomSFXDelegate, public SFXBrowserDelegate
	{
	public:
		bool init(EdObj* obj, const std::vector<EdObj*>& objs, int mode)
		{
			if (!initTrigger(obj, objs, 380.0f, 280.0f, 1, 0.f)) return false;
			_mode = mode;
			const bool edit = (mode & 1) != 0;
			const Vec2 c = centre();
			begin();
			addTitle("SFX Trigger");
			addCloseButton("OK");
			addHelpButton("Help", "Lets you start a specified <cg>sound effect</c> (browser top right).\n<cy>Unique ID</c> is used to refer to a specific sound effect in the level while <cl>SFXGroup</c> refers to multiple.\n<cp>Start, End, FadeIn, and FadeOut</c> are in milliseconds.\n<cr>Ignore Volume Test</c> does not ignore sound effects regardless of whether any volume setting is 0.\nPage 4 lets you change the volume depending on proximity.", 1.0f);
			if (!edit) createMultiTriggerItemsDefault();
			const Vec2 b(c.x, c.y + 10.f);
			vc(0x194, "Speed:", b + Vec2(-91.f, -0.f), 0.65f, false, 2, 6, false, -12.f, 12.f, 0, 0, 1, 2, false);
			vc(0x195, "Pitch:", b + Vec2(91.f, -0.f), 0.65f, false, 2, 6, false, -12.f, 12.f, 0, 0, 1, 2, false);
			vc(0x196, "Volume:", b + Vec2(-91.f, -39.f), 0.65f, false, 1, 6, false, 0.f, 2.f, 0, 0, 1, 2, false);
			_limitValues[0x194] = true;
			_limitValues[0x195] = true;
			_limitValues[0x196] = true;
			createToggleValueControl(0x197, "Reverb", b + Vec2(21.f, -39.f), false, 0, 0, 1.0f);
			createToggleValueControl(0x19c, "FFT", b + Vec2(127.f, -39.f), false, 0, 0, 1.0f);
			Vec2 minPos;
			if (!edit)
			{
				createToggleValueControl(0x19d, "Loop", b + Vec2(21.f, -78.f), false, 0, 0, 1.0f);
				createToggleValueControl(0x1b1, "Pre\nload", b + Vec2(127.f, -78.f), false, 0, 0, 1.0f);
				createPlusButton(2, b + Vec2(94.f, -39.f), 0.6f, "GJ_plus3Btn_001.png", 0, 0);
				addTimeControls(10.f);
				minPos = c + Vec2(-50.f, -40.f);
			}
			else
			{
				addTimeControls(10.f);
				minPos = b + Vec2(-91.f, -78.f);
			}
			vc(0x1b2, "MinInterval:", minPos, 0.65f, false, 1, 6, false, 0.f, 1.f, edit ? 0 : 2, 0, edit ? 1 : 0, 2, false);
			if (!edit)
			{
				vc(0x1a0, "Unique ID:", c + Vec2(-50.f, 60.f), 0.65f, true, 3, 10, true, 0.f, 100.f, 2, 0, 0, 2, false);
				createToggleValueControl(0x19f, "IsUnique", c + Vec2(50.f, 60.f), false, 2, 0, 1.0f);
				vc(0x1c7, "SFXGroup:", c + Vec2(-50.f, 0.f), 0.65f, true, 2, 6, true, 0.f, 1000.f, 2, 0, 0, 2, false);
				createToggleValueControl(0x1a4, "Override", c + Vec2(50.f, 10.f), false, 2, 0, 1.0f);
				createToggleValueControl(0x1e9, "Ignore\nVolume\nTest", c + Vec2(50.f, -40.f), false, 2, 0, 1.0f);
				createPlusButton(0, c + Vec2(10.f, 83.f), 0.8f, "", 2, 0);
				createPlusButton(1, c + Vec2(10.f, 23.f), 0.8f, "", 2, 0);
				addProxVolControls(3);
				vc(0x254, "Speed +-", b + Vec2(-91.f, -0.f), 0.65f, false, 2, 6, false, 0.f, 12.f, 4, 0, 1, 2, false);
				vc(0x255, "Pitch +-", b + Vec2(91.f, -0.f), 0.65f, false, 2, 6, false, 0.f, 12.f, 4, 0, 1, 2, false);
				vc(0x256, "Volume +-", b + Vec2(-91.f, -39.f), 0.65f, false, 1, 6, false, 0.f, 1.f, 4, 0, 1, 2, false);
				_limitValues[0x254] = true;
				_limitValues[0x255] = true;
				_limitValues[0x256] = true;
				createToggleValueControl(0x257, "Pitch\nSteps", b + Vec2(21.f, -39.f), false, 4, 0, 1.0f);
			}
			auto* s = Sprite::createWithSpriteFrameName("GJ_menuBtn_001.png");
			s->setScale(0.55f);
			auto* browse = MenuItemSpriteExtra::create(s, [this](Node*) { onBrowseSFX(); });
			fitItemToScaledSprite(browse);
			_buttonMenu->addChild(browse);
			browse->setPosition(_buttonMenu->convertToNodeSpace(c + Vec2(_width * 0.5f - 22.f, _height * 0.5f - 22.f)));
			_sfxID = (int)getValue(0x188);
			createSFXWidget();
			createPageButtons(_width * 0.5f + 15.f);
			goToPage((int)getValue(0x1ab), false);
			end();
			return true;
		}

		// 0x5de520
		void onValueChanged(int tag, float value) override
		{
			SetupAudioTriggerPopup::onValueChanged(tag, value);
			if (tag == 0x188)
			{
				_sfxID = (int)value;
				createSFXWidget();
			}
			else if (tag == 0x259)
				createSFXWidget();
			else if (tag == 0x194)
				updateLength();
		}

		// 0x5de640: 0 the next free Unique ID, 1 the next free SFX group, 2 SetupReverbPopup
		void onPlusButton(int tag) override
		{
			if (tag == 2)
			{
				run(new SetupReverbPopup(), _gameObject, _gameObjects);
				return;
			}
			auto* ed = editorLayer();
			if (!ed) return;
			if (tag == 0) updateValue(0x1a0, (float)nextFreeUniqueID(ed));
			else if (tag == 1) updateValue(0x1c7, (float)nextFreeSFXGroup(ed));
		}

		// 0x5dd970
		void onPageChanged() override
		{
			updateValue(0x1ab, (float)currentPage());
			if (_widget) _widget->setVisible(currentPage() < 2 || currentPage() == 4);
		}

		// 0x5dd9e0: stopAllEffects, then each object's sound length (+0x7d0, seconds) from its sound, Start / End and Speed
		void onClose() override
		{
			stopAllEffects();
			auto* mdm = MusicDownloadManager::getInstance();
			for (EdObj* o : targets())
			{
				auto& g = *o->gd;
				const int id = g.f<int>(0x760);
				std::string path = mdm->existingSFXPath(id);
				if (path.empty()) path = mdm->pathForSFX(id);
				const int len = soundLengthMS(path);
				const int start = g.f<int>(0x778);
				int end = g.f<int>(0x780);
				if (end == 0 || end < start) end = len;
				float pitch = 1.f;
				if (g.f<int>(0x76c)) pitch = gdPitchForIdx(g.f<int>(0x76c));
				g.f<float>(0x7d0) = (float)(int)((float)(end - start) / pitch) / 1000.f;
			}
			SetupAudioTriggerPopup::onClose();
		}

		// CustomSFXDelegate
		int getActiveSFXID() override { return _sfxID; }                          // 0x5de420
		int getActiveCustomSFXID() override { return (int)getValue(0x259); }      // 0x5de430
		// 0x5de460: the widget's play button plays the trigger as it is set (GameManager::playSFXTrigger), with its
		// reverb preset made the global one when Enable (503) is on
		bool overridePlaySFX(SFXInfoObject*) override
		{
			if (!_gameObject) return true;
			auto* ed = editorLayer();
			if (!ed) return true;
			if (_gameObject->gd->f<bool>(0x7cc)) ed->_fa.updateReverb(_gameObject->gd->f<int>(0x7c8), false);
			ed->refreshObjectNodes(_gameObject);
			if (auto* t = dynamic_cast<EffectGameObject*>(_gameObject->main())) ed->playSFXTrigger(t, PlayLayer::audioKeys(t));
			return true;
		}

		// SFXBrowserDelegate 0x5dea90
		void sfxBrowserClosed(SFXBrowser* browser) override
		{
			updateValue(0x259, (float)browser->_field400);
			updateValue(0x188, (float)browser->_field440);
		}

	private:
		// 0x5dde10
		void createSFXWidget()
		{
			if (_widget)
			{
				_widget->removeFromParent();
				_widget = nullptr;
			}
			if (_sfxID <= 0) return;
			auto* mdm = MusicDownloadManager::getInstance();
			auto* info = const_cast<SFXInfo*>(mdm->getSFXObject(_sfxID));
			_length = 0;
			// (key 601 > 0: GD looks the custom SFX up by name first; custom SFX are not ported)
			if (!info || info->folder) return;
			_widget = CustomSFXWidget::create(info, this, false, false, false, false, false, false, false);
			_mainLayer->addChild(_widget, 2);
			const Vec2 c = centre();
			_widget->setPosition(Vec2(c.x, c.y + 70.f));
			_length = soundLengthMS(mdm->existingSFXPath(_sfxID));
			if (_length)
			{
				setMaxValue(0x198, (float)_length);
				setMaxValue(0x19a, (float)_length);
				updateSlider(0x198);
				updateSlider(0x19a);
			}
			updateLength();
			_widget->setVisible(currentPage() < 2);
		}

		// 0x5ddd80: the widget's length mod = the speed's pitch
		void updateLength()
		{
			if (!_widget) return;
			_widget->updateLengthMod(gdPitchForIdx((int)getValue(0x194)));
			_widget->updateSFXInfo();
		}

		// 0x5dea10
		void onBrowseSFX()
		{
			if (_widget)
			{
				_widget->removeFromParent();
				_widget = nullptr;
			}
			auto* browser = SFXBrowser::create(_sfxID, (int)getValue(0x259));
			browser->_delegate = this;
			browser->show();
		}

		// 0x3f91e0: the first of 1..1000 no SFX trigger (3602) with IsUnique uses as its Unique ID (else 1000)
		static int nextFreeUniqueID(LevelEditorLayer* ed)
		{
			std::set<int> used;
			for (EdObj* o : ed->objects())
			{
				auto& g = *o->gd;
				if (g.id() != 3602 || !g.f<bool>(0x78d)) continue;
				int v = g.f<int>(0x790);
				if (v <= 0) v = -o->uniqueID();
				if (v > 0) used.insert(v);
			}
			int v = 1;
			for (; v <= 1000; v++)
				if (!used.count(v)) return v;
			return 1000;
		}
		// 0x3f9450: the first of 1..1000 no SFX / Edit SFX trigger (3602, 3603) uses as its SFX group (else 1000)
		static int nextFreeSFXGroup(LevelEditorLayer* ed)
		{
			std::set<int> used;
			for (EdObj* o : ed->objects())
			{
				auto& g = *o->gd;
				if ((g.id() == 3602 || g.id() == 3603) && g.f<int>(0x7b8) > 0) used.insert(g.f<int>(0x7b8));
			}
			for (int v = 1; v <= 1000; v++)
				if (!used.count(v)) return v;
			return 1000;
		}

		int _sfxID = 0;                       // +0x400
		CustomSFXWidget* _widget = nullptr;   // +0x408
		int _length = 0;                      // +0x410 ms
		int _mode = 0;                        // +0x414
	};
}

// SetupSongTriggerPopup::create 0x5f2480
bool showSongTriggerPopup(EdObj* obj, const std::vector<EdObj*>& objs) { return run(new SetupSongTriggerPopup(), obj, objs); }

// SetupSFXPopup::create 0x5dc5a0
bool showSFXPopup(EdObj* obj, const std::vector<EdObj*>& objs, int mode)
{
	auto* p = new SetupSFXPopup();
	if (!p->init(obj, objs, mode))
	{
		delete p;
		return false;
	}
	p->autorelease();
	p->show();
	return true;
}
