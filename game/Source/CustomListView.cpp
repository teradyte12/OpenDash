// Built into the Geode runtime (Geode translation unit); empty in OpenDash's own target. See CCScrollLayerExt.h.
#ifdef OD_GEODE
#include <cmath>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/CustomListView.hpp>
#include <Geode/binding/TableView.hpp>
#include <Geode/binding/LevelCell.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>

namespace
{
// GameManager +0x3e4: the level a level list scrolls to (LevelInfoLayer::init 0x41be90 / EditLevelLayer::init
// 0x1784a0 set it, CreatorLayer::init and the browser's page changes clear it). OpenDash has no such field yet: 0
int levelToScrollTo()
{
	return 0;
}

// the row colour of most list types (CustomListView::loadCell 0x145a40)
void setRowColor(TableViewCell* cell, int index)
{
	cell->m_backgroundLayer->setColor((index & 1) ? ax::Color32(194, 114, 62) : ax::Color32(161, 88, 44));
	cell->m_backgroundLayer->setOpacity(255);
}
}  // namespace

CustomListView::CustomListView()
{
	m_cellMode = 0;
}

CustomListView* CustomListView::create(cocos2d::CCArray* entries, BoomListType type, float height, float width)
{
	return CustomListView::create(entries, nullptr, height, width, 0, type, 0.f);
}

// 0x144910
CustomListView* CustomListView::create(cocos2d::CCArray* entries, TableViewCellDelegate* delegate, float height,
                                       float width, int page, BoomListType type, float y)
{
	auto ret = new CustomListView();
	if (ret->init(entries, delegate, height, width, page, type, y))
	{
		ret->autorelease();
		return ret;
	}
	delete ret;
	return nullptr;
}

// 0x145920
float CustomListView::getCellHeight(BoomListType type)
{
	switch (static_cast<int>(type))
	{
	case 2:
	case 16:
	case 18:
	case 19:
	case 20:
	case 36:
	case 38:
	case 40:
		return 40.f;
	case 3:
	case 6:
		return 80.f;
	case 5:
		return 70.f;
	case 7:
	case 8:
		return 36.f;
	case 10:
		return 94.f;
	case 11:
	case 12:
	case 21:
	case 23:
		return 60.f;
	case 13:
	case 14:
		return 100.f;
	case 17:
	case 26:
	case 29:
	case 37:
		return 50.f;
	case 22:
		return 20.f;
	case 24:
		return 25.f;
	case 31:
		return 21.5f;
	case 32:
		return 24.f;
	case 33:
		return 28.f;
	case 34:
	case 35:
		return 42.f;
	default:
		return 90.f;
	}
}

