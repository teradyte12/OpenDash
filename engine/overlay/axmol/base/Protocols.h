/****************************************************************************
Copyright (c) 2008-2010 Ricardo Quesada
Copyright (c) 2010-2012 cocos2d-x.org
Copyright (c) 2013-2016 Chukong Technologies Inc.
Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.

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

#pragma once

/// @cond DO_NOT_SHOW

#include <string>
#include <string_view>

#include "axmol/base/Types.h"
#include "axmol/renderer/Texture2D.h"

namespace ax
{
/**
 * A label's text, as LabelProtocol::getString returns it: a view of the label's own NUL-terminated string that is
 * also the char const* cocos2d's CCLabelProtocol::getString returned (valid until the label's text changes)
 */
class LabelString : public std::string_view
{
public:
    constexpr LabelString() = default;
    explicit constexpr LabelString(std::string_view text) : std::string_view(text) {}
    LabelString(const std::string& text) : std::string_view(text) {}
    operator const char*() const { return data() ? data() : ""; }
#ifdef OD_GEODE_MOD
    // a mod's `std::string s = label->getString();` / `return label->getString();` (GD's char const* converts)
    operator std::string() const { return std::string(std::string_view(*this)); }
#endif
    friend bool operator==(LabelString a, LabelString b) { return std::string_view(a) == std::string_view(b); }
    friend bool operator==(LabelString a, const char* b) { return std::string_view(a) == std::string_view(b ? b : ""); }
    friend bool operator==(LabelString a, std::string_view b) { return std::string_view(a) == b; }
    friend bool operator==(LabelString a, const std::string& b) { return std::string_view(a) == b; }
};

/**
 * Specify the blending function according glBlendFunc
 * Please refer to glBlendFunc in OpenGL ES Manual
 * http://www.khronos.org/opengles/sdk/docs/man/xhtml/glBlendFunc.xml for more details.
 */
class AX_DLL BlendProtocol
{
public:
    virtual ~BlendProtocol() {}

    /**
     * Sets the source blending function.
     *
     * @param blendFunc A structure with source and destination factor to specify pixel arithmetic,
     *                  e.g. {BlendFactor::ONE, BlendFactor::ONE}, {BlendFactor::SRC_ALPHA,
     * BlendFactor::ONE_MINUS_SRC_ALPHA}.
     * @lua NA
     */
#ifdef OD_GEODE_HOST
    // CCBlendProtocol's GD signatures (ccBlendFunc getBlendFunc(); void setBlendFunc(ccBlendFunc)) next to Axmol's: a class
    // implements either form and the other one calls it (a class with neither recurses)
    virtual void setBlendFunc(const BlendFunc& blendFunc)
    {
        (this->*static_cast<void (BlendProtocol::*)(BlendFunc)>(&BlendProtocol::setBlendFunc))(blendFunc);
    }
    virtual void setBlendFunc(BlendFunc blendFunc)
    {
        (this->*static_cast<void (BlendProtocol::*)(const BlendFunc&)>(&BlendProtocol::setBlendFunc))(blendFunc);
    }
    // (a call through a BlendProtocol pointer: both forms fit, this picks Axmol's)
    void setBlendFuncAx(const BlendFunc& blendFunc)
    {
        (this->*static_cast<void (BlendProtocol::*)(const BlendFunc&)>(&BlendProtocol::setBlendFunc))(blendFunc);
    }
#else
    virtual void setBlendFunc(const BlendFunc& blendFunc) = 0;
    void setBlendFuncAx(const BlendFunc& blendFunc) { setBlendFunc(blendFunc); }
#endif

    /**
     * Returns the blending function that is currently being used.
     *
     * @return A BlendFunc structure with source and destination factor which specified pixel arithmetic.
     * @lua NA
     */
#ifdef OD_GEODE_HOST
    virtual const BlendFunc& getBlendFunc() const
    {
        static thread_local BlendFunc blend;
        blend = const_cast<BlendProtocol*>(this)->getBlendFunc();
        return blend;
    }
    virtual BlendFunc getBlendFunc() { return static_cast<const BlendProtocol*>(this)->getBlendFunc(); }
#else
    virtual const BlendFunc& getBlendFunc() const = 0;
#endif
};

/**
 * Node objects that uses a Texture2D to render the images.
 * The texture can have a blending function.
 * If the texture has alpha premultiplied the default blending function is:
 *   src=BlendFactor::ONE dst= BlendFactor::ONE_MINUS_SRC_ALPHA
 * else
 *   src=BlendFactor::SRC_ALPHA dst= BlendFactor::ONE_MINUS_SRC_ALPHA
 * But you can change the blending function at any time.
 */
class AX_DLL TextureProtocol : public BlendProtocol
{
public:
    virtual ~TextureProtocol() {}
    /**
     * Returns the currently used texture
     *
     * @return  The texture that is currently being used.
     * @lua NA
     */
    virtual Texture2D* getTexture() const = 0;

    /**
     * Sets a new texture. It will be retained.
     *
     * @param   texture A valid Texture2D object, which will be applied to this sprite object.
     * @lua NA
     */
    virtual void setTexture(Texture2D* texture) = 0;
};

/**
 * Common interface for Labels
 */
class AX_DLL LabelProtocol
{
public:
    virtual ~LabelProtocol() {}

    /**
     * Sets a new label using a string
     *
     * @param label The name of the new label.
     * @lua NA
     */
    virtual void setString(std::string_view label) = 0;

    /**
     * Returns the string that is currently being used in this label
     *
     * @return The string that is currently being used in this label
     * @lua NA
     */
    virtual LabelString getString() const = 0;
};

/**
 * OpenGL projection protocol
 */
class AX_DLL DirectorDelegate
{
public:
    virtual ~DirectorDelegate() {}

    /**
     * Will be called by Director when the projection is updated, and "custom" projection is used
     * @lua NA
     */
    virtual void updateProjection() = 0;
};

/**
 * interface for playable items
 */
class AX_DLL PlayableProtocol
{
public:
    virtual ~PlayableProtocol() {}

    virtual void start() = 0;

    virtual void stop() = 0;
};
}  // namespace ax
