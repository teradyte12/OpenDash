#pragma once

#include "axmol/platform/Application.h"

namespace ax { class Scene; }

// The game's entry point on every platform: the render context, the window and design resolution, the first scene
// and the app's lifecycle events. Application is inherited privately so the Director is not reachable through it.
class AppDelegate : private ax::Application
{
public:
	AppDelegate() = default;
	~AppDelegate() override = default;

	void initContextAttrs() override;
	bool applicationDidFinishLaunching() override;
	void applicationDidEnterBackground() override;
	void applicationWillEnterForeground() override;
	static int applicationGetRefreshRate();   // the primary monitor's Hz on desktop, 60 elsewhere

	// The window mode GD's Video Options store: fullscreen = !gv 0025, borderless = gv 0170, the
	// windowed size from GameManager::resolutionForKey(_resolutionKey). Re-fits the design resolution.
	static void applyWindowSettings();
	static bool benchEnsureForeground();   // OPENDASH_BENCH_FULLSCREEN: bring the window to the front; true = it is in front
	static AX_DLL bool s_menuReady;                 // the main menu has been shown once (loading is over)
	// the window changed size: the current layout is held, scaled to fit, until it settles (WindowLayout)
	void applicationScreenSizeChanged(int newWidth, int newHeight) override;

	// GD's AppDelegate::m_runningScene: written by the scene() functions (LevelBrowserLayer::scene 0x3e1f40), never read
	ax::Scene* m_runningScene = nullptr;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/AppDelegate.inc>
#endif
};
