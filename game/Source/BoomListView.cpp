// Built into the Geode runtime (Geode translation unit); empty in OpenDash's own target. See CCScrollLayerExt.h.
#ifdef OD_GEODE
#include <cmath>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/BoomListView.hpp>
#include <Geode/binding/TableView.hpp>
#include <Geode/binding/TableViewCell.hpp>

// 0x3f5d0
BoomListView::BoomListView()
{
	m_tableView = nullptr;
	m_entries = nullptr;
	m_type = static_cast<BoomListType>(0);
	m_height = 0.f;
	m_width = 0.f;
	m_itemSeparation = 0.f;
	m_currentPage = 0;
	m_locked = false;
}

// 0x3f6c0
BoomListView::~BoomListView()
{
	if (m_entries)
		m_entries->release();
}

BoomListView* BoomListView::create(cocos2d::CCArray* entries, TableViewCellDelegate* delegate, float height,
                                   float width, int page, BoomListType type, float y)
{
	auto ret = new BoomListView();
	if (ret->init(entries, delegate, height, width, page, type, y))
	{
		ret->autorelease();
		return ret;
	}
	delete ret;
	return nullptr;
}

// 0x3fc20: 80 high rows for type 10, 40 for the rest
void BoomListView::setupList(float yOffset)
{
	if (static_cast<int>(m_type) == 10)
	{
		m_itemSeparation = 80.f;
		m_tableView->reloadData();
		m_tableView->m_scrollLimitTop = 5.f;
	}
	else
	{
		m_itemSeparation = 40.f;
		m_tableView->reloadData();
		m_tableView->m_scrollLimitTop = 30.f;
	}
	if (m_entries->count() == 1)
		m_tableView->moveToTopWithOffset(m_itemSeparation);
	else
		m_tableView->moveToTop();
}

// 0x3fcb0
float BoomListView::cellHeightForRowAtIndexPath(CCIndexPath& indexPath, TableView* tableView)
{
	return m_itemSeparation;
}

// 0x3fcc0
int BoomListView::numberOfRowsInSection(unsigned int section, TableView* tableView)
{
	return (int)m_entries->count();
}

// 0x3fce0
TableViewCell* BoomListView::cellForRowAtIndexPath(CCIndexPath& indexPath, TableView* tableView)
{
	int row = indexPath.m_row;
	auto cell = getListCell("cell-identifier");
	cell->autorelease();
	cell->m_tableView = m_tableView;
	cell->m_listType = m_type;
	loadCell(cell, row);
	return cell;
}

// 0x3fd70: a GameCell m_width x 80 (type 10) or a ListCell m_width x 40. Neither has an OpenDash port: the row is
// their TableViewCell base (loadCell leaves it empty)
TableViewCell* BoomListView::getListCell(char const* identifier)
{
	if (static_cast<int>(m_type) == 10)
		return new TableViewCell(identifier, m_width, 80.f);
	return new TableViewCell(identifier, m_width, 40.f);
}

// 0x3fee0: type 10 loads a GameCell from the entry's string (no OpenDash GameCell: not ported)
void BoomListView::loadCell(TableViewCell* cell, int index)
{
	m_entries->objectAtIndex(index);
}

void BoomListView::addObjectToList(ax::Node* node)
{
	if (m_entries)
		m_entries->addObject(node);
}

bool BoomListView::init(cocos2d::CCArray* entries, BoomListType type, float width, float height)
{
	return init(entries, nullptr, height, width, 0, type, 0.f);
}

// 0x3f760: a list that its rows cannot fill is locked
bool BoomListView::init(cocos2d::CCArray* entries, TableViewCellDelegate* delegate, float height, float width,
                        int page, BoomListType type, float y)
{
	if (!ax::Layer::init())
		return false;
	if (!entries)
		entries = cocos2d::CCArray::create();
	m_entries = entries;
	m_entries->retain();
	m_height = height;
	m_width = width;
	m_currentPage = 0;
	setTouchEnabled(true);
	ax::Size size(m_width, m_height);
	setContentSize(size);
	m_tableView = TableView::create(this, this, delegate, ax::Rect(0.f, 0.f, size.width, size.height));
	addChild(m_tableView);
	m_type = type;
	setupList(y);
	if (m_height > (float)(int)m_entries->count() * m_itemSeparation)
	{
		m_locked = true;
		m_tableView->setTouchEnabled(false);
		m_tableView->setMouseEnabled(false);
		m_tableView->setKeyboardEnabled(false);
	}
	return true;
}

void BoomListView::lockList(bool locked)
{
	m_locked = locked;
	setTouchEnabled(!locked);
	setMouseEnabled(!locked);
	setKeyboardEnabled(!locked);
}

// 0x3fae0: the content back at offset (clamped to the scroll limits)
bool BoomListView::restoreListOffset(float offset)
{
	if (offset == 0.f || m_locked)
		return false;
	auto table = m_tableView;
	float y = std::fminf(table->m_scrollLimitBottom, offset);
	float minY = table->getContentSize().height - table->m_contentLayer->getContentSize().height
	    - table->m_scrollLimitTop;
	if (minY > y)
		y = minY;
	table->m_contentLayer->setPosition(ax::Vec2(table->m_contentLayer->getPosition().x, y));
	table->doConstraintContent(false);
	return true;
}
#endif