// 0x146240: row height and scroll limits by type, then the content at the top (or back where it was, or at the
// selected row)
void CustomListView::setupList(float yOffset)
{
	const int type = static_cast<int>(m_type);
	m_itemSeparation = getCellHeight(m_type);
	if (m_height > (float)(int)m_entries->count() * m_itemSeparation)
	{
		m_locked = true;
		m_tableView->setTouchEnabled(false);
		m_tableView->setMouseEnabled(false);
		m_tableView->setKeyboardEnabled(false);
	}
	float limitTop = 0.f;
	float limitBottom = 2.f;
	switch (type)
	{
	case 3:
	case 13:
	case 14:
		limitTop = 2.f;
		break;
	case 4:
	case 5:
	case 12:
	case 17:
	case 18:
	case 21:
	case 22:
	case 23:
	case 24:
	case 25:
	case 26:
	case 27:
	case 28:
	case 29:
	case 31:
	case 33:
	case 34:
	case 35:
	case 38:
	case 39:
		if (m_entries)
			limitTop = (float)(int)m_entries->count() * 0.5f;
		break;
	case 6:
	case 7:
	case 8:
	case 15:
	case 19:
	case 32:
		if (m_entries)
			limitTop = (float)(int)m_entries->count() * 0.5f - 1.f;
		else
			limitTop = 1.f;
		break;
	case 10:
		limitTop = -6.f;
		limitBottom = 10.f;
		break;
	case 16:
	case 36:
	case 37:
	case 40:
		if (m_entries)
			limitTop = (float)(int)m_entries->count() * 0.5f - 2.f;
		break;
	default:
		break;
	}
	m_tableView->reloadData();
	m_tableView->m_scrollLimitTop = limitTop;
	m_tableView->m_scrollLimitBottom = limitBottom;

	auto toTop = [this] {
		if (m_entries->count() == 1)
			m_tableView->moveToTopWithOffset(m_itemSeparation);
		else
			m_tableView->moveToTop();
	};
	switch (type)
	{
	case 4:
	case 5:
	case 26:
	case 29:
	{
		if (restoreListOffset(yOffset))
			return;
		int id = levelToScrollTo();
		if (!id)
		{
			toTop();
			return;
		}
		// the row of that level (GD also matches the level's m_M_ID, which OpenDash's levels do not have)
		int before = -1;
		bool found = false;
		for (unsigned int i = 0; i < m_entries->count(); i++)
		{
			auto level = static_cast<GJGameLevel*>(m_entries->objectAtIndex(i));
			if (level->_levelID == id)
			{
				found = true;
				break;
			}
			before++;
		}
		toTop();
		if (!found || m_entries->count() == 1)
			return;
		float sep = m_itemSeparation;
		float half = m_height * 0.5f;
		if (!((float)before * sep > half))
			return;
		float y = ((float)(before + 2) * sep - half - sep * 0.5f) + m_tableView->m_contentLayer->getPosition().y;
		y = std::fminf(m_tableView->m_scrollLimitBottom, y);
		m_tableView->m_contentLayer->setPosition(ax::Vec2(m_tableView->m_contentLayer->getPosition().x, y));
		m_tableView->doConstraintContent(false);
		return;
	}
	case 25:
	case 27:
		// GameManager +0x3e8 (the list to scroll to) is not in OpenDash: 0, the top
		if (restoreListOffset(yOffset))
			return;
		toTop();
		return;
	case 12:
	case 18:
	case 21:
	case 22:
		// GD then scrolls to the current user's score (12 / 18) or the selected sound (21 / 22): those entries'
		// classes are not ported, so the list stays at the top
		toTop();
		return;
	case 33:
	{
		toTop();
		auto delegate = m_tableView->m_cellDelegate;
		if (!delegate || !delegate->shouldSnapToSelected())
			return;
		int selected = delegate->getSelectedCellIdx();
		if (selected <= 0 || m_entries->count() <= 1)
			return;
		float sep = m_itemSeparation;
		float half = m_height * 0.5f;
		if (!((float)selected * sep > half))
			return;
		float y = ((float)(selected + 1) * sep - half - sep * 0.5f) + m_tableView->m_contentLayer->getPosition().y;
		m_tableView->m_contentLayer->setPosition(ax::Vec2(m_tableView->m_contentLayer->getPosition().x, y));
		m_tableView->doConstraintContent(false);
		return;
	}
	case 34:
	case 35:
	case 36:
	case 40:
		if (restoreListOffset(yOffset))
			return;
		toTop();
		return;
	case 2:
	case 3:
	case 6:
	case 7:
	case 8:
	case 10:
	case 11:
	case 13:
	case 14:
	case 15:
	case 16:
	case 17:
	case 19:
	case 20:
	case 23:
	case 24:
	case 28:
	case 31:
	case 32:
	case 37:
	case 38:
	case 39:
		toTop();
		return;
	default:
		if (type == 10)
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
		toTop();
		return;
	}
}

// 0x144a40: the cell of the list's type, m_width x getCellHeight(type). Only LevelCell has an OpenDash port; the
// other types get a bare TableViewCell
TableViewCell* CustomListView::getListCell(char const* identifier)
{
	float height = getCellHeight(m_type);
	switch (static_cast<int>(m_type))
	{
	case 4:
	case 5:
		return new LevelCell(identifier, m_width, height);
	case 26:
	case 29:
	{
		auto cell = new LevelCell(identifier, m_width, height);
		cell->_compactView = true;
		return cell;
	}
	case 37:
	{
		auto cell = new LevelCell(identifier, m_width, height);
		cell->_compactView = true;
		cell->_compactNoIndex = true;
		cell->_pickerMode = true;   // m_isShareLevel
		return cell;
	}
	default:
		return new TableViewCell(identifier, m_width, height);
	}
}

// 0x145a40: the cell's content from entries[index], then the row colour. Only level rows are ported
void CustomListView::loadCell(TableViewCell* cell, int index)
{
	switch (static_cast<int>(m_type))
	{
	case 4:
	case 5:
	case 26:
	case 29:
	case 37:
		static_cast<LevelCell*>(cell)->loadFromLevel(static_cast<GJGameLevel*>(m_entries->objectAtIndex(index)));
		setRowColor(cell, index);
		break;
	default:
		break;
	}
}

// 0x146ac0: the visible cells catch up with their entries. Only the level rows (4 / 5: the check box follows the
// level's selection) are ported; GD's other types (map packs, comments, songs, sounds, options, compact level rows'
// updateCellMode, ...) refresh cells OpenDash does not have
void CustomListView::reloadAll()
{
	if (!m_tableView || !m_tableView->m_cellArray)
		return;
	auto cells = m_tableView->m_cellArray;
	switch (static_cast<int>(m_type))
	{
	case 4:
	case 5:
		for (unsigned int i = 0; i < cells->count(); i++)
		{
			auto cell = static_cast<LevelCell*>(cells->objectAtIndex(i));
			if (!cell)
				break;
			if (cell->m_level && cell->_toggler)
				cell->_toggler->toggle(cell->m_level->_selected);
		}
		break;
	default:
		break;
	}
}
#endif
