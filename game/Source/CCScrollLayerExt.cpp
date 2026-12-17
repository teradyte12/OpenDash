// Built into the Geode runtime (Geode translation unit); empty in OpenDash's own target. See CCScrollLayerExt.h.
#ifdef OD_GEODE
#include <chrono>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/CCScrollLayerExt.hpp>
#include <Geode/binding/CCContentLayer.hpp>
#include <Geode/binding/TableViewCell.hpp>
#include "axmol/renderer/CallbackCommand.h"
#include "axmol/renderer/Renderer.h"

namespace
{
// GD sets GL's scissor state at once; Axmol records the frame first, so the state change is a command at this point
// of it (as ax::ClippingRectangleNode's), in the node's global z group so it stays between the node's own commands
template <class F>
void scissorCommand(ax::Node* node, F&& fn)
{
	auto renderer = ax::Director::getInstance()->getRenderer();
	if (renderer->isRendering())
	{
		fn(renderer);
		return;
	}
	auto cmd = renderer->nextCallbackCommand();
	cmd->init(node->getGlobalZOrder());
	cmd->func = [renderer, fn = std::forward<F>(fn)] { fn(renderer); };
	renderer->addCommand(cmd);
}

// CCTime::gettimeofdayCocos2d (libcocos2d 0x74ef0)
void gdTimeOfDay(cocos2d::cc_timeval* tv)
{
	auto us = std::chrono::duration_cast<std::chrono::microseconds>(
	    std::chrono::system_clock::now().time_since_epoch()).count();
	tv->tv_sec = static_cast<long>(us / 1000000);
	tv->tv_usec = static_cast<long>(us % 1000000);
}

// CCTime::timersubCocos2d (libcocos2d 0x74f10): milliseconds from start to end
double gdTimerSub(cocos2d::cc_timeval* start, cocos2d::cc_timeval* end)
{
	if (!start || !end)
		return 0.0;
	return (double)end->tv_usec / 1000.0 + (double)end->tv_sec * 1000.0
	    - ((double)start->tv_usec / 1000.0 + (double)start->tv_sec * 1000.0);
}

// 0x4a7e0: some CCTouchClipper ancestor of node does not hold point
bool clippedByAncestor(ax::Node* node, ax::Vec2 const& point)
{
	if (!node)
		return false;
	for (auto p = node->getParent(); p; p = p->getParent())
	{
		if (auto clipper = dynamic_cast<cocos2d::CCTouchClipper*>(p))
			if (!clipper->touchInsideClip(point))
				return true;
	}
	return false;
}

ax::Vec2 glLocation(ax::PointerEvent* touch)
{
	return ax::Director::getInstance()->convertToGL(touch->getLocationInView());
}

}  // namespace

CCContentLayer* CCContentLayer::create(ax::Color32 const& color, float width, float height)
{
	auto ret = new CCContentLayer();
	if (ret->initWithColor(color, width, height))
	{
		ret->autorelease();
		return ret;
	}
	delete ret;
	return nullptr;
}

namespace
{
	thread_local int s_contentLayerSetPosition = 0;
}

void CCContentLayer::setPosition(float x, float y)
{
	if (s_contentLayerSetPosition)
	{
		ax::LayerColor::setPosition(x, y);
		return;
	}
	++s_contentLayerSetPosition;
	setPosition(ax::Vec2(x, y));
	--s_contentLayerSetPosition;
}

// 0x46c80: every TableViewCell child updates its visibility
void CCContentLayer::setPosition(ax::Vec2 const& position)
{
	ax::LayerColor::setPosition(position.x, position.y);
	for (auto child : getChildren())
	{
		auto cell = static_cast<TableViewCell*>(child);
		if (cell->m_tableView)
			cell->updateVisibility();
	}
}

