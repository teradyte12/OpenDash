#include "BugReportLayer.h"

#include "AlertLayer.h"
#include "ButtonSprite.h"
#include "GDMenu.h"
#include "GDTextInput.h"
#include "InfoAlertButton.h"
#include "MenuItemSpriteExtra.h"
#include "MenuItemToggler.h"
#include "ODEnv.h"
#include "TextArea.h"
#include "VideoOptionsLayer.h"
#include "GameToolbox/RecentLog.h"
#include "GameToolbox/getTextureString.h"
#include "GameToolbox/network.h"
#include <fmt/format.h>
#include "axmol/2d/Label.h"
#include "axmol/2d/Sprite.h"
#include "axmol/base/Director.h"
#include "axmol/base/Utils.h"
#include "axmol/network/HttpClient.h"
#include "axmol/ui/Scale9Sprite.h"

USING_NS_AX;

#ifndef OPENDASH_VERSION
#define OPENDASH_VERSION "?"
#endif
#ifndef OPENDASH_COMMIT
#define OPENDASH_COMMIT ""
#endif

namespace
{
	constexpr int kCharLimit = 1000;
	constexpr int kMinChars = 10;

	// where reports go: the web build asks its own page's server, the others opendashweb.com (OPENDASH_REPORT_URL overrides)
	std::string reportUrl()
	{
		if (const char* e = odGetenv("OPENDASH_REPORT_URL"); e && *e)
			return e;
#ifdef __EMSCRIPTEN__
		return "/api/report";
#else
		return "https://opendashweb.com/api/report";
#endif
	}

	const char* platformName()
	{
#if defined(__EMSCRIPTEN__)
		return "web";
#elif defined(__ANDROID__)
		return "android";
#elif defined(_WIN32)
		return "windows";
#elif defined(__APPLE__)
		return "macos";
#elif defined(__linux__)
		return "linux";
#else
		return "other";
#endif
	}

	// alert text without its colour tags (<cg>, </c>...)
	std::string plainText(std::string_view s)
	{
		std::string out;
		out.reserve(s.size());
		for (size_t i = 0; i < s.size(); ++i)
		{
			if (s[i] == '<')
			{
				const size_t close = s.find('>', i);
				if (close != std::string_view::npos && close - i <= 3 && (s[i + 1] == 'c' || s[i + 1] == '/'))
				{
					i = close;
					continue;
				}
			}
			out += s[i];
		}
		return out;
	}

	size_t codePoints(const std::string& s)
	{
		size_t n = 0;
		for (unsigned char ch : s)
			if ((ch & 0xc0) != 0x80)
				++n;
		return n;
	}
}

BugReportLayer* BugReportLayer::create()
{
	auto ret = new BugReportLayer();
	if (ret && ret->init())
	{
		ret->autorelease();
		return ret;
	}
	AX_SAFE_DELETE(ret);
	return nullptr;
}

BugReportLayer::~BugReportLayer()
{
	if (_alive)
		*_alive = false;
}

std::string BugReportLayer::systemInfo()
{
	std::string commit = OPENDASH_COMMIT;
	return fmt::format("OpenDash {}{}\nPlatform: {}\n{}", OPENDASH_VERSION, commit.empty() ? "" : " (" + commit + ")",
		platformName(), plainText(graphicsInfoText()));
}

