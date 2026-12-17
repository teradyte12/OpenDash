// Built into the Geode runtime (Geode translation unit); empty in OpenDash's own target. See CCScrollLayerExt.h.
#ifdef OD_GEODE
#include <cmath>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/TableView.hpp>
#include <Geode/binding/TableViewCell.hpp>
#include <Geode/binding/CCIndexPath.hpp>

namespace
{
ax::Vec2 glLocation(ax::PointerEvent* touch)
{
	return ax::Director::getInstance()->convertToGL(touch->getLocationInView());
}

CCIndexPath* newIndexPath(int row, int section)
{
	auto path = new CCIndexPath();
	path->m_row = row;
	path->m_section = section;
	path->autorelease();
	return path;
}

TableViewCell* cellAt(cocos2d::CCArray* array, unsigned int index)
{
	return static_cast<TableViewCell*>(array->objectAtIndex(index));
}
}  // namespace

// visible while inside its table's height (inlined into CCContentLayer::setPosition 0x46c80)
void TableViewCell::updateVisibility()
{
	if (!m_tableView)
		return;
	float height = getContentSize().height;
	float tableHeight = m_tableView->getContentSize().height;
	float y = getPosition().y + getParent()->getPosition().y;
	setVisible(!(y > tableHeight || -height > y));
}

// as inlined into BoomListView::init (0x3f760)
TableView::TableView(ax::Rect rect) : CCScrollLayerExt(rect)
{
	m_tableDelegate = nullptr;
	m_dataSource = nullptr;
	m_cellDelegate = nullptr;
	m_unused2 = true;
	setTouchEnabled(true);
	setMouseEnabled(true);
	m_vScrollbarVisible = false;
	m_hScrollbarVisible = false;
	m_disableHorizontal = true;
	m_unused3 = nullptr;
	m_delegate = this;
	m_scheduled = false;
	m_cellArray = cocos2d::CCArray::create();
	m_cellArray->retain();
	m_cellRemovedArray = cocos2d::CCArray::create();
	m_cellRemovedArray->retain();
	m_indexPathArray = cocos2d::CCArray::create();
	m_indexPathArray->retain();
	m_touchLastY = 0.f;
	m_cancellingTouches = false;
	m_idk2 = false;
}

TableView::~TableView()
{
	removeAllChildrenWithCleanup(true);
	m_cellRemovedArray->removeAllObjects();
	AX_SAFE_DELETE(m_cellRemovedArray);
	m_cellArray->removeAllObjects();
	AX_SAFE_DELETE(m_cellArray);
	m_indexPathArray->removeAllObjects();
	AX_SAFE_DELETE(m_indexPathArray);
}

TableView* TableView::create(TableViewDelegate* tvd, TableViewDataSource* tvds, TableViewCellDelegate* tvcd,
                             ax::Rect rect)
{
	auto ret = new TableView(rect);
	ret->m_tableDelegate = tvd;
	ret->m_dataSource = tvds;
	ret->m_cellDelegate = tvcd;
	ret->setPosition(ax::Vec2(0.f, 0.f));
	ret->autorelease();
	return ret;
}

// 0x88220: CCScrollLayerExt::ccTouchBegan (inlined), then the cells start following the content
bool TableView::ccTouchBegan(ax::PointerEvent* touch, ax::Event* event)
{
	if (!CCScrollLayerExt::ccTouchBegan(touch, event))
		return false;
	m_beginTouch = touch;
	m_checkLocation = glLocation(touch);
	m_beginLocation = m_checkLocation;
	if (!m_scheduled)
	{
		schedule(schedule_selector(TableView::checkBoundaryOfContent));
		m_scheduled = true;
	}
	m_touchLastY = m_beginLocation.y;
	return true;
}

// 0x884d0: CCScrollLayerExt::ccTouchMoved (inlined); 10 points of vertical drag take the touch from everything else
void TableView::ccTouchMoved(ax::PointerEvent* touch, ax::Event* event)
{
	CCScrollLayerExt::ccTouchMoved(touch, event);
	m_touchMoved = true;
	auto pos = glLocation(touch);
	if (touch == m_beginTouch)
		m_checkLocation = pos;
	if (std::fabs(pos.y - m_touchLastY) >= 10.f)
	{
		m_touchLastY = pos.y;
		cancelAndStoleTouch(touch, event);
	}
}

