#pragma once
// GD's CustomListView (2.2091), for Geode translation units (see CCScrollLayerExt.h)
#ifndef OD_GEODE
#    error "CustomListView.h is for Geode translation units"
#endif
#include "BoomListView.h"

// GD CustomListView (create 0x144910): a BoomListView whose cells and row heights follow its BoomListType
class CustomListView : public BoomListView
{
public:
	CustomListView();
	static CustomListView* create(cocos2d::CCArray* entries, BoomListType type, float height, float width);
	static CustomListView* create(cocos2d::CCArray* entries, TableViewCellDelegate* delegate, float height, float width,
	                              int page, BoomListType type, float y);
	static float getCellHeight(BoomListType type);

	void setupList(float yOffset) override;
	TableViewCell* getListCell(char const* identifier) override;
	void loadCell(TableViewCell* cell, int index) override;
	void reloadAll();

	int m_cellMode = 0;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/CustomListView.inc>
#endif
};
