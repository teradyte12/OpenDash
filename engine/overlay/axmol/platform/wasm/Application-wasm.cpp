/****************************************************************************
Copyright (c) 2011      Laschweinski
Copyright (c) 2013-2016 Chukong Technologies Inc.
Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.
Copyright (c) 2019-present Axmol Engine contributors (see AUTHORS.md).

https://axmol.dev/

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
****************************************************************************/

#include "axmol/platform/PlatformConfig.h"
#if AX_ENABLE_WGPU
#    include "axmol/rhi/webgpu/UtilsWGPU.h"
#    include "axmol/rhi/DriverContext.h"
#endif
#if AX_TARGET_PLATFORM == AX_PLATFORM_WASM

#    include "axmol/platform/wasm/Application-wasm.h"
#    include "axmol/platform/wasm/devtools-wasm.h"
#    include <unistd.h>
#    include <sys/time.h>
#    include <string>
#    include <algorithm>
#    include <cmath>
#    include "axmol/base/Director.h"
#    include "axmol/base/Utils.h"
#    include "axmol/platform/FileUtils.h"
#    include "axmol/platform/Device.h"
#    include "axmol/tlx/utility.hpp"
#    include <emscripten/emscripten.h>

extern void _axmolPerformFrameBoundaryTasks();

extern void axmol_wasm_app_exit();

namespace ax
{
static void onPageHidden(bool hidden);
}

extern "C" {
//
EMSCRIPTEN_KEEPALIVE void axmol_hdoc_visibilitychange(bool hidden)
{
    ax::onPageHidden(hidden);
    ax::CustomEvent event(hidden ? EVENT_COME_TO_BACKGROUND : EVENT_COME_TO_FOREGROUND);
    ax::Director::getInstance()->getEventDispatcher()->dispatchEvent(&event, true);
}

// webglcontextlost
EMSCRIPTEN_KEEPALIVE void axmol_webglcontextlost()
{
    AXLOGI("receive event: webglcontextlost");
}

// webglcontextrestored
EMSCRIPTEN_KEEPALIVE void axmol_webglcontextrestored()
{
    AXLOGI("receive event: webglcontextrestored");

    auto director = ax::Director::getInstance();
    axdrv->resetState();
    director->resetMatrixStack();
    ax::CustomEvent recreatedEvent(EVENT_RENDERER_RECREATED);
    director->getEventDispatcher()->dispatchEvent(&recreatedEvent, true);
    director->setRenderDefaults();
#    if AX_ENABLE_CONTEXT_LOSS_RECOVERY
    ax::VolatileTextureMgr::reloadAllTextures();
#    endif
}

EMSCRIPTEN_KEEPALIVE void axmol_dev_pause()
{
    ax::DevToolsImpl::getInstance()->pause();
}

EMSCRIPTEN_KEEPALIVE void axmol_dev_resume()
{
    ax::DevToolsImpl::getInstance()->resume();
}

EMSCRIPTEN_KEEPALIVE void axmol_dev_step()
{
    ax::DevToolsImpl::getInstance()->step();
}
}

