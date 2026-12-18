#include "AlertLayer.h"

#include "ButtonSprite.h"
#include "EmoteSprite.h"
#include "GDMenu.h"
#include "MenuItemSpriteExtra.h"
#include "MenuItemToggler.h"
#include "TextArea.h"
#include "axmol/2d/ClippingRectangleNode.h"
#include "axmol/2d/Label.h"
#include "axmol/base/Director.h"
#include "axmol/base/EventDispatcher.h"
#include "axmol/base/PointerEvent.h"
#include "axmol/base/PointerEventListener.h"
#include "axmol/ui/Scale9Sprite.h"
#include "axmol/renderer/Renderer.h"
#include "axmol/renderer/CallbackCommand.h"
#include "axmol/platform/RenderView.h"
#include "GameToolbox/getTextureString.h"

USING_NS_AX;

ScrollingLayer* ScrollingLayer::create(Size size, Vec2 position, float factor)
{
	auto ret = new (std::nothrow) ScrollingLayer();
	if (!ret || !ret->initWithColor(Color32(0, 0, 0, 0)))
	{
		delete ret;
		return nullptr;
	}
	ret->m_scrollFactor = factor;
	ret->m_position = position;
	ret->addChild(LayerColor::create(Color32(0, 0, 0, 50)), -2);
	ret->m_contentLayer = Layer::create();
	ret->addChild(ret->m_contentLayer, -1);
	ret->m_size = size;
	ret->autorelease();

	// ccTouchBegan / Moved / Ended: one touch at a time, begun inside the view rect while visible
	auto drag = PointerEventListener::create();
	drag->onPointerHitTest = [](PointerEvent*, const Camera*, Vec3*) { return true; };
	drag->onPointerDown = [ret](PointerEvent* e) {
		if (!ret->isVisible()) return false;
		const Vec2 p = e->getLocation();
		if (ret->m_touchID != -1 || !ret->getViewRect().containsPoint(p)) return false;
		ret->m_touchID = static_cast<int>(e->getPointerId());
		ret->m_touchStartPosition = p;
		ret->m_touchPosition = p;
		return true;
	};
	drag->onPointerMove = [ret](PointerEvent* e) {
		// only the touch it claimed (a mouse also sends moves with no button held)
		if (ret->m_touchID != static_cast<int>(e->getPointerId()) || !e->isCaptured()) return;
		const Vec2 p = e->getLocation();
		if (p.equals(ret->m_touchPosition)) return;
		Vec2 next = ret->m_contentLayer->getPosition() + Vec2(0.f, p.y - ret->m_touchPosition.y);
		const float lo = ret->m_startOffset.y;
		if (lo > next.y) next.y = lo;
		if (next.y > lo + ret->m_scrollFactor) next.y = lo + ret->m_scrollFactor;
		ret->m_contentLayer->setPosition(next);
		ret->m_touchPosition = p;
	};
	drag->onPointerUp = [ret](PointerEvent* e) {
		if (ret->m_touchID == static_cast<int>(e->getPointerId())) ret->m_touchID = -1;
	};
	drag->onPointerCancel = drag->onPointerUp;
	ret->_eventDispatcher->addEventListenerWithSceneGraphPriority(drag, ret);
	return ret;
}

Rect ScrollingLayer::getViewRect()
{
	const Vec2 world = convertToWorldSpace(Vec2(0.f, 0.f));
	const float sx = m_parentLayer ? m_parentLayer->getScaleX() : 1.f;
	const float sy = m_parentLayer ? m_parentLayer->getScaleY() : 1.f;
	return Rect(sx * m_position.x + world.x - m_size.width * 0.5f * sx, sy * m_position.y + world.y - m_size.height * 0.5f * sy,
				m_size.width * sx, m_size.height * sy);
}

// visit: the children drawn with the scissor on the view rect
void ScrollingLayer::axVisit(Renderer* renderer, const Mat4& parentTransform, uint32_t parentFlags)
{
	auto before = renderer->nextCallbackCommand();
	before->init(_globalZOrder);
	before->func = [this] {
		auto r = _director->getRenderer();
		_oldScissor = r->getScissorTest();
		r->setScissorTest(true);
		const Rect view = getViewRect();
		_director->getRenderView()->setScissorInPoints(view.origin.x, view.origin.y, view.size.width, view.size.height);
	};
	renderer->addCommand(before);
	LayerColor::axVisit(renderer, parentTransform, parentFlags);
	auto after = renderer->nextCallbackCommand();
	after->init(_globalZOrder);
	after->func = [this] { _director->getRenderer()->setScissorTest(_oldScissor); };
	renderer->addCommand(after);
}

