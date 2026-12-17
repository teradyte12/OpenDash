#pragma once

#include <memory>
#include <string>

#include "PopupLayer.h"

class GDTextInput;
class MenuItemSpriteExtra;
class MenuItemToggler;
namespace ax { class Label; class Menu; }

// OpenDash (not in GD): "Report a Bug", opened from the main menu. The player describes the problem; the report sends that
// text with OpenDash's version, the platform, the renderer's state (graphicsInfoText) and, when ticked, the last log lines
// (RecentLog.h). Nothing from the save or the account is sent. Laid out like GD's ShareCommentLayer (its 270-tall form).
class BugReportLayer : public PopupLayer
{
public:
	static BugReportLayer* create();
	bool init();
	~BugReportLayer() override;

	// what a report carries besides the player's text, as the alert behind the info button and the request show it
	static std::string systemInfo();

private:
	void onSend();
	void updateCount();
	void sent(int status);

	GDTextInput* _input = nullptr;
	ax::Label* _count = nullptr;
	MenuItemToggler* _attachLog = nullptr;
	MenuItemSpriteExtra* _sendBtn = nullptr;
	bool _sending = false;
	std::shared_ptr<bool> _alive;
};
