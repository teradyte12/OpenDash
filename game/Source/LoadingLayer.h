#pragma once
#include "axmol/2d/Layer.h"

namespace ax
{
	class Scene;
	class Sprite;
	class SpriteFrameCache;
	class TextureCache;
}

// GD LoadingLayer: the boot screen that loads the sheets, fonts and selected icons behind a progress slider
class LoadingLayer : public ax::Layer {
private:
	// The selected icon of every type (GameManager::loadIcon); every other icon sheet is loaded on
	// demand by SimplePlayer / PlayerObject / GJRobotSprite, as GD does.
	void loadIcons();
	static constexpr int kBootIconSheets = 9;   // IconType 0..8
	ax::Sprite* _sliderBar = nullptr;           // m_sliderBar
	float _sliderGrooveXPos = 0.f;              // m_sliderGrooveXPos: the bar's full width
	float _sliderGrooveHeight = 0.f;            // m_sliderGrooveHeight
public:
	const char* getSplash();                    // GD getLoadingString
	static ax::Scene* scene(bool refresh);           // 0x468f70
	static LoadingLayer* create(bool refresh);
	~LoadingLayer() override;
	OD_HOOKABLE bool init(bool refresh);            // 0x469080
	bool m_fromRefresh = false;                     // m_fromRefresh: a reload (GameManager::reloadAllStep5), not the boot
	OD_HOOKABLE void loadAssets();   // 0x469940: one load step per call
	void assetLoaded(ax::Object*);   // after the last step
	void updateProgress(int progress);          // percent, 0..100
	int m_loadStep = 0;                         // m_loadStep: the next load step (0..14)

	ax::SpriteFrameCache* _sprFrameCache = nullptr;
	ax::TextureCache* _textureCache = nullptr;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/LoadingLayer.inc>
#endif
};