bool AlertLayer::init(std::string_view title, std::string_view desc, std::string_view btn1Str, std::string_view btn2Str, float width,
					  std::function<void(Node*)> btn1Callback, std::function<void(Node*)> btn2Callback, bool scroll, float height)
{
	if (!PopupLayer::init())
		return false;
	_scroll = scroll;

	const Size win = Director::getInstance()->getCanvasSize();
	const float W = win.width, H = win.height;
	float boxH;
	TextArea* text = nullptr;

	// both TextAreas: colours on, maxcomment emotes; the box follows GD's m_rectHeight, (lines - 1) * 20
	const int maxEmoji = EmoteConfig::limits().maxComment;
	if (!scroll)
	{
		// FLAlertLayer::init 0x5aa1e: chatFont, (width - 60) * 1.1 / text scale (1 here), line height 20; box = text + 120, at least 140
		text = TextArea::create(desc, "chatFont.fnt", 1.f, (width - 60.f) * 1.1f, {0.5f, 0.5f}, 20.f, false, maxEmoji);
		text->setGDTextAreaLayout(true);
		_mainLayer->addChild(text, 3);
		boxH = std::max(140.f, text->getContentSize().height + 120.f);
	}
	else
	{
		// 0x5aaed: the text (wrapped to (370 - 60) * 1.1 / 0.8, drawn at 0.8) in a 370 x 180 drag view; the box is 280 high
		// whatever height the caller gives
		(void)height;
		boxH = 280.f;
		text = TextArea::create(desc, "chatFont.fnt", 1.f, (370.f - 60.f) * 1.1f / 0.8f, {0.5f, 1.f}, 20.f, false, maxEmoji);
		text->setGDTextAreaLayout(true);
		text->setAnchorPoint({0.5f, 0.5f});
		text->setScale(0.8f);
		text->setPosition({W * 0.5f, H * 0.5f});
		const float half = text->getContentSize().height * 0.5f + 10.f;
		// 0x5ac64: ScrollingLayer::create(370 x 180, the centre, max(180 * 0.5 - 20, half * 1.2)) at z 10 in m_mainLayer
		_scrollingLayer = ScrollingLayer::create(Size(370.f, 180.f), Vec2(W * 0.5f, H * 0.5f),
												 (float)std::max(180.0 * 0.5 - 20.0, (double)(half * 1.2f)));
		_mainLayer->addChild(_scrollingLayer, 10);
		_scrollingLayer->m_parentLayer = _mainLayer;
		_scrollingLayer->m_contentLayer->addChild(text);
		_scrollingLayer->m_startOffset = Vec2(0.f, -half * 0.5f);
		_scrollingLayer->m_contentLayer->setPosition(_scrollingLayer->m_startOffset);
	}

	const float boxBottom = (H - boxH) * 0.5f;

	// panel: square01_001.png (94 x 94 cap rect) at the centre, z 1
	auto box = ui::Scale9Sprite::create(GameToolbox::getTextureString("square01_001.png"), Rect(0, 0, 94, 94));
	box->setContentSize({width, boxH});
	_mainLayer->addChild(box, 1);
	box->setPosition({W * 0.5f, H * 0.5f});

	auto titleLabel = Label::createWithBMFont(GameToolbox::getTextureString("goldFont.fnt"), title);
	titleLabel->setAnchorPoint({0.5f, 1.f});
	titleLabel->setPosition({W * 0.5f, boxBottom + boxH - 15.f});
	_mainLayer->addChild(titleLabel, 3);
	titleLabel->setScale(0.9f);

	if (!scroll)
	{
		text->setAnchorPoint({0.5f, 0.5f});
		text->setPosition({W * 0.5f, boxBottom + boxH * 0.5f + 5.f});
	}

	// buttons (:41697-41737; PC 2.2081 FLAlertLayer::init 0x52533): ButtonSprite::create(caption, 90, 0, 1, false,
	// goldFont, GJ_button_01, 0) - the label shrinks to 90 wide; padding min((width - widths) / 2, 15), 30 above the bottom
	auto button = [](std::string_view caption) {
		return ButtonSprite::create(caption, 90, 0, 1.f, false, GameToolbox::getTextureString("goldFont.fnt"),
									GameToolbox::getTextureString("GJ_button_01.png"), 0.f);
	};
	auto menu = GDMenu::create();
	_mainLayer->addChild(menu, 2);
	_buttonMenu = menu;
	// FLAlertLayer::onBtn1 / onBtn2 (0x5b670): the delegate's FLAlert_Clicked, then the alert always leaves
	auto closing = [this](std::function<void(Node*)> cb) -> std::function<void(Node*)> {
		return [this, cb = std::move(cb)](Node* sender) {
			RefPtr<AlertLayer> keepAlive(this);
			if (cb) cb(sender);
			close();
		};
	};
	auto cb1 = closing(std::move(btn1Callback));
	_btn1 = MenuItemSpriteExtra::create(button(btn1Str), cb1);
	fitItemToScaledSprite(_btn1);
	menu->addChild(_btn1);
	float totalW = _btn1->getContentSize().width;
	if (!btn2Str.empty())
	{
		auto cb2 = closing(std::move(btn2Callback));
		_btn2 = MenuItemSpriteExtra::create(button(btn2Str), cb2);
		fitItemToScaledSprite(_btn2);
		menu->addChild(_btn2);
		totalW += _btn2->getContentSize().width;
		menu->alignItemsHorizontallyWithPadding(std::min((width - totalW) * 0.5f, 15.f));
	}
	menu->setPosition({W * 0.5f, boxBottom + 30.f});
	return true;
}