namespace ax
{

static int64_t NANOSECONDSPERSECOND      = 1000000000LL;
static int64_t NANOSECONDSPERMICROSECOND = 1000000LL;
static int64_t FPS_CONTROL_THRESHOLD     = static_cast<int64_t>(1.0f / 1200.0f * NANOSECONDSPERSECOND);

static Director* __director;

static int s_targetFPS        = 0;    // 0 = follow browser refresh rate
// OpenDash: requestAnimationFrame by default ("Unlock FPS" lifts the 60 cap up to one frame per refresh)
static bool s_unlocked     = false;
static bool s_loopRunning  = false;
// OpenDash: "?uncapped" (or OPENDASH_WEB_UNCAPPED=1) + Unlock FPS, no V-sync: the loop runs on tasks, up to the FPS target
static bool s_uncappedSwitch = false;
static bool s_pageHidden     = false;
static bool s_immediate      = false;  // the loop runs on tasks
// (Director.cpp Draw Divide: on tasks every loop updates, only one per refresh draws - the browser shows no more, and
// drawing every loop flooded the GPU)
extern bool g_axDrawDivideActive;
extern bool g_axFrameWillDraw;
static bool wantImmediate()
{
    return s_uncappedSwitch && s_unlocked && !s_pageHidden && !Application::getContextAttrs().vsync;
}
static void applyLoopTiming()
{
    if (!s_loopRunning)
        return;
    s_immediate          = wantImmediate();
    g_axDrawDivideActive = s_immediate;
    g_axFrameWillDraw    = true;
    if (s_immediate)
    {
        // a count of the browser's refreshes, read by the loop to draw once per refresh
        EM_ASM({
            if (Module.odRafTicks === undefined) {
                Module.odRafTicks = 0;
                var tick = function(ts) { Module.odRafTicks++; Module.odRafTs = ts; requestAnimationFrame(tick); };
                requestAnimationFrame(tick);
            }
        });
        emscripten_set_main_loop_timing(EM_TIMING_SETIMMEDIATE, 0);
    }
    else
        emscripten_set_main_loop_timing(EM_TIMING_RAF, 1);
}
// a hidden page goes back to requestAnimationFrame, which the browser pauses
static void onPageHidden(bool hidden)
{
    s_pageHidden = hidden;
    applyLoopTiming();
}
static double s_lastFrameTime = 0.0;  // ms
static double s_accumulator   = 0.0;  // ms
// OpenDash frame pacing (requestAnimationFrame mode):
static double s_sinceRender   = 0.0;  // ms of game time since the last rendered frame (= the game's delta)
static double s_refreshMs     = 0.0;  // the display's refresh interval (running estimate)
static int s_refreshesWaited  = 0;    // whole-divisor pacing: refreshes since the last rendered frame

// OpenDash: the game clock is locked to the display. Every refresh advances it by a whole number of refresh intervals
// (a slow estimate), plus a small pull towards the real time it lags or leads by, which keeps it on the clock the music
// plays by. Raw refresh timestamps jitter by a fraction of a millisecond: fed straight in, they moved GD's 1/240 s step
// carry (getModifiedDelta) back and forth across a rounding boundary, so runs of frames advanced 0 or 2 steps instead of 1.
static double s_clockLag  = 0.0;  // ms: real time minus the game clock
static int s_estSamples   = 0;    // refresh intervals measured so far (the estimate settles faster at first)
static int s_longRun      = 0;    // intervals in a row much longer than the estimate (the display slowed down)

// (refreshes since the last frame, and the game time they are worth)
static double lockedAdvance(double delta, int& refreshes)
{
    if (s_refreshMs <= 0.0 || delta < 0.7 * s_refreshMs || (delta >= 1.5 * s_refreshMs && ++s_longRun >= 16))
    {
        // (first sample, a faster display, or a slower one for 16 intervals: start again from this interval). A run of
        // frames that each missed a refresh looks like a slower display; when the frames speed up again they land at
        // half that interval, so "faster" must catch a half (with its jitter), or every frame stays worth two refreshes
        s_refreshMs  = delta;
        s_longRun    = 0;
        s_estSamples = 1;
        s_clockLag   = 0.0;
    }
    else if (delta < 1.5 * s_refreshMs)
    {
        s_longRun = 0;
        ++s_estSamples;
        s_refreshMs += (delta - s_refreshMs) / std::min(s_estSamples, 256);
    }
    refreshes = std::max(1, (int)std::lround(delta / s_refreshMs));
    // the pull: 1/64 of the lag a refresh, at most a 50th of an interval; a lag past 4 intervals (a stall) is dropped
    s_clockLag += delta - refreshes * s_refreshMs;
    if (std::fabs(s_clockLag) > 4.0 * s_refreshMs)
        s_clockLag = 0.0;
    const double pull = std::clamp(s_clockLag / 64.0, -s_refreshMs / 50.0, s_refreshMs / 50.0);
    s_clockLag -= pull;
    return refreshes * s_refreshMs + pull;
}

// OpenDash: while a level steps, the game's hook gives its physics step and getModifiedDelta's carry, both in Director
// seconds (false: nothing steps)
bool (*g_axStepCarry)(double& stepSec, double& carrySec) = nullptr;

// OpenDash: a display whose refresh is a whole number of the game's steps (240 Hz = 1, 120 Hz = 2, 60 Hz = 4): every drawn
// frame takes exactly the steps its locked advance is worth, N, and its delta is set within the step's rounding so the
// game takes them. The locked clock's pull moves GD's carry; when a display a hair off the step rate brought the carry to
// a rounding edge, frames flipped between N-1 and N+1 steps for a while. Here a frame takes N +- 1 only once the steps
// handed out are a whole step ahead of or behind the locked clock.
static bool s_stepLock    = false;
static double s_stepLead  = 0.0;  // ms: the steps' time minus the locked clock

// (the steps the drawn frame's locked advance is worth, or -1: no lock; newLead = s_stepLead once the frame is drawn)
static int lockedSteps(double lockedMs, double& stepMs, double& carryMs, double& newLead)
{
    double stepS = 0.0, carryS = 0.0;
    if (!g_axStepCarry || s_refreshMs <= 0.0 || !g_axStepCarry(stepS, carryS) || stepS <= 0.0)
    {
        s_stepLock = false;
        return -1;
    }
    stepMs                  = stepS * 1000.0;
    carryMs                 = carryS * 1000.0;
    const double perRefresh = s_refreshMs / stepMs;
    const double perFrame   = lockedMs / stepMs;
    const long nr           = std::lround(perRefresh);
    const int n0            = (int)std::lround(perFrame);
    if (nr < 1 || n0 < 1 || std::fabs(perRefresh - nr) > 0.05 || std::fabs(perFrame - n0) > 0.05)
    {
        s_stepLock = false;
        return -1;
    }
    if (!s_stepLock)
    {
        s_stepLock = true;
        s_stepLead = 0.0;
    }
    int n             = n0;
    const double lead = s_stepLead + n0 * stepMs - lockedMs;
    if (lead > stepMs)
        n = n0 - 1;
    else if (lead < -stepMs)
        n = n0 + 1;
    newLead = s_stepLead + n * stepMs - lockedMs;
    return n;
}

// (the delta nearest wantMs with which the game, at carry carryMs, takes exactly n steps: a tenth of a step clear of the
// rounding edges)
static double deltaForSteps(double wantMs, int n, double stepMs, double carryMs)
{
    return std::max(std::clamp(wantMs, (n - 0.4) * stepMs - carryMs, (n + 0.4) * stepMs - carryMs), 1e-3);
}

// "?uncapped": the game clock at the last refresh, the game time already handed to the game, the refresh's timestamp
static double s_dispClock  = 0.0;
static double s_fedClock   = 0.0;
static double s_lastRafTs  = 0.0;
static double s_lastLoopMs = 0.0;   // (the FPS target's interval counts from here)

static bool renderFrame(double sinceMs);

// a drawn frame in requestAnimationFrame mode: sinceMs of locked game time, in whole steps while those are locked
static bool renderLocked(double sinceMs)
{
    double stepMs = 0.0, carryMs = 0.0, newLead = 0.0;
    const int n = lockedSteps(sinceMs, stepMs, carryMs, newLead);
    if (n < 0)
        return renderFrame(sinceMs);
    if (!renderFrame(deltaForSteps(sinceMs, n, stepMs, carryMs)))
        return false;
    s_stepLead = newLead;
    return true;
}

// OpenDash: the frame time. In rAF mode use the refresh's own timestamp (document.timeline's current time equals it during
// the callback); performance.now() jitters by 0.1-2 ms.
static double frameNowMs()
{
    if (!s_immediate)
    {
        const double t = EM_ASM_DOUBLE({
            var t = document.timeline ? document.timeline.currentTime : null;
            return (typeof t === 'number' && t > 0) ? t : -1;
        });
        if (t > 0.0)
            return t;
    }
    return emscripten_get_now();
}

// on tasks ("?uncapped"): the loop runs as often as the FPS target allows and the game follows the real time between
// refreshes, but never past the game clock of the next refresh; the first loop after a refresh brings the game exactly to
// that refresh's locked clock and is the one frame drawn for it - every drawn frame covers the same game time
static bool s_drawPending = false;   // a refresh came since the last drawn frame
static void updateImmediate(double now)
{
    const double rafTs = EM_ASM_DOUBLE({ return Module.odRafTs || 0; });
    if (rafTs > s_lastRafTs)
    {
        if (s_lastRafTs <= 0.0 || rafTs - s_lastRafTs > 1000.0)
        {
            s_dispClock = s_fedClock;   // (first refresh or a long suspension: start the clock here)
            s_refreshMs = 0.0;
        }
        else
        {
            int refreshes = 1;
            s_dispClock += lockedAdvance(rafTs - s_lastRafTs, refreshes);
        }
        s_lastRafTs   = rafTs;
        s_drawPending = true;
    }
    const bool draw = s_drawPending;
    double target   = s_dispClock;
    if (!draw)
    {
        // between refreshes: at the FPS target's rate, up to 90% of the way to the next refresh's clock
        const double targetInterval = s_targetFPS > 0 ? 1000.0 / s_targetFPS : 0.0;
        if (now - s_lastLoopMs < targetInterval)
            return;
        if (s_refreshMs > 0.0)
            target += std::clamp(now - s_lastRafTs, 0.0, 0.9 * s_refreshMs);
    }
    const double d = target - s_fedClock;
    if (!draw && d <= 0.0)
        return;
    g_axFrameWillDraw = draw;
    // (a drawn frame with no game time left still needs a delta: renderFrame(0) would let Director measure its own)
    if (renderFrame(std::max(d, 1e-3)))
    {
        s_lastLoopMs  = now;
        s_fedClock    = std::max(target, s_fedClock);
        if (draw)
            s_drawPending = false;
    }
}

static void updateFrame()
{
    if (wantImmediate() != s_immediate)  // (Vertical Sync switched in the options)
        applyLoopTiming();
    double now = frameNowMs();  // current time in ms
    _axmolPerformFrameBoundaryTasks();  // Perform any pending frame boundary tasks before processing the next frame.

    // First frame: render immediately
    if (s_lastFrameTime <= 0.0) [[unlikely]]
    {
        renderFrame(0.0);
        s_lastFrameTime = now;
        s_lastLoopMs    = now;
        return;
    }

    if (s_immediate)
    {
        s_lastFrameTime = now;
        updateImmediate(now);
        return;
    }

    double delta    = now - s_lastFrameTime;
    if (delta <= 0.0) [[unlikely]]
        return;   // (no new refresh yet)
    s_lastFrameTime = now;

    // Protect against long suspension (e.g. tab inactive for seconds/minutes)
    if (delta > 1000.0) [[unlikely]]
    {
        s_accumulator     = 0.0;
        s_refreshesWaited = 0;
        s_refreshMs       = 0.0;
        s_stepLock        = false;
        s_sinceRender += delta;
        if (renderFrame(s_sinceRender)) s_sinceRender = 0.0;
        return;
    }

    int refreshes       = 1;
    const double locked = lockedAdvance(delta, refreshes);
    s_sinceRender += locked;

    // If targetFPS is 0, follow browser refresh rate directly. OpenDash: so does vertical sync (Video Options 0030), as in
    // GD's CCApplication::run (PC libcocos2d 0x75e30): the swap paces the loop and the frame-rate target is ignored.
    if (s_targetFPS <= 0 || Application::getContextAttrs().vsync)
    {
        if (renderLocked(s_sinceRender)) s_sinceRender = 0.0;
        return;
    }

    double targetInterval = 1000.0 / s_targetFPS;

    // requestAnimationFrame, capped at a target (GD's default 60; a target at or above the refresh rate renders every
    // refresh). A refresh rate that is (within 5%) a whole multiple of the target: exactly every k-th refresh (60 fps on
    // 60 / 120 / 240 Hz). The accumulator alone dropped a frame every few seconds when the display ran a hair faster.
    const int k = (int)std::lround(targetInterval / s_refreshMs);
    if (k >= 1 && std::fabs(k * s_refreshMs - targetInterval) <= 0.05 * targetInterval)
    {
        s_accumulator = 0.0;
        s_refreshesWaited += refreshes;
        if (s_refreshesWaited >= k && renderLocked(s_sinceRender))
        {
            s_sinceRender     = 0.0;
            s_refreshesWaited = 0;
        }
        return;
    }
    // otherwise (60 fps on 144 / 165 Hz) average the target: render on the refresh nearest each target time (up to half a
    // refresh early) - the 2- / 3-refresh cadence is the display's, and each frame's delta is the time it really covers
    s_refreshesWaited = 0;
    s_accumulator += locked;
    if (s_accumulator + 0.5 * s_refreshMs >= targetInterval && renderLocked(s_sinceRender))
    {
        s_sinceRender = 0.0;
        s_accumulator = std::clamp(s_accumulator - targetInterval, -targetInterval, targetInterval);
    }
}

// (false: skipped - the GPU is behind)
static bool renderFrame(double sinceMs)
{
#if AX_ENABLE_WGPU
    // (WebGPU: no GPU backpressure - wait for the GPU like a GL driver would, by skipping this turn of the loop)
    if (ax::rhi::wgpu::g_framesInFlight >= ax::rhi::wgpu::MAX_GPU_FRAMES_IN_FLIGHT && ax::rhi::DriverContext::isWebGPU())
    {
        static uint32_t s_gpuWaits = 0;   // (Module.odGpuWaits: loop turns spent waiting on the GPU)
        if ((++s_gpuWaits & 63) == 0)
            EM_ASM({ Module['odGpuWaits'] = $0 >>> 0; }, s_gpuWaits);
        return false;
    }
#endif
    auto director   = __director;
    auto renderView = director->getRenderView();

    // (the frame's delta = the frame time it covers; Director still applies setNextDeltaTimeZero / Smooth Fix / the
    // capture clock to it)
    if (sinceMs > 0.0)
        director->renderFrame(static_cast<float>(sinceMs / 1000.0));
    else
        director->renderFrame();
    renderView->pollEvents();

    if (renderView->windowShouldClose())
    {
        AXLOGI("shuting down axmol wasm app ...");
        emscripten_cancel_main_loop();  // Cancel current loop and set the cleanup one.

        if (renderView->isGfxContextReady())
        {
            director->end();
            director->renderFrame();
        }
        renderView->release();

        axmol_wasm_app_exit();
    }
    return true;
}

static void getCurrentLangISO2(char buf[16])
{
    // clang-format off
    EM_ASM_ARGS(
        {
            var lang = localStorage.getItem('localization_language');
            if (lang == null)
            {
                stringToUTF8(window.navigator.language.replace(/-.*/, ""), $0, 16);
            }
            else
            {
                stringToUTF8(lang, $0, 16);
            }
        },
        buf);
    // clang-format on
}

Application::Application()
{
    AX_ASSERT(!s_axmolApp);
    s_axmolApp = this;
}

Application::~Application()
{
    AX_ASSERT(this == s_axmolApp);
    s_axmolApp = nullptr;
}

int Application::run()
{
    initContextAttrs();
    // Initialize instance and axmol.
    if (!applicationDidFinishLaunching())
    {
        return 1;
    }

    __director = Director::getInstance();

    // Retain glview to avoid glview being released in the while loop
    __director->getRenderView()->retain();

    /*
    The JavaScript environment will call that function at a specified number
    of frames per second. If called on the main browser thread, setting 0 or
    a negative value as the fps will use the browser’s requestAnimationFrame mechanism
    o call the main loop function. This is HIGHLY recommended if you are doing rendering,
    as the browser’s requestAnimationFrame will make sure you render at a proper smooth rate
    that lines up properly with the browser and monitor.
    */
#    if AX_WASM_TIMING_USE_TIMEOUT
    emscripten_set_main_loop(updateFrame, s_targetFPS, false);
#    else
    emscripten_set_main_loop(updateFrame, -1, false);
    s_uncappedSwitch = EM_ASM_INT({
        var q = new URLSearchParams(location.search);
        return (q.has("uncapped") && q.get("uncapped") !== "0") || (typeof ENV !== "undefined" && ENV["OPENDASH_WEB_UNCAPPED"] === "1") ? 1 : 0;
    }) != 0;
    s_loopRunning = true;
    applyLoopTiming();
#    endif

    return 0;
}

void Application::setAnimationInterval(float interval)
{
    if (interval <= 0.0) [[unlikely]]
    {
        // 0 or negative means follow browser refresh rate
        s_targetFPS = 0;
        s_unlocked  = false;
        applyLoopTiming();
        return;
    }
    const auto desiredFPS = static_cast<int>(std::lround(1 / interval));
    const bool unlocked   = desiredFPS > 61;
    s_targetFPS           = std::clamp(desiredFPS, Device::MIN_REFRESH_RATE, unlocked ? 100000 : Device::MAX_REFRESH_RATE);
    if (unlocked != s_unlocked)
    {
        s_unlocked    = unlocked;
        s_accumulator = 0.0;
        applyLoopTiming();
    }
}

Application::Platform Application::getTargetPlatform()
{
    return Platform::Wasm;
}

std::string Application::getVersion()
{
    return "";
}

bool Application::openURL(std::string_view url)
{
    EM_ASM_ARGS({ window.open(UTF8ToString($0)); }, url.data());

    return true;
}

const char* Application::getCurrentLanguageCode()
{
    static char code[3]    = {0};
    char pLanguageName[16] = {0};
    getCurrentLangISO2(pLanguageName);
    tlx::strlcpy(code, pLanguageName);
    return code;
}

LanguageType Application::getCurrentLanguage()
{
    auto langCode = getCurrentLanguageCode();
    return utils::getLanguageTypeByISO2(langCode);
}

}  // namespace ax

#endif  // AX_TARGET_PLATFORM == AX_PLATFORM_WASM
