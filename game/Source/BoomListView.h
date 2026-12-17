#pragma once
// GD's BoomListView (2.2091), for Geode translation units (see CCScrollLayerExt.h)
#ifndef OD_GEODE
#    error "BoomListView.h is for Geode translation units"
#endif
#include "TableView.h"

enum class BoomListType;

// GD BoomListView (constructor 0x3f5d0, init 0x3f760): a TableView of m_entries, one cell a row, m_itemSeparation
// high; it is the table's delegate and data source
class BoomListView : public ax::Layer, public TableViewDelegate, public TableViewDataSource
{
public:
	BoomListView();
	~BoomListView() override;
	static BoomListView* create(cocos2d::CCArray* entries, TableViewCellDelegate* delegate, float height, float width,
	                            int page, BoomListType type, float y);

	void draw() override {}
	virtual void setupList(float yOffset);
	void TableViewWillDisplayCellForRowAtIndexPath(CCIndexPath& indexPath, TableViewCell* cell,
	                                               TableView* tableView) override {}
	float cellHeightForRowAtIndexPath(CCIndexPath& indexPath, TableView* tableView) override;
	void didSelectRowAtIndexPath(CCIndexPath& indexPath, TableView* tableView) override {}
	int numberOfRowsInSection(unsigned int section, TableView* tableView) override;
	unsigned int numberOfSectionsInTableView(TableView* tableView) override { return 1; }
	TableViewCell* cellForRowAtIndexPath(CCIndexPath& indexPath, TableView* tableView) override;
	void TableViewCommitCellEditingStyleForRowAtIndexPath(TableView* tableView, TableViewCellEditingStyle style,
	                                                      CCIndexPath& indexPath) override {}
	void TableViewWillReloadCellForRowAtIndexPath(CCIndexPath& indexPath, TableViewCell* cell,
	                                              TableView* tableView) override {}
	virtual TableViewCell* getListCell(char const* identifier);
	virtual void loadCell(TableViewCell* cell, int index);

	void addObjectToList(ax::Node* node);
	bool init(cocos2d::CCArray* entries, BoomListType type, float width, float height);
	bool init(cocos2d::CCArray* entries, TableViewCellDelegate* delegate, float height, float width, int page,
	          BoomListType type, float y);
	void lockList(bool locked);
	bool restoreListOffset(float offset);

	TableView* m_tableView = nullptr;
	cocos2d::CCArray* m_entries = nullptr;
	BoomListType m_type{};
	float m_height = 0.f;
	float m_width = 0.f;
	float m_itemSeparation = 0.f;
	int m_currentPage = 0;
	bool m_locked = false;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/BoomListView.inc>
#endif
};