// the one construction path: new, init, autorelease (the plain and the scrolling alert differ only in init's last two arguments)
AlertLayer* AlertLayer::build(std::string_view title, std::string_view desc, std::string_view btn1, std::string_view btn2, float width,
							  std::function<void(Node*)> btn1Callback, std::function<void(Node*)> btn2Callback, bool scroll, float height)
{
	AlertLayer* alert = new (std::nothrow) AlertLayer();
	if (alert && alert->init(title, desc, btn1, btn2, width, std::move(btn1Callback), std::move(btn2Callback), scroll, height))
	{
		alert->autorelease();
		return alert;
	}
	AX_SAFE_DELETE(alert);
	return nullptr;
}

AlertLayer* AlertLayer::create(std::string_view title, std::string_view desc, std::string_view btn1, std::string_view btn2, float width,
							   std::function<void(Node*)> btn1Callback, std::function<void(Node*)> btn2Callback)
{
	return build(title, desc, btn1, btn2, width, std::move(btn1Callback), std::move(btn2Callback), false, 0.f);
}

AlertLayer* AlertLayer::createScrolling(std::string_view title, std::string_view desc, std::string_view btn1, std::string_view btn2,
										float width, float height, std::function<void(Node*)> btn1Callback,
										std::function<void(Node*)> btn2Callback)
{
	return build(title, desc, btn1, btn2, width, std::move(btn1Callback), std::move(btn2Callback), true, height);
}

// FLAlertLayer::create(target, title, desc, btn1, btn2) uses width 250 (:41861)
AlertLayer* AlertLayer::create(std::string_view title, std::string_view desc, std::string_view btn1, std::string_view btn2,
							   std::function<void(Node*)> btn1Callback, std::function<void(Node*)> btn2Callback)
{
	return build(title, desc, btn1, btn2, 250.f, std::move(btn1Callback), std::move(btn2Callback), false, 0.f);
}

AlertLayer* AlertLayer::create(std::string_view title, std::string_view desc, std::string_view btn1, float width,
							   std::function<void(Node*)> btn1Callback)
{
	return build(title, desc, btn1, {}, width, std::move(btn1Callback), nullptr, false, 0.f);
}

AlertLayer* AlertLayer::create(std::string_view title, std::string_view desc, std::string_view btn1,
							   std::function<void(Node*)> btn1Callback)
{
	return build(title, desc, btn1, {}, 250.f, std::move(btn1Callback), nullptr, false, 0.f);
}

AlertLayer* AlertLayer::create(std::string_view title, std::string_view desc, float width)
{
	return build(title, desc, "OK", {}, width, nullptr, nullptr, false, 0.f);
}

AlertLayer* AlertLayer::create(std::string_view title, std::string_view desc)
{
	return build(title, desc, "OK", {}, 250.f, nullptr, nullptr, false, 0.f);
}

void AlertLayer::onKeyBack()
{
	if (_btn1) _btn1->activate();
	else close();
}

void AlertLayer::close()
{
	if (_closing) return;
	_closing = true;
	PopupLayer::close();
}

void AlertLayer::setBtn1Callback(std::function<void(Node*)> btn1Callback)
{
	_btn1->setCallback(btn1Callback);
}

void AlertLayer::setBtn2Callback(std::function<void(Node*)> btn2Callback)
{
	if (_btn2) _btn2->setCallback(btn2Callback);
}