// 0x4a880. CCLayer's constructor: the anchor is ignored for the position, (0.5, 0.5)
CCScrollLayerExt::CCScrollLayerExt(ax::Rect rect)
{
	setIgnoreAnchorPointForPosition(true);
	setAnchorPoint({0.5f, 0.5f});
	m_cutContent = true;
	m_disableMovement = false;
	setTouchEnabled(true);
	m_disableHorizontal = false;
	m_disableVertical = false;
	setContentSize(rect.size);
	setPosition(rect.origin);
	m_vScrollbarVisible = false;
	m_hScrollbarVisible = false;
	m_delegate = nullptr;
	m_peekLimitTop = 50.f;
	m_peekLimitBottom = 50.f;
	m_scrollLimitTop = 0.f;
	m_scrollLimitBottom = 0.f;
	m_touch = nullptr;
	m_touchPosition = ax::Vec2(0.f, 0.f);
	m_touchStartPosition = ax::Vec2(0.f, 0.f);
	m_touchDown = false;
	m_notAtEndOfScroll = false;
	m_scrollDecay = 0.f;
	m_scrolling = false;

	m_contentLayer = CCContentLayer::create(ax::Color32(128, 128, 128, 0), rect.size.width, 0.f);
	m_contentLayer->setAnchorPoint({0.f, 0.f});
	addChild(m_contentLayer);

	ax::Size vsize(4.f, rect.size.height * rect.size.height / m_contentLayer->getContentSize().height);
	m_verticalScrollbar = ax::LayerColor::create(ax::Color32(50, 50, 50, 180), vsize.width, vsize.height);
	m_verticalScrollbar->setPosition(
	    {getContentSize().width - vsize.width * 0.5f, getContentSize().height - vsize.height * 0.5f});
	m_verticalScrollbar->setTouchEnabled(false);
	addChild(m_verticalScrollbar);
	m_verticalScrollbar->setVisible(false);

	ax::Size hsize(rect.size.width * rect.size.width / m_contentLayer->getContentSize().width, 4.f);
	m_horizontalScrollbar = ax::LayerColor::create(ax::Color32(50, 50, 50, 180), hsize.width, hsize.height);
	m_horizontalScrollbar->setPosition({hsize.width * 0.5f, hsize.height * 0.5f});
	m_horizontalScrollbar->setTouchEnabled(false);
	addChild(m_horizontalScrollbar);
	m_horizontalScrollbar->setVisible(false);

	schedule(schedule_selector(CCScrollLayerExt::updateIndicators));
}

// 0x4aed0
CCScrollLayerExt::~CCScrollLayerExt()
{
	removeAllChildrenWithCleanup(true);
}

// 0x4baf0
void CCScrollLayerExt::axVisit(ax::Renderer* renderer, const ax::Mat4& parentTransform, uint32_t parentFlags)
{
	if (m_cutContent)
		preVisitWithClippingRect(scissorRect());
	ax::Layer::axVisit(renderer, parentTransform, parentFlags);
	if (m_cutContent)
		scissorCommand(this, [](ax::Renderer* r) { r->setScissorTest(false); });
}

// 0x4b410
bool CCScrollLayerExt::ccTouchBegan(ax::PointerEvent* touch, ax::Event* event)
{
	if (m_disableMovement)
		return false;
	if (clippedByAncestor(this, touch->getLocation()))
		return false;
	m_touch = touch;
	m_touchPosition = m_touchStartPosition = glLocation(touch);
	auto local = convertToNodeSpace(m_touchPosition);
	ax::Rect box(ax::Vec2(0.f, 0.f), getContentSize());
	if (!box.containsPoint(local))
		return false;
	m_contentLayer->stopAllActions();
	gdTimeOfDay(&m_timeValue);
	m_touchDown = true;
	return !m_disableMovement;
}

// 0x4b820
void CCScrollLayerExt::ccTouchMoved(ax::PointerEvent* touch, ax::Event* event)
{
	m_touchDown = true;
	auto pos = glLocation(touch);
	if (touch != m_touch)
		return;
	auto delta = pos - m_touchPosition;
	if (m_disableVertical)
		delta.y = 0.f;
	else if (m_disableHorizontal)
		delta.x = 0.f;
	auto next = m_contentLayer->getPosition() + delta;
	float minY = getContentSize().height - m_contentLayer->getContentSize().height - m_scrollLimitTop - m_peekLimitTop;
	if (minY > next.y)
		next.y = minY;
	else if (next.y > m_peekLimitBottom + m_scrollLimitBottom)
		next.y = m_peekLimitBottom + m_scrollLimitBottom;
	m_contentLayer->setPosition(next);
	m_notAtEndOfScroll = true;
	m_touchPosition = pos;
	if (m_delegate)
		m_delegate->scrollViewTouchMoving(this);
}