// 0x883f0
void TableView::ccTouchEnded(ax::PointerEvent* touch, ax::Event* event)
{
	CCScrollLayerExt::ccTouchEnded(touch, event);
	touchFinish(touch);
	if (m_scheduled)
	{
		unschedule(schedule_selector(TableView::checkBoundaryOfContent));
		m_scheduled = false;
	}
}

// 0x88450: ignored while this table cancels the touch for the others
void TableView::ccTouchCancelled(ax::PointerEvent* touch, ax::Event* event)
{
	if (m_cancellingTouches)
		return;
	doConstraintContent(false);
	m_touchPosition = ax::Vec2(0.f, 0.f);
	touchFinish(touch);
	if (m_scheduled)
	{
		unschedule(schedule_selector(TableView::checkBoundaryOfContent));
		m_scheduled = false;
	}
}

// 0x41f30
void TableView::registerWithTouchDispatcher()
{
	cocos2d::CCDirector::sharedDirector()->getTouchDispatcher()->addPrioTargetedDelegate(this, -138, false);
}

// 0x88aa0: the wheel adds to m_scrollDecay (GameManager's scroll sensitivity)
bool TableView::scrollWheel(float y, float x)
{
	if (y == 0.f)
		return false;
	m_scrollDecay = y * GameManager::sharedState()->m_scrollSensitivity + m_scrollDecay;
	if (!m_scrolling)
	{
		schedule(schedule_selector(CCScrollLayerExt::updateScrollDecay));
		m_scrolling = true;
	}
	return true;
}

void TableView::cancelAndStoleTouch(ax::PointerEvent* touch, ax::Event* event)
{
	auto touches = new cocos2d::CCSet();
	touches->addObject(touch);
	touches->autorelease();
	m_cancellingTouches = true;
	cocos2d::CCDirector::sharedDirector()->getTouchDispatcher()->touchesCancelled(touches, event);
	m_cancellingTouches = false;
	claimTouch(touch);
}

TableViewCell* TableView::cellForRowAtIndexPath(CCIndexPath& path)
{
	for (unsigned int i = 0; i < m_cellArray->count(); i++)
	{
		auto cell = cellAt(m_cellArray, i);
		if (cell->m_indexPath.m_row == path.m_row && cell->m_indexPath.m_section == path.m_section)
			return cell;
	}
	return nullptr;
}

TableViewCell* TableView::cellForTouch(ax::PointerEvent* touch)
{
	auto location = glLocation(touch);
	if (!m_cellArray || m_cellArray->count() == 0)
		return nullptr;
	for (unsigned int i = 0; i < m_cellArray->count(); i++)
	{
		auto cell = cellAt(m_cellArray, i);
		if (!cell)
			continue;
		auto cellPoint = cell->convertToNodeSpace(location);
		ax::Rect box(0.f, 0.f, cell->getContentSize().width, cell->getContentSize().height);
		if (box.containsPoint(cellPoint))
			return cell;
	}
	return nullptr;
}

// 0x88b50: 2 = its top is inside the table, 1 = it is below the table, else 2 when its bottom is inside, 1 not
int TableView::checkBoundaryOfCell(TableViewCell* cell)
{
	ax::Vec2 pos = cell->getPosition();
	float top = pos.y + cell->getContentSize().height - m_contentLayer->getContentSize().height
	    + m_contentLayer->getPosition().y;
	float bottom = pos.y - m_contentLayer->getContentSize().height + m_contentLayer->getPosition().y;
	if (getContentSize().height >= top && top >= 0.f)
		return 2;
	if (getContentSize().height < bottom)
		return 1;
	return (bottom >= 0.f) + 1;
}

