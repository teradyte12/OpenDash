#pragma once

#include <vector>

#include "PopupLayer.h"

class GDTextInput;
class LevelSearchLayer;
class MenuItemSpriteExtra;

namespace ax
{
	class Label;
	class Menu;
}

// GD MoreSearchLayer ("Advanced Options", init :244307-244830): the filter toggles and
// the song filter (official track picker / custom song id).
class MoreSearchLayer : public PopupLayer
{
public:
	static MoreSearchLayer* create();
	// MoreSearchLayer::init (2.2081 0x312bd0, virtual in GD): FLAlertLayer's init, then the popup's children (initLayer)
	OD_HOOKABLE bool init() override;
	void close() override;

private:
	bool initLayer();
	void addToggle(const char* text, const char* key, ax::Vec2 world);
	void onSongFilter(bool fromButton);
	void onSongMode(int tag);
	void toggleSongNodes(bool custom, bool hidden);
public:   // public as in GD
	// onSongFilter (0x43ef40): toggles the song filter when sent by its button (init sends nullptr)
	OD_HOOKABLE void onSongFilter(ax::Object* sender);
	// onSongMode (0x43fd50): the sender's tag picks the mode (1 normal, 2 custom)
	OD_HOOKABLE void onSongMode(ax::Object* sender);
	void updateAudioLabel();
	OD_HOOKABLE void selectSong(int song);   // 0x43fbf0
	OD_HOOKABLE void audioNext(ax::Object* sender);       // 0x43f970
	OD_HOOKABLE void audioPrevious(ax::Object* sender);   // 0x43fab0
private:

	ax::Label* _songLabel = nullptr;
	GDTextInput* _songInput = nullptr;
	MenuItemSpriteExtra* _normalBtn = nullptr;
	MenuItemSpriteExtra* _customBtn = nullptr;
	std::vector<ax::Node*> _selectNodes;   // +524
	std::vector<ax::Node*> _officialNodes; // +528
	std::vector<ax::Node*> _customNodes;   // +532


#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/MoreSearchLayer.inc>
#endif
};

// GD DemonFilterSelectLayer (init :240989-241131): Any / Easy / Medium / Hard / Insane / Extreme.
class DemonFilterSelectLayer : public PopupLayer
{
public:
	// create(delegate) sets the delegate, then init (GD's virtual init, 2.2081 0x317950) builds the popup
	static DemonFilterSelectLayer* create(LevelSearchLayer* delegate);
	OD_HOOKABLE bool init() override;
	void close() override;
	// selectRating (0x441230), public as in GD
	OD_HOOKABLE void selectRating(ax::Object* sender);

private:
	bool initLayer();

	LevelSearchLayer* _delegate = nullptr;
	std::vector<MenuItemSpriteExtra*> _items;
	int _selected = 0;


#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/DemonFilterSelectLayer.inc>
#endif
};
