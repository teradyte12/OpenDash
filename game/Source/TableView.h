#pragma once
// GD's TableView and its delegates (2.2091), for Geode translation units (see CCScrollLayerExt.h)
#ifndef OD_GEODE
#    error "TableView.h is for Geode translation units"
#endif
#include "CCScrollLayerExt.h"
#include "TableViewCell.h"

class TableView;
enum class TableViewCellEditingStyle;
enum class CellAction;

// GD TableViewDelegate: a TableView's m_tableDelegate (cell heights, display and selection)
class TableViewDelegate
{
public:
	virtual void willTweenToIndexPath(CCIndexPath& indexPath, TableViewCell* cell, TableView* tableView) {}
	virtual void didEndTweenToIndexPath(CCIndexPath& indexPath, TableView* tableView) {}
	virtual void TableViewWillDisplayCellForRowAtIndexPath(CCIndexPath& indexPath, TableViewCell* cell,
	                                                       TableView* tableView) {}
	virtual void TableViewDidDisplayCellForRowAtIndexPath(CCIndexPath& indexPath, TableViewCell* cell,
	                                                      TableView* tableView) {}
	virtual void TableViewWillReloadCellForRowAtIndexPath(CCIndexPath& indexPath, TableViewCell* cell,
	                                                      TableView* tableView) {}
	virtual float cellHeightForRowAtIndexPath(CCIndexPath& indexPath, TableView* tableView) { return 0; }
	virtual void didSelectRowAtIndexPath(CCIndexPath& indexPath, TableView* tableView) {}

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/TableViewDelegate.inc>
#endif
};

// GD TableViewDataSource: a TableView's m_dataSource (row counts and the cells)
class TableViewDataSource
{
public:
	virtual int numberOfRowsInSection(unsigned int section, TableView* tableView) { return 0; }
	virtual unsigned int numberOfSectionsInTableView(TableView* tableView) { return 1; }
	virtual void TableViewCommitCellEditingStyleForRowAtIndexPath(TableView* tableView, TableViewCellEditingStyle style,
	                                                              CCIndexPath& indexPath) {}
	virtual TableViewCell* cellForRowAtIndexPath(CCIndexPath& indexPath, TableView* tableView) { return nullptr; }

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/TableViewDataSource.inc>
#endif
};

// GD TableViewCellDelegate: what a list's cells ask the screen that owns them (TableView m_cellDelegate)
class TableViewCellDelegate
{
public:
	virtual bool cellPerformedAction(TableViewCell* cell, int listType, CellAction action, ax::Node* parent)
	{
		return false;
	}
	virtual int getSelectedCellIdx() { return 0; }
	virtual int getSelectedCellCustomIdx() { return 0; }
	virtual bool allowsCustomSFXActions() { return false; }
	virtual bool isCustomIDSelected(int id) { return false; }
	virtual bool inCustomSFXTree() { return false; }
	virtual bool showsSFXInfoButton() { return false; }
	virtual bool shouldSnapToSelected() { return true; }
	virtual int getCellDelegateType() { return 0; }

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/TableViewCellDelegate.inc>
#endif
};

// GD TableView (2.2091; its constructor is inlined into BoomListView::init 0x3f760): a CCScrollLayerExt whose
// content layer holds a TableViewCell per row, from its m_dataSource, laid out top down at the heights
// m_tableDelegate gives
class TableView : public CCScrollLayerExt, public CCScrollLayerExtDelegate
{
public:
	TableView(ax::Rect rect);
	~TableView() override;
	static TableView* create(TableViewDelegate* tvd, TableViewDataSource* tvds, TableViewCellDelegate* tvcd,
	                         ax::Rect rect);

	bool ccTouchBegan(ax::PointerEvent* touch, ax::Event* event) override;
	void ccTouchMoved(ax::PointerEvent* touch, ax::Event* event) override;
	void ccTouchEnded(ax::PointerEvent* touch, ax::Event* event) override;
	void ccTouchCancelled(ax::PointerEvent* touch, ax::Event* event) override;
	void onEnter() override { ax::Layer::onEnter(); }   // 0x5bcf0 (CCLayer::onEnter)
	void onExit() override { ax::Layer::onExit(); }     // 0x88210 (CCLayer::onExit)
	void registerWithTouchDispatcher() override;
	bool scrollWheel(float y, float x) override;
	void scrllViewWillBeginDecelerating(CCScrollLayerExt* layer) override {}
	void scrollViewDidEndDecelerating(CCScrollLayerExt* layer) override {}
	void scrollViewTouchMoving(CCScrollLayerExt* layer) override {}
	void scrollViewDidEndMoving(CCScrollLayerExt* layer) override {}

	void cancelAndStoleTouch(ax::PointerEvent* touch, ax::Event* event);
	TableViewCell* cellForRowAtIndexPath(CCIndexPath& path);
	TableViewCell* cellForTouch(ax::PointerEvent* touch);
	int checkBoundaryOfCell(TableViewCell* cell);
	int checkBoundaryOfCell(ax::Vec2& position, float height);
	void checkBoundaryOfContent(float dt);
	void checkFirstCell(TableViewCell* cell);
	void checkLastCell(TableViewCell* cell);
	void claimTouch(ax::PointerEvent* touch);
	void deleteTableViewCell(TableViewCell* cell);
	bool dequeueReusableCellWithIdentifier(char const* identifier);
	bool isDuplicateIndexPath(CCIndexPath& path);
	bool isDuplicateInVisibleCellArray(CCIndexPath* path);
	void reloadData();
	bool removeIndexPathFromPathAddedArray(CCIndexPath& path);
	void scrollToIndexPath(CCIndexPath& path);
	void touchFinish(ax::PointerEvent* touch);

	bool m_scheduled = false;
	ax::PointerEvent* m_beginTouch = nullptr;
	ax::Vec2 m_beginLocation;
	ax::Vec2 m_lastCellPos;
	ax::Vec2 m_checkLocation;
	TableViewCell* m_touchedCell = nullptr;
	bool m_touchMoved = false;
	bool m_isTouch = false;
	cocos2d::CCArray* m_cellArray = nullptr;
	cocos2d::CCArray* m_cellRemovedArray = nullptr;
	cocos2d::CCArray* m_indexPathArray = nullptr;
	TableViewDelegate* m_tableDelegate = nullptr;
	TableViewDataSource* m_dataSource = nullptr;
	TableViewCellDelegate* m_cellDelegate = nullptr;
	bool m_unused2 = false;
	void* m_unused3 = nullptr;
	int m_unused4 = 0;
	float m_touchLastY = 0.f;
	bool m_cancellingTouches = false;
	bool m_idk2 = false;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/TableView.inc>
#endif
};