// 0x88c70: the same for a cell of that height at position
int TableView::checkBoundaryOfCell(ax::Vec2& position, float height)
{
	ax::Vec2 pos = position;
	float top = pos.y + height - m_contentLayer->getContentSize().height + m_contentLayer->getPosition().y;
	float bottom = pos.y - m_contentLayer->getContentSize().height + m_contentLayer->getPosition().y;
	if (getContentSize().height >= top && top >= 0.f)
		return 2;
	if (getContentSize().height < bottom)
		return 1;
	return (bottom >= 0.f) + 1;
}

// 0x88d70 (scheduled while a touch holds the table): adds the cells that scroll into view
void TableView::checkBoundaryOfContent(float dt)
{
	int count = (int)m_cellArray->count();
	if (m_cellArray && count > 0)
	{
		auto first = cellAt(m_cellArray, 0);
		auto last = cellAt(m_cellArray, count - 1);
		if (count == 1)
		{
			int lastRow = m_dataSource->numberOfRowsInSection(first->m_indexPath.m_section, this) - 1;
			if (first->m_indexPath.m_section == 0 && first->m_indexPath.m_row == 0)
				checkLastCell(last);
			else if (last->m_indexPath.m_section == 0 && last->m_indexPath.m_row == lastRow)
				checkFirstCell(first);
		}
		else
		{
			checkFirstCell(first);
			checkLastCell(last);
		}
		return;
	}

	int rows = m_dataSource->numberOfRowsInSection(0, this);
	if (!rows)
		return;
	ax::Vec2 contentPos = m_contentLayer->getPosition();
	TableViewCell* cell = nullptr;
	CCIndexPath* path = nullptr;
	if (contentPos.y - m_contentLayer->getContentSize().height >= 0.f)
	{
		path = newIndexPath(rows - 1, 0);
		if (path->m_row >= rows)
			return;
		if (isDuplicateInVisibleCellArray(path))
			return;
		float height = m_tableDelegate->cellHeightForRowAtIndexPath(*path, this);
		ax::Vec2 at = m_lastCellPos;
		if (checkBoundaryOfCell(at, height) == 1)
			return;
		cell = m_dataSource->cellForRowAtIndexPath(*path, this);
		if (!cell)
			return;
		cell->setAnchorPoint(ax::Vec2(0.f, 1.f));
		cell->setContentSize(ax::Size(getContentSize().width * 0.5f, height));
		cell->setPosition(m_lastCellPos);
		cell->m_indexPath.m_row = path->m_row;
		cell->m_indexPath.m_section = path->m_section;
		if (rows == 1)
			m_cellArray->insertObject(cell, 0);
		else
			m_cellArray->addObject(cell);
		if (!isDuplicateIndexPath(*path))
		{
			if (rows == 1)
				m_indexPathArray->insertObject(path, 0);
			else
				m_indexPathArray->addObject(path);
		}
	}
	else
	{
		if (!(getContentSize().height >= contentPos.y))
			return;
		path = newIndexPath(0, 0);
		if (path->m_row < 0 || path->m_row >= rows)
			return;
		for (unsigned int i = 0; m_cellArray && i < m_cellArray->count(); i++)
		{
			auto c = cellAt(m_cellArray, i);
			if (c->m_indexPath.m_section == path->m_section && c->m_indexPath.m_row == path->m_row)
				return;
		}
		float height = m_tableDelegate->cellHeightForRowAtIndexPath(*path, this);
		ax::Vec2 at = m_lastCellPos;
		if (checkBoundaryOfCell(at, height) == 1)
			return;
		cell = m_dataSource->cellForRowAtIndexPath(*path, this);
		if (!cell)
			return;
		cell->setAnchorPoint(ax::Vec2(0.f, 1.f));
		cell->setContentSize(ax::Size(getContentSize().width, height));
		cell->setPosition(ax::Vec2(0.f, m_contentLayer->getContentSize().height - height));
		cell->m_indexPath.m_row = path->m_row;
		cell->m_indexPath.m_section = path->m_section;
		m_cellArray->insertObject(cell, 0);
		if (!isDuplicateIndexPath(*path))
			m_indexPathArray->insertObject(path, 0);
	}
	if (m_tableDelegate)
		m_tableDelegate->TableViewWillDisplayCellForRowAtIndexPath(*path, cell, this);
	m_contentLayer->addChild(cell);
	if (m_tableDelegate)
		m_tableDelegate->TableViewDidDisplayCellForRowAtIndexPath(*path, cell, this);
}

