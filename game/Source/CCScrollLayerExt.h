#pragma once
// GD's scrolling list base (2.2091). The GD list stack (CCScrollLayerExt, TableView, BoomListView, CustomListView) is
// built into the Geode runtime only: it uses cocos2d 2.2's CCArray and touch dispatcher, which exist in Geode
// translation units. OpenDash's own screens use ax::ui lists.
#ifndef OD_GEODE
#    error "CCScrollLayerExt.h is for Geode translation units"
#endif
#include "axmol/2d/Layer.h"

class CCScrollLayerExt;

// GD CCScrollLayerExtDelegate: what a CCScrollLayerExt tells its m_delegate
class CCScrollLayerExtDelegate
{
public:
	virtual void scrllViewWillBeginDecelerating(CCScrollLayerExt* layer) {}
	virtual void scrollViewDidEndDecelerating(CCScrollLayerExt* layer) {}
	virtual void scrollViewTouchMoving(CCScrollLayerExt* layer) {}
	virtual void scrollViewDidEndMoving(CCScrollLayerExt* layer) {}
	virtual void scrollViewTouchBegin(CCScrollLayerExt* layer) {}
	virtual void scrollViewTouchEnd(CCScrollLayerExt* layer) {}

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/CCScrollLayerExtDelegate.inc>
#endif
};

// GD CCContentLayer: the layer a CCScrollLayerExt moves; moving it shows / hides the TableViewCells on it
class CCContentLayer : public ax::LayerColor
{
public:
	CCContentLayer() = default;
	static CCContentLayer* create(ax::Color32 const& color, float width, float height);

	// GD overrides the point version (cocos2d 2.2's only virtual one): every move goes through it, so a subclass
	// overriding setPosition(CCPoint const&) sees them all (Axmol's point version calls the float one: inside a
	// point version the float one only stores the position)
	void setPosition(ax::Vec2 const& position) override;   // 0x46c80
	void setPosition(float x, float y) override;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/CCContentLayer.inc>
#endif
};

// GD CCScrollLayerExt (constructor 0x4a880): a clipped layer whose m_contentLayer is dragged vertically between
// getMinY and getMaxY, peeking m_peekLimitTop / m_peekLimitBottom past them while a touch holds it
class CCScrollLayerExt : public ax::Layer, public cocos2d::CCTouchClipper
{
public:
	CCScrollLayerExt(ax::Rect rect);
	~CCScrollLayerExt() override;

	void axVisit(ax::Renderer* renderer, const ax::Mat4& parentTransform, uint32_t parentFlags) override;
	void visit() override { ax::Layer::visit(); }
	bool ccTouchBegan(ax::PointerEvent* touch, ax::Event* event) override;
	void ccTouchMoved(ax::PointerEvent* touch, ax::Event* event) override;
	void ccTouchEnded(ax::PointerEvent* touch, ax::Event* event) override;
	void ccTouchCancelled(ax::PointerEvent* touch, ax::Event* event) override;
	void registerWithTouchDispatcher() override;
	virtual void preVisitWithClippingRect(ax::Rect rect);
	virtual void postVisit();
	bool touchInsideClip(ax::Vec2 const& point) override;

	void constraintContent();
	void doConstraintContent(bool instant);
	float getMaxY();
	float getMinY();
	void moveToTop();
	void moveToTopWithOffset(float offset);
	ax::Rect scissorRect();
	void scrollingEnd();
	void scrollLayer(float offset);
	void setContentLayerSize(ax::Size size);
	void setContentOffset(ax::Vec2 offset, bool animate);
	void updateIndicators(float dt);
	void updateScrollDecay(float dt);

	ax::PointerEvent* m_touch = nullptr;
	ax::Vec2 m_touchPosition;
	ax::Vec2 m_touchStartPosition;
	cocos2d::cc_timeval m_timeValue{};
	bool m_touchDown = false;
	bool m_notAtEndOfScroll = false;
	ax::LayerColor* m_verticalScrollbar = nullptr;
	ax::LayerColor* m_horizontalScrollbar = nullptr;
	CCScrollLayerExtDelegate* m_delegate = nullptr;
	CCContentLayer* m_contentLayer = nullptr;
	bool m_cutContent = false;
	bool m_vScrollbarVisible = false;
	bool m_hScrollbarVisible = false;
	bool m_disableHorizontal = false;
	bool m_disableVertical = false;
	bool m_disableMovement = false;
	float m_scrollLimitTop = 0.f;
	float m_scrollLimitBottom = 0.f;
	float m_peekLimitTop = 0.f;
	float m_peekLimitBottom = 0.f;
	float m_scrollDecay = 0.f;
	bool m_scrolling = false;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/CCScrollLayerExt.inc>
#endif
};
