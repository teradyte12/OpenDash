// OpenDash: GD's cocos2d 2.2 ccHSVValue (RobTop's ccTypes.h addition; cocos2d::ccHSVValue = this), the HSV argument of
// GD's GJBaseGameLayer::updateColor.
#pragma once

namespace ax::gd
{
struct ccHSVValue
{
    float h                 = 0.f;
    float s                 = 0.f;
    float v                 = 0.f;
    bool absoluteSaturation = false;
    bool absoluteBrightness = false;
};
}  // namespace ax::gd