// 0x89330: the row above cell, once cell's top is below the table's top
void TableView::checkFirstCell(TableViewCell* cell)
{
	if (checkBoundaryOfCell(cell) == 1)
		return;
	ax::Vec2 pos = cell->getPosition();
	float top = pos.y + cell->getContentSize().height - m_contentLayer->getContentSize().height
	    + m_contentLayer->getPosition().y;
	if (!(getContentSize().height > top))
		return;
	auto path = newIndexPath(cell->m_indexPath.m_row - 1, cell->m_indexPath.m_section);
	int rows = m_dataSource->numberOfRowsInSection(cell->m_indexPath.m_section, this);
	if (path->m_row < 0 || path->m_row >= rows)
		return;
	if (isDuplicateInVisibleCellArray(path))
		return;
	float height = m_tableDelegate->cellHeightForRowAtIndexPath(*path, this);
	auto added = m_dataSource->cellForRowAtIndexPath(*path, this);
	if (!added)
		return;
	added->setAnchorPoint(ax::Vec2(0.f, 1.f));
	added->setContentSize(ax::Size(getContentSize().width, height));
	added->setPosition(ax::Vec2(0.f, cell->getContentSize().height + cell->getPosition().y));
	added->m_indexPath.m_row = path->m_row;
	added->m_indexPath.m_section = path->m_section;
	m_cellArray->insertObject(added, 0);
	if (!isDuplicateIndexPath(*path))
		m_indexPathArray->insertObject(path, 0);
	if (m_tableDelegate)
		m_tableDelegate->TableViewWillDisplayCellForRowAtIndexPath(*path, added, this);
	m_contentLayer->addChild(added);
	if (m_tableDelegate)
		m_tableDelegate->TableViewDidDisplayCellForRowAtIndexPath(*path, added, this);
}

// 0x895e0: the row below cell, once cell's bottom is above the table's bottom; the content grows down for it
void TableView::checkLastCell(TableViewCell* cell)
{
	if (checkBoundaryOfCell(cell) == 1)
		return;
	ax::Vec2 pos = cell->getPosition();
	if (!(pos.y - m_contentLayer->getContentSize().height + m_contentLayer->getPosition().y > 0.f))
		return;
	auto path = newIndexPath(cell->m_indexPath.m_row + 1, cell->m_indexPath.m_section);
	if (!(path->m_row < m_dataSource->numberOfRowsInSection(cell->m_indexPath.m_section, this)))
		return;
	if (isDuplicateInVisibleCellArray(path))
		return;
	float height = m_tableDelegate->cellHeightForRowAtIndexPath(*path, this);
	auto added = m_dataSource->cellForRowAtIndexPath(*path, this);
	ax::Vec2 at(-getContentSize().width * 0.5f, cell->getPosition().y - height);
	float y = at.y;
	if (y < 0.f && !isDuplicateIndexPath(*path))
	{
		ax::Size size = m_contentLayer->getContentSize();
		m_contentLayer->setContentSize(ax::Size(size.width, size.height - y));
		TableViewCell* prev = nullptr;
		for (int i = (int)m_cellArray->count() - 1; i >= 0; i--)
		{
			auto c = cellAt(m_cellArray, i);
			ax::Vec2 p;
			if (i == (int)m_cellArray->count() - 1)
			{
				p = ax::Vec2(c->getPosition().x, cell->getPosition().y - y);
				at = ax::Vec2(c->getPosition().x, p.y - height);
			}
			else
			{
				p = ax::Vec2(c->getPosition().x, prev->getContentSize().height + prev->getPosition().y);
			}
			c->setPosition(p);
			prev = c;
		}
	}
	if (!added)
		return;
	added->setAnchorPoint(ax::Vec2(0.f, 1.f));
	added->setContentSize(ax::Size(getContentSize().width, height));
	added->setPosition(at);
	added->m_indexPath.m_row = path->m_row;
	added->m_indexPath.m_section = path->m_section;
	m_cellArray->addObject(added);
	if (!isDuplicateIndexPath(*path))
		m_indexPathArray->addObject(path);
	if (m_tableDelegate)
		m_tableDelegate->TableViewWillDisplayCellForRowAtIndexPath(*path, added, this);
	m_contentLayer->addChild(added);
	if (m_tableDelegate)
		m_tableDelegate->TableViewDidDisplayCellForRowAtIndexPath(*path, added, this);
}

