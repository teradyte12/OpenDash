// GD 2.2091's SongSelectNode (create 0x167c40, init 0x167d80): the song picker of LevelSettingsLayer and SetupSongTriggerPopup
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "CustomSongDelegate.h"
#include "axmol/scene/Node.h"

namespace ax
{
	class Label;
	class Menu;
}
namespace gdobj { struct GDLevelSettings; }
class ButtonSprite;
class CustomSongWidget;
class MenuItemSpriteExtra;

class SongSelectNode : public ax::Node, public CustomSongDelegate
{
public:
	// selectType: 0 LevelSettingsLayer (Normal / Custom buttons), 1 a custom song only, 2 an official track only (both without the
	// mode buttons). The nodes go into `parent` and `menu`; noLabel drops the "Select Song:" title.
	static SongSelectNode* create(int songID, bool customSong, gdobj::GDLevelSettings* settings, int selectType, ax::Vec2 pos, ax::Node* parent,
								  ax::Menu* menu, bool noLabel);
	void updateWidgetVisibility();   // 0x168aa0
	OD_HOOKABLE void audioNext(ax::Object* sender);       // 0x1687e0
	OD_HOOKABLE void audioPrevious(ax::Object* sender);   // 0x168820
	OD_HOOKABLE void updateAudioLabel();                  // 0x1686f0
	ax::Label* _audioLabel = nullptr;                     // +0x160

	// CustomSongDelegate
	void songIDChanged(int id) override;                     // 0x168e20
	int getActiveSongID() override;                          // 0x168e30
	std::string getSongFileName() override;                  // 0x168e40
	gdobj::GDLevelSettings* getLevelSettings() override;     // 0x168f30

	int _songID = 0;                                // +0x158 m_selectedSongID
	bool _custom = false;                           // +0x15c m_isCustomSong
	bool _changed = false;                          // +0x15d m_songChanged
	std::vector<ax::Node*> _selectSongObjects;      // +0x168: title, box, song widget
	std::vector<ax::Node*> _normalSongObjects;      // +0x170: track label and arrows
	std::vector<ax::Node*> _changeSongObjects;      // +0x178: select / change buttons
	CustomSongWidget* _songWidget = nullptr;        // +0x1a0

private:
	bool init(int songID, bool customSong, gdobj::GDLevelSettings* settings, int selectType, ax::Vec2 pos, ax::Node* parent, ax::Menu* menu,
			  bool noLabel);
	void onSongMode(int songMode);    // 0x168880
	void onOpenCustomSong();          // 0x168b30
	void showCustomSongSelect();      // 0x168c00
	void customSongLayerClosed();     // 0x168df0
	MenuItemSpriteExtra* _normalButton = nullptr;      // +0x180
	MenuItemSpriteExtra* _customButton = nullptr;      // +0x188
	ButtonSprite* _normalSprite = nullptr;
	ButtonSprite* _customSprite = nullptr;
	MenuItemSpriteExtra* _selectButton = nullptr;      // +0x190
	MenuItemSpriteExtra* _changeButton = nullptr;      // +0x198
	gdobj::GDLevelSettings* _settings = nullptr;       // +0x1a8

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/SongSelectNode.inc>
#endif
};

// CustomSongLayer (0x163ca0, LevelSettingsLayer.cpp): `changed` = songIDChanged, `closed` = customSongLayerClosed
void showCustomSongLayer(int songID, std::function<void(int)> changed, std::function<void()> closed);