// 0x4b560: a fast release keeps the content moving (0.3 s, eased); past a limit it moves to it in 0.1 s
void CCScrollLayerExt::ccTouchEnded(ax::PointerEvent* touch, ax::Event* event)
{
	auto pos = glLocation(touch);
	if (touch == m_touch)
	{
		cocos2d::cc_timeval now;
		gdTimeOfDay(&now);
		float dist = pos.distance(m_touchStartPosition);
		float dt = (float)gdTimerSub(&m_timeValue, &now);
		if (dist / dt < 0.5f)
		{
			doConstraintContent(false);
		}
		else
		{
			m_contentLayer->stopAllActions();
			auto delta = pos - m_touchStartPosition;
			if (m_disableVertical)
				delta.y = 0.f;
			else if (m_disableHorizontal)
				delta.x = 0.f;
			float duration = 0.3f;
			float maxY = m_peekLimitBottom + m_scrollLimitBottom;
			float minY = getContentSize().height - m_contentLayer->getContentSize().height - m_scrollLimitTop
			    - m_peekLimitTop;
			auto start = m_contentLayer->getPosition();
			if (start.y + delta.y > maxY)
			{
				delta.y = maxY - start.y;
				duration = 0.1f;
			}
			else if (minY > start.y + delta.y)
			{
				delta.y = minY - start.y;
				duration = 0.1f;
			}
			if (m_delegate)
				m_delegate->scrllViewWillBeginDecelerating(this);
			doConstraintContent(false);
			m_contentLayer->runAction(cocos2d::CCSequence::create(
			    cocos2d::CCEaseOut::create(cocos2d::CCMoveBy::create(duration, delta), 2.f),
			    cocos2d::CCCallFunc::create(this, callfunc_selector(CCScrollLayerExt::constraintContent)), nullptr));
			m_notAtEndOfScroll = true;
		}
	}
	m_touchDown = false;
	m_touchPosition = ax::Vec2(0.f, 0.f);
}

// 0x4b7f0
void CCScrollLayerExt::ccTouchCancelled(ax::PointerEvent* touch, ax::Event* event)
{
	doConstraintContent(false);
	m_touchPosition = ax::Vec2(0.f, 0.f);
}

// 0x4b3b0
void CCScrollLayerExt::registerWithTouchDispatcher()
{
	cocos2d::CCDirector::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(this, -128, false);
}

// 0x4bcf0: the scissor box from this layer's position in the world, rect's size
void CCScrollLayerExt::preVisitWithClippingRect(ax::Rect rect)
{
	if (!isVisible())
		return;
	auto p = getParent()->convertToWorldSpace(getPosition());
	float w = rect.size.width, h = rect.size.height;
	// glEnable(GL_SCISSOR_TEST) + CCEGLView::setScissorInPoints (glScissor in pixels: points * view scale + viewport)
	scissorCommand(this, [p, w, h](ax::Renderer* r) {
		r->setScissorTest(true);
		auto view = ax::Director::getInstance()->getRenderView();
		auto viewport = view->getViewportRect();
		r->setScissorRect((float)(int)(p.x * view->getScaleX() + viewport.origin.x),
		                  (float)(int)(p.y * view->getScaleY() + viewport.origin.y),
		                  (float)(unsigned int)(w * view->getScaleX()), (float)(unsigned int)(h * view->getScaleY()));
	});
}

// 0x4bda0
void CCScrollLayerExt::postVisit()
{
	scissorCommand(this, [](ax::Renderer* r) { r->setScissorTest(false); });
}

// 0x4bc20: the clip box is the scissor rect moved by the position again (as on GD), in world space
bool CCScrollLayerExt::touchInsideClip(ax::Vec2 const& point)
{
	if (!m_cutContent)
		return true;
	auto rect = scissorRect();
	auto origin = getPosition() + rect.origin;
	if (auto parent = getParent())
		rect.origin = parent->convertToWorldSpace(origin);
	else
		rect.origin = origin;
	return rect.containsPoint(point);
}

// 0x4af70
void CCScrollLayerExt::constraintContent()
{
	doConstraintContent(false);
}

// 0x4af80: content past a limit goes back to it (at once, or 0.3 s eased)
void CCScrollLayerExt::doConstraintContent(bool instant)
{
	float x = m_contentLayer->getPosition().x;
	float y = m_contentLayer->getPosition().y;
	float limit = m_scrollLimitBottom;
	float minY = getContentSize().height - m_contentLayer->getContentSize().height - m_scrollLimitTop;
	if (!(y > limit))
	{
		if (!(minY > y))
		{
			if (m_delegate)
				m_delegate->scrollViewDidEndMoving(this);
			return;
		}
		limit = minY;
	}
	m_contentLayer->stopAllActions();
	if (instant)
	{
		m_contentLayer->setPosition(x, limit);
		m_contentLayer->stopAllActions();
		m_notAtEndOfScroll = false;
		if (m_delegate)
			m_delegate->scrollViewDidEndDecelerating(this);
	}
	else
	{
		if (m_delegate)
			m_delegate->scrllViewWillBeginDecelerating(this);
		m_contentLayer->runAction(cocos2d::CCSequence::create(
		    cocos2d::CCEaseInOut::create(cocos2d::CCMoveTo::create(0.3f, ax::Vec2(x, limit)), 2.f),
		    cocos2d::CCCallFunc::create(this, callfunc_selector(CCScrollLayerExt::scrollingEnd)), nullptr));
	}
}

float CCScrollLayerExt::getMaxY()
{
	return m_scrollLimitBottom;
}