void TableView::claimTouch(ax::PointerEvent* touch)
{
	auto handler = static_cast<cocos2d::CCTargetedTouchHandler*>(
	    cocos2d::CCDirector::sharedDirector()->getTouchDispatcher()->findHandler(this));
	if (handler && !handler->claims(touch))
		handler->claim(touch);
}

// 0x87a30: the rows below move up into its place
void TableView::deleteTableViewCell(TableViewCell* cell)
{
	if (!cell)
		return;
	int height = (int)cell->getContentSize().height;
	unsigned int row = (unsigned int)cell->m_indexPath.m_row;
	CCIndexPath removed;
	removed.m_row = cell->m_indexPath.m_row;
	removed.m_section = cell->m_indexPath.m_section;
	if (m_indexPathArray && m_indexPathArray->count())
	{
		for (unsigned int i = 0; i < m_indexPathArray->count(); i++)
		{
			auto p = static_cast<CCIndexPath*>(m_indexPathArray->objectAtIndex(i));
			if (p->m_section == cell->m_indexPath.m_section && p->m_row == cell->m_indexPath.m_row)
			{
				m_indexPathArray->removeObject(p, true);
				break;
			}
		}
	}
	m_contentLayer->removeChild(cell, true);
	m_cellArray->removeObject(cell, true);
	for (unsigned int i = row; i < m_cellArray->count(); i++)
	{
		auto c = cellAt(m_cellArray, i);
		ax::Vec2 p = c->getPosition();
		c->setPosition(ax::Vec2(p.x, (float)height + p.y));
		c->m_indexPath.m_row = c->m_indexPath.m_row - 1;
	}
	if (m_dataSource)
		m_dataSource->TableViewCommitCellEditingStyleForRowAtIndexPath(this, static_cast<TableViewCellEditingStyle>(1),
		                                                               removed);
}

bool TableView::dequeueReusableCellWithIdentifier(char const* identifier)
{
	return false;
}

// 0x87990
bool TableView::isDuplicateIndexPath(CCIndexPath& path)
{
	if (!m_indexPathArray || !m_indexPathArray->count())
		return false;
	for (unsigned int i = 0; i < m_indexPathArray->count(); i++)
	{
		auto p = static_cast<CCIndexPath*>(m_indexPathArray->objectAtIndex(i));
		if (p->m_section == path.m_section && p->m_row == path.m_row)
			return true;
	}
	return false;
}

// 0x87900
bool TableView::isDuplicateInVisibleCellArray(CCIndexPath* path)
{
	if (!m_cellArray || !m_cellArray->count())
		return false;
	for (unsigned int i = 0; i < m_cellArray->count(); i++)
	{
		auto c = cellAt(m_cellArray, i);
		if (c->m_indexPath.m_section == path->m_section && c->m_indexPath.m_row == path->m_row)
			return true;
	}
	return false;
}