bool BugReportLayer::init()
{
	if (!PopupLayer::init())
		return false;
	_alive = std::make_shared<bool>(true);

	const auto winSize = Director::getInstance()->getVisibleSize();
	const Vec2 c{winSize.width * 0.5f, winSize.height * 0.5f};
	const float panelW = 400.f, panelH = 270.f;
	const float top = c.y + panelH * 0.5f, bottom = c.y - panelH * 0.5f;

	auto bg = ui::Scale9Sprite::create(GameToolbox::getTextureString("GJ_square01.png"), Rect(0, 0, 80, 80));
	bg->setContentSize({panelW, panelH});
	bg->setPosition(c);
	_mainLayer->addChild(bg, -1);

	auto title = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), "Report a Bug");
	title->setPosition({c.x, top - 16.f});
	title->setScale(0.6f);
	_mainLayer->addChild(title);

	auto menu = GDMenu::create();
	_mainLayer->addChild(menu, 10);
	auto placeAt = [&](Node* item, Vec2 at) { item->setPosition(menu->convertToNodeSpace(_mainLayer->convertToWorldSpace(at))); };

	// what is sent, behind GD's info icon in the corner
	auto info = InfoAlertButton::create("What is sent",
		"Your <cg>description</c>, OpenDash's <cy>version</c>, your <cy>platform</c> and <cy>graphics</c> details and, "
		"when ticked, the game's <cy>recent log</c> (folders are shortened, account keys are hidden).\n"
		"Nothing from your <cr>save</c> or your <cr>account</c> is sent, and your IP address is not stored.", 1.f);
	menu->addChild(info);
	placeAt(info, {(c.x - panelW * 0.5f) + 4.f, top - 4.f});

	// remaining characters, top right
	_count = Label::createWithBMFont(GameToolbox::getTextureString("chatFont.fnt"), std::to_string(kCharLimit));
	_count->setAnchorPoint({1.f, 0.5f});
	_count->setPosition({(c.x + panelW * 0.5f) - 10.f, top - 14.f});
	_mainLayer->addChild(_count);

	// text box: square02b_001, black at opacity 100, 360 x 150
	const float boxH = 150.f;
	const Vec2 boxPos{c.x, c.y + 20.f};
	auto box = ui::Scale9Sprite::create(GameToolbox::getTextureString("square02b_001.png"), Rect(0, 0, 80, 80));
	box->setContentSize({360.f, boxH});
	box->setColor(Color32(0, 0, 0, 255));
	box->setOpacity(100);
	box->setPosition(boxPos);
	_mainLayer->addChild(box, 1);

	_input = GDTextInput::create(360.f, boxH - 10.f, "What happened? What did you expect? How can it be made to happen again?",
		"chatFont.fnt");
	_input->setAllowedChars("");
	_input->setUnicodeFilter(true);
	_input->setCharLimit(kCharLimit);
	if (auto area = TextArea::create("", "chatFont.fnt", 1.f, 340.f, {0.5f, 0.5f}, 20.f, true, 0))
	{
		area->setGDTextAreaLayout(true);
		_input->addTextArea(area);
	}
	_input->setTextAreaMaxHeight(boxH - 16.f);
	_input->setLabelPlaceholderColor(Color32(200, 200, 200, 255));
	_input->setPosition(boxPos);
	_mainLayer->addChild(_input, 20);
	_input->onTextChanged = [this](GDTextInput*) { updateCount(); };

	// "Attach the game log": GD's check box (0.6) under the text box, on by default
	auto on = Sprite::createWithSpriteFrameName("GJ_checkOn_001.png");
	auto off = Sprite::createWithSpriteFrameName("GJ_checkOff_001.png");
	on->setScale(0.6f);
	off->setScale(0.6f);
	_attachLog = MenuItemToggler::create(off, on, nullptr);
	_attachLog->toggle(true);
	_attachLog->setSizeMult(1.5f);
	menu->addChild(_attachLog);
	const Vec2 checkAt{(c.x - 180.f) + 12.f, c.y - 76.f};
	placeAt(_attachLog, checkAt);
	auto checkLabel = Label::createWithBMFont(GameToolbox::getTextureString("chatFont.fnt"), "Attach the game's recent log");
	checkLabel->setAnchorPoint({0.f, 0.5f});
	checkLabel->setScale(0.8f);
	checkLabel->setPosition(checkAt + Vec2(on->getContentSize().width * 0.5f * 0.6f + 6.f, 0.f));
	_mainLayer->addChild(checkLabel);

	// Cancel / Send, 15 apart at (c.x, bottom + 24)
	auto cancelBtn = MenuItemSpriteExtra::create(ButtonSprite::create("Cancel", 0, 0, 1.f), [this](Node*) { close(); });
	_sendBtn = MenuItemSpriteExtra::create(ButtonSprite::create("Send", 0, 0, 1.f), [this](Node*) { onSend(); });
	menu->addChild(cancelBtn);
	menu->addChild(_sendBtn);
	{
		const float w0 = cancelBtn->getContentSize().width, w1 = _sendBtn->getContentSize().width;
		const float total = w0 + w1 + 15.f;
		placeAt(cancelBtn, {c.x - total * 0.5f + w0 * 0.5f, bottom + 24.f});
		placeAt(_sendBtn, {c.x + total * 0.5f - w1 * 0.5f, bottom + 24.f});
	}
	updateCount();
	return true;
}

void BugReportLayer::updateCount()
{
	const int left = kCharLimit - static_cast<int>(codePoints(_input ? _input->getString() : std::string()));
	_count->setString(std::to_string(left));
	_count->setColor(left < kCharLimit / 10 ? Color32(255, 0, 0, 255) : Color32(0, 0, 0, 255));
	_count->setOpacity(left < kCharLimit * 3 / 10 ? 255 : 125);
}

void BugReportLayer::onSend()
{
	if (_sending)
		return;
	_input->detach();
	std::string text = _input->getString();
	while (!text.empty() && (text.back() == ' ' || text.back() == '\n'))
		text.pop_back();
	if (codePoints(text) < kMinChars)
	{
		AlertLayer::create("Report a Bug", "Please <cy>describe</c> the bug in a few words first.", "OK", 300.f, nullptr)->show();
		return;
	}
	std::string log;
	if (_attachLog->isToggled())
		for (const auto& line : GameToolbox::recentLog())
			log += line + "\n";

	const std::string post = fmt::format("text={}&version={}&commit={}&platform={}&system={}&log={}",
		ax::utils::urlEncode(text), ax::utils::urlEncode(OPENDASH_VERSION), ax::utils::urlEncode(OPENDASH_COMMIT),
		ax::utils::urlEncode(platformName()), ax::utils::urlEncode(systemInfo()), ax::utils::urlEncode(log));
	_sending = true;
	_sendBtn->setEnabled(false);
	_sendBtn->setOpacity(150);
	auto alive = _alive;
	GameToolbox::executeHttpRequest(reportUrl(), post, network::HttpRequest::Type::POST,
		[this, alive](network::HttpClient*, network::HttpResponse* response) {
			if (!*alive)
				return;
			sent(response ? static_cast<int>(response->getResponseCode()) : 0);
		});
}

void BugReportLayer::sent(int status)
{
	_sending = false;
	_sendBtn->setEnabled(true);
	_sendBtn->setOpacity(255);
	if (status == 200)
	{
		AlertLayer::create("Thank you!", "Your report was <cg>sent</c>.", "OK", 300.f, nullptr)->show();
		close();
		return;
	}
	const std::string why = status == 429 ? "Too many reports were sent from here. Please try again <cy>later</c>."
		: status == 0 ? "Could not reach the server. Check your <cy>connection</c> and try again."
		: fmt::format("The server answered <cr>{}</c>. Please try again later.", status);
	AlertLayer::create("Not sent", why, "OK", 320.f, nullptr)->show();
}
