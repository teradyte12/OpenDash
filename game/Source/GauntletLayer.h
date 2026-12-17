#pragma once

#include <memory>
#include <string>
#include <vector>

#include "axmol/2d/Layer.h"
#include "GDArrayRef.h"

class GJGameLevel;
class GauntletLevelButton;
class LoadingCircle;
class MenuItemSpriteExtra;
class TextArea;

namespace ax
{
	class Scene;
}

// GauntletLayer (2.209 init 0x2f8570): the 5 levels of one gauntlet on a zig-zag path. GD keeps "unlocked" on the saved level
// (GJGameLevel +0x2ca); here it is "gl_unlock_<levelID>" in the save. The reward chest is GauntletNode::onClaimReward.
class GauntletLayer : public ax::Layer
{
public:
	static ax::Scene* scene(int gauntletID);
	static GauntletLayer* create(int gauntletID);

	OD_HOOKABLE bool init(int gauntletID);   // GauntletLayer::init (2.2091 0x2faeb0)
	~GauntletLayer() override;
	// getGJLevels21 "gauntlet=<id>" results (GameLevelManager::getGauntletLevels, key "gauntlet_<id>")
	void loadLevelsFinished(const std::vector<GJGameLevel*>& levels);
	void loadLevelsFailed();
	// GauntletLayer::setupGauntlet (2.2091 0x2fbb10): `levels` is GD's CCArray of the 5 GJGameLevels (Geode builds;
	// OpenDash's own calls go through setupGauntlet(vector), which builds it there)
	OD_HOOKABLE void setupGauntlet(ax::Object* levels);
	// GauntletLayer::loadLevelsFinished (2.2091 0x2fb6a0, LevelManagerDelegate's three-argument form): `levels` is GD's
	// CCArray; only the layer's own key "gauntlet_<id>" hides the loading circle and sets the gauntlet up
	OD_HOOKABLE void loadLevelsFinishedGD(ax::Object* levels, const char* key, int type);

private:
	void setupGauntlet(const std::vector<GJGameLevel*>& levels);
	void setupGauntletLevels(const std::vector<GJGameLevel*>& levels);
	// GauntletLayer::unlockActiveItem: the pending level's lock opens (reveal, flash, bounce, flag)
	void unlockActiveItem();
	void onLevel(GJGameLevel* level);
	void onBack();

	int _gauntletID = 0;
	LoadingCircle* _loading = nullptr;
	TextArea* _error = nullptr;
	std::vector<GJGameLevel*> _levels;            // GauntletLayer +0x1a0 (the 5 levels)
	MenuItemSpriteExtra* _pendingItem = nullptr;  // +0x1c8: the level waiting for its unlock animation
	std::vector<ax::Node*> _pendingNodes;         // +0x1d0: its info nodes, hidden until the unlock
	std::shared_ptr<bool> _alive = std::make_shared<bool>(true);

	GDArrayRef _gdLevels;   // the GD API's m_levels: _levels + what mods add

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/GauntletLayer.inc>
#endif
};
