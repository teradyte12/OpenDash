#pragma once
#include <string>
#include "axmol/2d/Layer.h"
#include "axmol/base/Object.h"

class TableView;
enum class BoomListType;

// GD CCIndexPath (2.2091, destructor 0x87770): a row of a TableView section
class CCIndexPath : public ax::Object
{
public:
	CCIndexPath() = default;
	static CCIndexPath* CCIndexPathWithSectionRow(int section, int row);

	int m_row = 0;
	int m_section = 0;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/CCIndexPath.inc>
#endif
};

// GD TableViewCell (2.2091, constructor 0x89ab0, destructor 0x89d10): one row of a TableView. m_backgroundLayer
// (z -1) and m_mainLayer hold its content; the TableView sets its size, anchor (0, 1) and m_indexPath.
class TableViewCell : public ax::Layer
{
public:
	TableViewCell(char const* identifier, float width, float height);
	~TableViewCell() override;

	// visible while it is inside its table's height (CCContentLayer::setPosition 0x46c80)
	void updateVisibility();

	ax::Node* m_deleteMenu = nullptr;
	TableView* m_tableView = nullptr;
	CCIndexPath m_indexPath;
	bool m_editable = false;
	std::string m_cellIdentifier;
	float m_width = 0.f;
	float m_height = 0.f;
	ax::LayerColor* m_backgroundLayer = nullptr;
	ax::Layer* m_mainLayer = nullptr;
	BoomListType m_listType{};

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/TableViewCell.inc>
#endif
};