// 0x87ce0: existing rows are told to reload; new ones are made, laid out top down (the content layer grows down
// for a row that would start below 0, shifting the rows above it)
void TableView::reloadData()
{
	if (!m_tableDelegate || !m_dataSource)
		return;
	TableViewCell* last = nullptr;
	int sections = (int)m_dataSource->numberOfSectionsInTableView(this);
	for (int section = 0; section < sections; section++)
	{
		int rows = m_dataSource->numberOfRowsInSection(section, this);
		int cells = (int)m_cellArray->count();
		for (int j = 0; j < rows; j++)
		{
			TableViewCell* cell = j < cells ? cellAt(m_cellArray, j) : nullptr;
			if (cell)
			{
				if (m_tableDelegate)
					m_tableDelegate->TableViewWillReloadCellForRowAtIndexPath(cell->m_indexPath, cell, this);
				last = cell;
				continue;
			}
			auto path = newIndexPath(j, section);
			float height = m_tableDelegate->cellHeightForRowAtIndexPath(*path, this);
			ax::Vec2 pos(0.f, 0.f);
			float y;
			if (last)
			{
				pos = ax::Vec2(last->getPosition().x, last->getPosition().y - height);
				y = pos.y;
			}
			else
			{
				y = m_contentLayer->getContentSize().height - (float)j * height - height;
				pos.y = y;
			}
			if (y < 0.f && !isDuplicateIndexPath(*path))
			{
				ax::Size size = m_contentLayer->getContentSize();
				m_contentLayer->setContentSize(ax::Size(size.width, size.height - y));
				TableViewCell* prev = nullptr;
				for (int k = (int)m_cellArray->count() - 1; k >= 0; k--)
				{
					auto c = cellAt(m_cellArray, k);
					ax::Vec2 p;
					if (k == (int)m_cellArray->count() - 1)
					{
						p = ax::Vec2(c->getPosition().x, (0.f - y) + 1.f);
						pos = ax::Vec2(c->getPosition().x, p.y - height);
					}
					else
					{
						p = ax::Vec2(c->getPosition().x, prev->getContentSize().height + prev->getPosition().y);
					}
					c->setPosition(p);
					prev = c;
				}
			}
			auto added = m_dataSource->cellForRowAtIndexPath(*path, this);
			if (!added)
				continue;
			added->setAnchorPoint(ax::Vec2(0.f, 1.f));
			added->setContentSize(ax::Size(getContentSize().width, height));
			added->setPosition(ax::Vec2(0.f, pos.y));
			added->m_indexPath.m_row = path->m_row;
			added->m_indexPath.m_section = path->m_section;
			m_cellArray->addObject(added);
			m_indexPathArray->addObject(path);
			if (m_tableDelegate)
				m_tableDelegate->TableViewWillDisplayCellForRowAtIndexPath(*path, added, this);
			m_contentLayer->addChild(added);
			if (m_tableDelegate)
				m_tableDelegate->TableViewDidDisplayCellForRowAtIndexPath(*path, added, this);
			last = added;
		}
	}
}

bool TableView::removeIndexPathFromPathAddedArray(CCIndexPath& path)
{
	if (!m_indexPathArray || m_indexPathArray->count() == 0)
		return false;
	for (unsigned int i = 0; i < m_indexPathArray->count(); i++)
	{
		auto indexPath = static_cast<CCIndexPath*>(m_indexPathArray->objectAtIndex(i));
		if (indexPath->m_row == path.m_row && indexPath->m_section == path.m_section)
		{
			m_indexPathArray->removeObject(indexPath);
			return true;
		}
	}
	return false;
}

void TableView::scrollToIndexPath(CCIndexPath& path) {}

// 0x88790: a release over a cell selects it, unless the content is still moving
void TableView::touchFinish(ax::PointerEvent* touch)
{
	if (touch == m_beginTouch)
	{
		auto location = glLocation(touch);
		TableViewCell* found = nullptr;
		if (m_cellArray && m_cellArray->count())
		{
			for (unsigned int i = 0; i < m_cellArray->count(); i++)
			{
				auto cell = cellAt(m_cellArray, i);
				if (!cell)
					continue;
				auto local = cell->convertToNodeSpace(location);
				ax::Rect box(0.f, 0.f, cell->getContentSize().width, cell->getContentSize().height);
				if (box.containsPoint(local))
				{
					found = cell;
					break;
				}
			}
		}
		m_touchedCell = found;
		if (found && m_tableDelegate && !m_notAtEndOfScroll)
			m_tableDelegate->didSelectRowAtIndexPath(found->m_indexPath, this);
	}
	m_checkLocation = ax::Vec2(0.f, 0.f);
	m_beginLocation = m_checkLocation;
	m_touchMoved = false;
}
#endif
