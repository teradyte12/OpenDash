#include "TableViewCell.h"
#include "axmol/math/Color.h"

CCIndexPath* CCIndexPath::CCIndexPathWithSectionRow(int section, int row)
{
	auto ret = new CCIndexPath();
	ret->m_row = row;
	ret->m_section = section;
	ret->autorelease();
	return ret;
}

// 0x89ab0. CCLayer's constructor: the anchor is ignored for the position, (0.5, 0.5)
TableViewCell::TableViewCell(char const* identifier, float width, float height)
{
	setIgnoreAnchorPointForPosition(true);
	setAnchorPoint({0.5f, 0.5f});
	m_width = width;
	m_height = height;
	m_backgroundLayer = ax::LayerColor::create(ax::Color32(0, 0, 0, 0), width, height);
	addChild(m_backgroundLayer, -1);
	m_mainLayer = ax::Layer::create();
	addChild(m_mainLayer);
	m_cellIdentifier = identifier;
	m_editable = false;
	m_tableView = nullptr;
}

// 0x89d10
TableViewCell::~TableViewCell()
{
	removeAllChildrenWithCleanup(true);
}
