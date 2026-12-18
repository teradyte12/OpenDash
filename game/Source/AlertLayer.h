#pragma once
#include "PopupLayer.h"

class MenuItemSpriteExtra;
#include "axmol/2d/Layer.h"

// GD ScrollingLayer (2.2091; create 0x838b0, getViewRect 0x83ad0, visit 0x83c80, ccTouchBegan / Moved / Ended
// 0x83cd0 / 0x83dc0 / 0x83ed0): a clear CCLayerColor clipped to the size x size rect around m_position, holding a
// black alpha 50 layer (z -2) and m_contentLayer (z -1), which a vertical drag moves between m_startOffset.y and
// m_startOffset.y + m_scrollFactor. (Its draw, a rect outline, is not ported.)
class ScrollingLayer : public ax::LayerColor {
public:
	OD_HOOKABLE static ScrollingLayer* create(ax::Size size, ax::Vec2 position, float factor);   // 0x838b0
	OD_HOOKABLE ax::Rect getViewRect();         // 0x83ad0
	void axVisit(ax::Renderer* renderer, const ax::Mat4& parentTransform, uint32_t parentFlags) override;

	ax::Vec2 m_position;
	ax::Size m_size;
	ax::Vec2 m_touchStartPosition;
	ax::Vec2 m_touchPosition;
	ax::Vec2 m_startOffset;
	float m_scrollFactor = 0.f;
	int m_touchID = -1;
	ax::Layer* m_contentLayer = nullptr;
	ax::Layer* m_parentLayer = nullptr;

private:
	bool _oldScissor = false;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/ScrollingLayer.inc>
#endif
};

// GD FLAlertLayer (init :41500): a square01_001 panel whose height follows the chatFont TextArea (min
// 140; 280 scrolling), goldFont title, one or two GJ_button_01 buttons 30 above the bottom; Escape presses button 1.
class AlertLayer : public PopupLayer {
public:
	bool init(std::string_view title, std::string_view desc, std::string_view btn1, std::string_view btn2, float width,
			  std::function<void(Node*)> btn1Callback, std::function<void(Node*)> btn2Callback, bool scroll, float height);

private:
	static AlertLayer* build(std::string_view title, std::string_view desc, std::string_view btn1, std::string_view btn2, float width,
							 std::function<void(Node*)> btn1Callback, std::function<void(Node*)> btn2Callback, bool scroll, float height);
	MenuItemSpriteExtra* _btn1 = nullptr;
	MenuItemSpriteExtra* _btn2 = nullptr;

public:
	bool _scroll = false;   // FLAlertLayer m_containsBorder (init 0x5a810: the scrolling text in a bordered box)
	ScrollingLayer* _scrollingLayer = nullptr;   // FLAlertLayer m_scrollingLayer (the scrolling variant's)
	MenuItemSpriteExtra* button1() const { return _btn1; }   // (FLAlertLayer m_button1's item)
	MenuItemSpriteExtra* button2() const { return _btn2; }   // (FLAlertLayer m_button2)
	static AlertLayer* create(std::string_view title, std::string_view desc, std::string_view btn1, std::string_view btn2, float width, std::function<void(Node*)> btn1Callback, std::function<void(Node*)> btn2Callback);
	static AlertLayer* create(std::string_view title, std::string_view desc, std::string_view btn1, std::string_view btn2, std::function<void(Node*)> btn1Callback, std::function<void(Node*)> btn2Callback);
	static AlertLayer* create(std::string_view title, std::string_view desc, std::string_view btn1, float width, std::function<void(Node*)> btn1Callback);
	static AlertLayer* create(std::string_view title, std::string_view desc, std::string_view btn1, std::function<void(Node*)> btn1Callback);
	static AlertLayer* create(std::string_view title, std::string_view desc, float width);
	static AlertLayer* create(std::string_view title, std::string_view desc);
	// the scrolling variant (FLAlertLayer::create(..., scroll = true, height)): a 370 x 180 drag view
	static AlertLayer* createScrolling(std::string_view title, std::string_view desc, std::string_view btn1, std::string_view btn2,
									   float width, float height, std::function<void(Node*)> btn1Callback,
									   std::function<void(Node*)> btn2Callback);

	// FLAlertLayer::keyBackClicked (:40970): onBtn1 (onBtn2 only with m_reverseKeyBack, not ported)
	void onKeyBack() override;
	// (replace the button's whole action: the callback closes the alert itself)
	void setBtn1Callback(std::function<void(Node*)> btn1Callback);
	void setBtn2Callback(std::function<void(Node*)> btn2Callback);
	void close() override;   // once, however often it is asked

private:
	bool _closing = false;
};