float CCScrollLayerExt::getMinY()
{
	return getContentSize().height - m_contentLayer->getContentSize().height - m_scrollLimitTop;
}

// 0x4ae30
void CCScrollLayerExt::moveToTop()
{
	float y = getContentSize().height - m_contentLayer->getContentSize().height - m_scrollLimitTop;
	m_contentLayer->setPosition(ax::Vec2(m_contentLayer->getPosition().x, y));
}

// 0x4ad80
void CCScrollLayerExt::moveToTopWithOffset(float offset)
{
	float y = getContentSize().height - m_contentLayer->getContentSize().height - m_scrollLimitTop;
	m_contentLayer->setPosition(ax::Vec2(m_contentLayer->getPosition().x, y + offset));
}

// 0x4bb40: position, scaled size
ax::Rect CCScrollLayerExt::scissorRect()
{
	return ax::Rect(getPosition().x, getPosition().y, getScaleX() * getContentSize().width,
	                getScaleY() * getContentSize().height);
}

// 0x4b140
void CCScrollLayerExt::scrollingEnd()
{
	m_contentLayer->stopAllActions();
	m_notAtEndOfScroll = false;
	if (m_delegate)
		m_delegate->scrollViewDidEndDecelerating(this);
}

void CCScrollLayerExt::scrollLayer(float offset)
{
	m_scrollDecay += offset * GameManager::sharedState()->m_scrollSensitivity;
	if (!m_scrolling)
	{
		schedule(schedule_selector(CCScrollLayerExt::updateScrollDecay));
		m_scrolling = true;
	}
}

void CCScrollLayerExt::setContentLayerSize(ax::Size size)
{
	m_contentLayer->setContentSize(size);
}

void CCScrollLayerExt::setContentOffset(ax::Vec2 offset, bool animate)
{
	if (animate)
	{
		m_contentLayer->runAction(cocos2d::CCSequence::create(
		    cocos2d::CCEaseOut::create(cocos2d::CCMoveTo::create(.3f, offset), 3.f),
		    cocos2d::CCCallFunc::create(this, callfunc_selector(CCScrollLayerExt::constraintContent)), nullptr));
	}
	else
	{
		m_contentLayer->setPosition(offset);
		constraintContent();
	}
}

// 0x4b180: the vertical bar shows with m_hScrollbarVisible, the horizontal one with m_vScrollbarVisible (as on GD)
void CCScrollLayerExt::updateIndicators(float dt)
{
	m_horizontalScrollbar->setVisible(m_vScrollbarVisible);
	m_verticalScrollbar->setVisible(m_hScrollbarVisible);
	ax::Size content = m_contentLayer->getContentSize();
	ax::Size size = getContentSize();
	if (m_hScrollbarVisible)
	{
		ax::Size bar(4.f, size.height * size.height / content.height);
		m_verticalScrollbar->setContentSize(bar);
		float off = (m_contentLayer->getPosition().y - size.height) * bar.height / size.height;
		m_verticalScrollbar->setPosition(
		    ax::Vec2(m_verticalScrollbar->getPosition().x, size.height - off - bar.height * 0.5f));
	}
	if (m_vScrollbarVisible)
	{
		ax::Size bar(size.width * size.width / content.width, 4.f);
		m_horizontalScrollbar->setContentSize(bar);
		float off = (m_contentLayer->getPosition().x - size.width) * bar.width / size.width;
		m_horizontalScrollbar->setPosition(
		    ax::Vec2(size.width * 0.5f - off - bar.width * 0.5f, m_horizontalScrollbar->getPosition().y));
	}
}

// 0x4b9a0: the wheel's m_scrollDecay moves the content, 15 dt of it a frame, until it is spent or hits a limit
void CCScrollLayerExt::updateScrollDecay(float dt)
{
	float step = m_scrollDecay * dt * 15.f;
	m_scrollDecay = m_scrollDecay - step;
	if (std::fabs(m_scrollDecay) < 0.1f)
	{
		step = step + m_scrollDecay;
		m_scrollDecay = 0.f;
	}
	auto next = m_contentLayer->getPosition() + ax::Vec2(0.f, step);
	float minY = getContentSize().height - m_contentLayer->getContentSize().height - m_scrollLimitTop;
	if (minY <= next.y)
	{
		if (next.y > m_scrollLimitBottom)
		{
			next.y = m_scrollLimitBottom;
			m_scrollDecay = 0.f;
		}
	}
	else
	{
		next.y = minY;
		m_scrollDecay = 0.f;
	}
	m_contentLayer->setPosition(next);
	if (m_scrollDecay == 0.f)
	{
		unschedule(schedule_selector(CCScrollLayerExt::updateScrollDecay));
		m_scrolling = false;
	}
}
#endif
