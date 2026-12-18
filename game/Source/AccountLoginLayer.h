#pragma once

#include <functional>
#include <memory>
#include <string>

#include "DropDownLayer.h"
#include "PopupLayer.h"

class GDTextInput;
class LoadingCircle;
class MenuItemSpriteExtra;

namespace ax
{
	class Label;
	class Menu;
}

// GD AccountLoginLayer (init :412673-412900, onSubmit :413352): Username / Password, Cancel / Login, Forgot buttons. Logs in with
// accounts/loginGJAccount.php ("udid=%s&userName=%s&gjp2=%s&secret=Wmfv3899gc9", PC 0x200c50).
class AccountLoginLayer : public PopupLayer
{
public:
	void smokeSetPassword(const std::string& p);   // smoke screens only
	static AccountLoginLayer* create(const std::string& username = "", std::function<void()> onLoggedIn = nullptr);
	void close() override;
	~AccountLoginLayer() override;

private:
	bool initLayer(const std::string& username);
	void onSubmit();
	void updateLabel(int code);
	void resetLabels();
	void toggleUI(bool on);

	GDTextInput* _user = nullptr;
	GDTextInput* _pass = nullptr;
	ax::Label* _userLabel = nullptr;
	ax::Label* _passLabel = nullptr;
	ax::Menu* _menu = nullptr;
	LoadingCircle* _loading = nullptr;
	std::function<void()> _onLoggedIn;
	std::shared_ptr<bool> _alive;
};

// GD AccountLayer (customSetup :409331-409551, updatePage :409192): the "Account" drop-down from the
// options - status, Log in / Register / Help when logged out, Save / Load / More when logged in.
class AccountLayer : public DropDownLayer
{
public:
	static AccountLayer* create();

protected:
	void customSetup() override;
	void layerHidden() override;

private:
	void updatePage();
	void onMore();
	bool _openHelp = false;   // m_accountHelpRelated
	// GD AccountLayer load ("sync") flow (:408816-410054). Backup ("Save") is NOT ported.
	void onSync();
	void doSync();
	void showLoadingUI();
	void hideLoadingUI();
	void syncAccountFinished();
	void syncAccountFailed(int error, int code);
	std::shared_ptr<bool> _alive;
	class GDMenu* _menu = nullptr;
	LoadingCircle* _loadingCircle = nullptr;
	ax::Label* _status = nullptr;
	class TextArea* _detail = nullptr;
	MenuItemSpriteExtra* _login = nullptr;
	MenuItemSpriteExtra* _register = nullptr;
	MenuItemSpriteExtra* _save = nullptr;
	MenuItemSpriteExtra* _load = nullptr;
	MenuItemSpriteExtra* _help = nullptr;
	MenuItemSpriteExtra* _more = nullptr;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/AccountLayer.inc>
#endif
};

// GD AccountHelpLayer (2.2091 0x94ce0-0x95920): "Account Help", opened by AccountLayer's More; closing it reopens
// AccountLayer
class AccountHelpLayer : public DropDownLayer
{
public:
	static AccountHelpLayer* create();

protected:
	void customSetup() override;
	void layerHidden() override;

private:
	void updatePage();
	void onReLogin();
	void onAccountManagement();
	void onUnlink();
	void onUnlinkConfirmed();
	void onDeleteConfirmed();
	class GDMenu* _menu = nullptr;
	ax::Label* _loginStatus = nullptr;
	class TextArea* _textArea = nullptr;
	MenuItemSpriteExtra* _unlinkButton = nullptr;
};
