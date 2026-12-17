/****************************************************************************
Copyright (c) 2008-2010 Ricardo Quesada
Copyright (c) 2010-2012 cocos2d-x.org
Copyright (c) 2011      Zynga Inc.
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

#include <stdarg.h>
#include <algorithm>
#include <cstring>
#include "axmol/2d/Layer.h"
#include "axmol/base/ScriptSupport.h"
#include "axmol/base/Utils.h"
#include "axmol/platform/Device.h"
#include "axmol/renderer/Renderer.h"
#include "axmol/base/Director.h"
#include "axmol/base/EventDispatcher.h"
#include "axmol/base/PointerEventListener.h"
#include "axmol/base/PointerEvent.h"
#include "axmol/base/KeyboardEvent.h"
#include "axmol/base/KeyboardEventListener.h"
#include "axmol/base/AccelerationEvent.h"
#include "axmol/base/AccelerationEventListener.h"
#include "axmol/base/text_utils.h"
#include "axmol/rhi/Buffer.h"
#include "axmol/renderer/Shaders.h"
#include "axmol/rhi/ProgramState.h"
#include "axmol/renderer/ProgramManager.h"
#include "axmol/renderer/TextureCache.h"
#include "axmol/renderer/Texture2D.h"
#include "axmol/renderer/VertexLayoutManager.h"
#include "axmol/scene/Camera.h"

namespace ax
{

Layer* Layer::create()
{
    auto ret = new Layer();
    ret->initLayer();
    ret->autorelease();
    return ret;
}

bool Layer::init()
{
    return Node::init() && initLayer();
}

#ifdef OD_GEODE_HOST
void Layer::onEnter()
{
    Node::onEnter();
}

void Layer::onEnterTransitionDidFinish()
{
    Node::onEnterTransitionDidFinish();
}

void Layer::onExit()
{
    Node::onExit();
}
#endif

/// LayerColor
LayerColor::LayerColor() {}

LayerColor* LayerColor::create()
{
    LayerColor* ret = new LayerColor();
    if (ret->init())
    {
        ret->autorelease();
    }
    else
    {
        AX_SAFE_DELETE(ret);
    }
    return ret;
}

LayerColor* LayerColor::create(const Color32& color, float width, float height)
{
    LayerColor* layer = new LayerColor();
    if (layer->initWithColor(color, width, height))
    {
        layer->autorelease();
        return layer;
    }
    AX_SAFE_DELETE(layer);
    return nullptr;
}

LayerColor* LayerColor::create(const Color32& color)
{
    LayerColor* layer = new LayerColor();
    if (layer->initWithColor(color))
    {
        layer->autorelease();
        return layer;
    }
    AX_SAFE_DELETE(layer);
    return nullptr;
}

bool LayerColor::init()
{
    Size s = _director->getCanvasSize();
    return initWithColor(Color32(0, 0, 0, 0), s.width, s.height);
}

LayerColor::~LayerColor()
{
    AX_SAFE_RELEASE(_texture);
#ifdef OD_GEODE_HOST
    delete[] _odGdSquare;
#endif
}

bool LayerColor::initWithColor(const Color32& color, float w, float h)
{
    if (!Node::init())
        return false;

    // white corners, the white texture with its blend (Sprite::updateBlendFunc) and program (Sprite::setTexture)
    memset(&_quad, 0, sizeof(_quad));
    _quad.bl.color = Color32::white;
    _quad.br.color = Color32::white;
    _quad.tl.color = Color32::white;
    _quad.tr.color = Color32::white;
    _polyInfo.setQuad(&_quad);

    Texture2D* texture = _director->getTextureCache()->getWhiteTexture();
    const bool firstTexture = !_texture;
    if (_texture != texture)
    {
        AX_SAFE_RETAIN(texture);
        AX_SAFE_RELEASE(_texture);
        _texture = texture;
    }
    _odCmd.blendDesc().blendEnabled = true;
    if (!_texture->hasPremultipliedAlpha())
    {
        _blendFunc = BlendFunc::ALPHA_NON_PREMULTIPLIED;
        setOpacityModifyRGB(false);
    }
    else
    {
        _blendFunc = BlendFunc::ALPHA_PREMULTIPLIED;
        setOpacityModifyRGB(true);
    }
    if (firstTexture &&
        (!_programState || _programState->getProgram()->getProgramType() < rhi::ProgramType::CUSTOM_PROGRAM))
        setProgramState(ProgramManager::chooseSpriteProgramType(_texture->getPixelFormat()));
    else
        updateProgramStateTexture(_texture);

    // Anchor behavior same with Layer
    _ignoreAnchorPointForPosition = true;
    setAnchorPoint(Vec2(0.5f, 0.5f));

    setContentSize(Size(w, h));
    setColor(color);

    return true;
}

bool LayerColor::initWithColor(const Color32& color)
{
    Size s = _director->getCanvasSize();
    return initWithColor(color, s.width, s.height);
}

void LayerColor::changeWidthAndHeight(float w, float h)
{
    this->setContentSize(Size(w, h));
}

void LayerColor::changeWidth(float w)
{
    this->setContentSize(Size(w, _contentSize.height));
}

void LayerColor::changeHeight(float h)
{
    this->setContentSize(Size(_contentSize.width, h));
}

void LayerColor::setContentSize(const Size& size)
{
    Node::setContentSize(size);
    updateQuad();
}

void LayerColor::updateQuad()
{
    // Sprite::updateStretchFactor + updatePoly (QUAD, stretched) for the rect (0, 0, 2, 2) of untrimmed size 2 x 2
    const Rect rect{0.f, 0.f, 2.f, 2.f};
    const Vec2 originalSize{2.f, 2.f};
    const Vec2 stretch(std::max(0.0f, _contentSize.width / originalSize.width),
                       std::max(0.0f, _contentSize.height / originalSize.height));
    const Rect copyRect(0, 0, rect.size.width * stretch.x, rect.size.height * stretch.y);

    // Sprite::setTextureCoords (nothing before the texture is set)
    if (_texture)
    {
        const auto rectInPixels = AX_RECT_POINTS_TO_PIXELS(rect);
        const float atlasWidth  = (float)_texture->getPixelsWide();
        const float atlasHeight = (float)_texture->getPixelsHigh();
#if AX_FIX_ARTIFACTS_BY_STRECHING_TEXEL
        const float left   = (2 * rectInPixels.origin.x + 1) / (2 * atlasWidth);
        const float right  = left + (rectInPixels.size.width * 2 - 2) / (2 * atlasWidth);
        const float top    = (2 * rectInPixels.origin.y + 1) / (2 * atlasHeight);
        const float bottom = top + (rectInPixels.size.height * 2 - 2) / (2 * atlasHeight);
#else
        const float left   = rectInPixels.origin.x / atlasWidth;
        const float right  = (rectInPixels.origin.x + rectInPixels.size.width) / atlasWidth;
        const float top    = rectInPixels.origin.y / atlasHeight;
        const float bottom = (rectInPixels.origin.y + rectInPixels.size.height) / atlasHeight;
#endif
        _quad.bl.texCoord.u = left;
        _quad.bl.texCoord.v = bottom;
        _quad.br.texCoord.u = right;
        _quad.br.texCoord.v = bottom;
        _quad.tl.texCoord.u = left;
        _quad.tl.texCoord.v = top;
        _quad.tr.texCoord.u = right;
        _quad.tr.texCoord.v = top;
    }

    // Sprite::setVertexCoords
    const float offsetX = ((originalSize.width - rect.size.width) / 2) * stretch.x;
    const float offsetY = ((originalSize.height - rect.size.height) / 2) * stretch.y;
    const float x1      = 0.0f + offsetX + copyRect.origin.x;
    const float y1      = 0.0f + offsetY + copyRect.origin.y;
    const float x2      = x1 + copyRect.size.width;
    const float y2      = y1 + copyRect.size.height;
    _quad.bl.position.set(x1, y1, 0.0f);
    _quad.br.position.set(x2, y1, 0.0f);
    _quad.tl.position.set(x1, y2, 0.0f);
    _quad.tr.position.set(x2, y2, 0.0f);
    _polyInfo.setQuad(&_quad);
    odNotify(0);
}

// Sprite::updateColor: every corner the displayed colour (premultiplied while opacityModifyRGB is on)
void LayerColor::updateColor()
{
    Color color(_displayedColor);
    if (_opacityModifyRGB)
        color.premultiplyAlpha();
    const Color32 color32{color};
    _quad.bl.color = _quad.tl.color = _quad.br.color = _quad.tr.color = color32;
}

void LayerColor::setOpacityModifyRGB(bool modify)
{
    if (_opacityModifyRGB != modify)
    {
        _opacityModifyRGB = modify;
        updateColor();
    }
}

bool LayerColor::isOpacityModifyRGB() const
{
    return _opacityModifyRGB;
}

void LayerColor::sortAllChildren()
{
    if (_reorderChildDirty)
    {
        sortNodes(_children);
        _reorderChildDirty = false;
    }
}

void LayerColor::setProgramState(uint32_t type)
{
    if (_odSharePS && _texture && type < rhi::ProgramType::CUSTOM_PROGRAM)
    {
        setProgramState(Sprite::odSharedProgramState(type, _texture), false);
        return;
    }
    setProgramStateWithRegistry(type, _texture);
}

bool LayerColor::setProgramState(rhi::ProgramState* programState, bool ownPS /* = false*/)
{
    odNotify(1);
    AXASSERT(programState, "argument should not be nullptr");
    if (Node::setProgramState(programState, ownPS))
    {
        _mvpMatrixLocation = _programState->getUniformLocation(rhi::Uniform::MVP_MATRIX);
        Object::assign(_vertexLayout, axvlm->getBuiltinVertexLayout(VertexLayoutKind::Sprite));
        _odCmd.setWeakPSVL(_programState, _vertexLayout);
        updateProgramStateTexture(_texture);
        setMVPMatrixUniform();
        return true;
    }
    return false;
}

void LayerColor::setMVPMatrixUniform()
{
    const auto& projectionMat = _director->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);
    if (_programState && _mvpMatrixLocation)
        _programState->setUniform(_mvpMatrixLocation, projectionMat.m, sizeof(projectionMat.m));
}

// Sprite::axDraw: the quad as one triangles command
void LayerColor::axDraw(Renderer* renderer, const Mat4& transform, uint32_t flags)
{
#ifdef OD_GEODE_HOST
    odGdSquareFlush();
#endif
    if (_texture == nullptr || _texture->getRHITexture() == nullptr)
        return;

    setMVPMatrixUniform();

#if AX_USE_CULLING
    auto visitingCamera = Camera::getVisitingCamera();
    auto defaultCamera  = Camera::getDefaultCamera();
    if (visitingCamera == nullptr)
        _insideBounds = true;
    else if (visitingCamera == defaultCamera)
        _insideBounds = ((flags & FLAGS_TRANSFORM_DIRTY) || visitingCamera->isViewProjectionUpdated())
                            ? renderer->checkVisibility(transform, _contentSize)
                            : _insideBounds;
    else
        _insideBounds = renderer->checkVisibility(transform, _contentSize);

    if (_insideBounds)
#endif
    {
        _odCmd.init(_globalZOrder, _texture, _blendFunc, _polyInfo.triangles, transform, flags);
        renderer->addCommand(&_odCmd);
    }
}

#ifdef OD_GEODE_HOST
// CCLayerColor::updateColor (0x530a0): every corner the displayed colour and opacity / 255
bool LayerColor::odGdSquareColors(Color* out) const
{
    const Color c(_displayedColor.r / 255.f, _displayedColor.g / 255.f, _displayedColor.b / 255.f,
                  _displayedColor.a / 255.f);
    for (int i = 0; i < 4; i++)
        out[i] = c;
    return true;
}

LayerColor::OdGdSquare& LayerColor::odGdSquare()
{
    const bool first = !_odGdSquare;
    if (first)
        _odGdSquare = new OdGdSquare[3]();
    else
        odGdSquareFlush();
    // what GD's setContentSize (0x52990: [1].x, [2].y and [3] follow the size, [0] stays at the origin) and updateColor
    // write; a value they did not rewrite since the last copy keeps what was set in the copy, as GD's array does
    OdGdSquare gen;
    gen.vertices[0] = Vec2(0.f, 0.f);
    gen.vertices[1] = Vec2(_contentSize.width, 0.f);
    gen.vertices[2] = Vec2(0.f, _contentSize.height);
    gen.vertices[3] = Vec2(_contentSize.width, _contentSize.height);
    const bool colors = odGdSquareColors(gen.colors);
    if (!colors)
        memcpy(gen.colors, _odGdSquare[2].colors, sizeof(gen.colors));
    auto& sq         = _odGdSquare[0];
    const auto& last = _odGdSquare[2];
    if (first)
        sq = gen;
    else
    {
        for (int i = 0; i < 4; i++)
        {
            if (gen.vertices[i].x != last.vertices[i].x)
                sq.vertices[i].x = gen.vertices[i].x;
            if (gen.vertices[i].y != last.vertices[i].y)
                sq.vertices[i].y = gen.vertices[i].y;
        }
        if (memcmp(gen.colors, last.colors, sizeof(gen.colors)) != 0)
            memcpy(sq.colors, gen.colors, sizeof(gen.colors));
    }
    _odGdSquare[2] = gen;
    _odGdSquare[1] = sq;
    return sq;
}

void LayerColor::odGdSquareFlush()
{
    if (!_odGdSquare)
        return;
    // GD's corner order (0, 0), (w, 0), (0, h), (w, h) = the quad's bl, br, tl, tr
    V3F_T2F_C4B* corners[4] = {&_quad.bl, &_quad.br, &_quad.tl, &_quad.tr};
    bool changed            = false;
    for (int i = 0; i < 4; i++)
    {
        const auto& now  = _odGdSquare[0];
        const auto& made = _odGdSquare[1];
        if (memcmp(&now.vertices[i], &made.vertices[i], sizeof(Vec2)) != 0)
        {
            corners[i]->position.x = now.vertices[i].x;
            corners[i]->position.y = now.vertices[i].y;
            changed                = true;
        }
        if (memcmp(&now.colors[i], &made.colors[i], sizeof(Color)) != 0)
        {
            // (the quad holds the colour as Sprite::updateColor makes it)
            Color c = now.colors[i];
            if (_opacityModifyRGB)
                c.premultiplyAlpha();
            corners[i]->color = Color32{c};
            changed           = true;
        }
    }
    _odGdSquare[1] = _odGdSquare[0];
    if (changed)
        odNotify(0);
}
#endif

//
// LayerGradient
//
LayerGradient::LayerGradient() {}

LayerGradient::~LayerGradient() {}

LayerGradient* LayerGradient::create(const Color32& start, const Color32& end)
{
    LayerGradient* layer = new LayerGradient();
    if (layer->initWithColor(start, end))
    {
        layer->autorelease();
        return layer;
    }
    AX_SAFE_DELETE(layer);
    return nullptr;
}

LayerGradient* LayerGradient::create(const Color32& start, const Color32& end, const Vec2& v)
{
    LayerGradient* layer = new LayerGradient();
    if (layer->initWithColor(start, end, v))
    {
        layer->autorelease();
        return layer;
    }
    AX_SAFE_DELETE(layer);
    return nullptr;
}

LayerGradient* LayerGradient::create()
{
    LayerGradient* ret = new LayerGradient();
    if (ret->init())
    {
        ret->autorelease();
    }
    else
    {
        AX_SAFE_DELETE(ret);
    }
    return ret;
}

bool LayerGradient::init()
{
    return initWithColor(Color32(0, 0, 0, 255), Color32(0, 0, 0, 255));
}

bool LayerGradient::initWithColor(const Color32& start, const Color32& end)
{
    return initWithColor(start, end, Vec2(0, -1));
}

bool LayerGradient::initWithColor(const Color32& start, const Color32& end, const Vec2& v)
{
    _endColor    = end;
    _alongVector = v;

    _compressedInterpolation = true;

    return LayerColor::initWithColor(start);
}

void LayerGradient::updateColor()
{
    float h = _alongVector.getLength();
    if (h == 0)
        return;

    float c = sqrtf(2.0f);
    Vec2 u(_alongVector.x / h, _alongVector.y / h);

    // Compressed Interpolation mode
    if (_compressedInterpolation)
    {
        float h2 = 1 / (fabsf(u.x) + fabsf(u.y));
        u        = u * (h2 * (float)c);
    }

    float opacityf = (float)_displayedColor.a / 255.0f;

    Color S(_displayedColor.r / 255.f, _displayedColor.g / 255.f, _displayedColor.b / 255.f,
            _startColor.a / 255.0f * opacityf);

    Color E(_endColor.r / 255.f, _endColor.g / 255.f, _endColor.b / 255.f, _endColor.a / 255.0f * opacityf);

    // (-1, -1)
    _quad.bl.color.r = (E.r + (S.r - E.r) * ((c + u.x + u.y) / (2.0f * c))) * 255;
    _quad.bl.color.g = (E.g + (S.g - E.g) * ((c + u.x + u.y) / (2.0f * c))) * 255;
    _quad.bl.color.b = (E.b + (S.b - E.b) * ((c + u.x + u.y) / (2.0f * c))) * 255;
    _quad.bl.color.a = (E.a + (S.a - E.a) * ((c + u.x + u.y) / (2.0f * c))) * 255;
    // (1, -1)
    _quad.br.color.r = (E.r + (S.r - E.r) * ((c - u.x + u.y) / (2.0f * c))) * 255;
    _quad.br.color.g = (E.g + (S.g - E.g) * ((c - u.x + u.y) / (2.0f * c))) * 255;
    _quad.br.color.b = (E.b + (S.b - E.b) * ((c - u.x + u.y) / (2.0f * c))) * 255;
    _quad.br.color.a = (E.a + (S.a - E.a) * ((c - u.x + u.y) / (2.0f * c))) * 255;
    // (-1, 1)
    _quad.tl.color.r = (E.r + (S.r - E.r) * ((c + u.x - u.y) / (2.0f * c))) * 255;
    _quad.tl.color.g = (E.g + (S.g - E.g) * ((c + u.x - u.y) / (2.0f * c))) * 255;
    _quad.tl.color.b = (E.b + (S.b - E.b) * ((c + u.x - u.y) / (2.0f * c))) * 255;
    _quad.tl.color.a = (E.a + (S.a - E.a) * ((c + u.x - u.y) / (2.0f * c))) * 255;
    // (1, 1)
    _quad.tr.color.r = (E.r + (S.r - E.r) * ((c - u.x - u.y) / (2.0f * c))) * 255;
    _quad.tr.color.g = (E.g + (S.g - E.g) * ((c - u.x - u.y) / (2.0f * c))) * 255;
    _quad.tr.color.b = (E.b + (S.b - E.b) * ((c - u.x - u.y) / (2.0f * c))) * 255;
    _quad.tr.color.a = (E.a + (S.a - E.a) * ((c - u.x - u.y) / (2.0f * c))) * 255;
}

#ifdef OD_GEODE_HOST
// CCLayerGradient::updateColor (0x53180): u = the vector / its length (x sqrt 2 / (|u.x| + |u.y|) when compressed); each
// corner E + (S - E) x t, t = (c + u.x + u.y) / 2c, (c - u.x + u.y) / 2c, (c + u.x - u.y) / 2c, (c - u.x - u.y) / 2c
// (c = sqrt 2); with a zero vector it writes nothing
bool LayerGradient::odGdSquareColors(Color* out) const
{
    const float h = _alongVector.getLength();
    if (h == 0.f)
        return false;
    const float c = sqrtf(2.0f);
    Vec2 u(_alongVector.x / h, _alongVector.y / h);
    if (_compressedInterpolation)
        u = u * ((1.f / (fabsf(u.y) + fabsf(u.x))) * c);
    const float opacity = _displayedColor.a / 255.f;
    const float sr = _displayedColor.r / 255.f, sg = _displayedColor.g / 255.f, sb = _displayedColor.b / 255.f;
    const float sa = (_startColor.a * opacity) / 255.f;
    const float er = _endColor.r / 255.f, eg = _endColor.g / 255.f, eb = _endColor.b / 255.f;
    const float ea = (_endColor.a * opacity) / 255.f;
    const float c2 = c + c;
    const float t[4] = {((u.x + c) + u.y) / c2, ((c - u.x) + u.y) / c2, ((u.x + c) - u.y) / c2, ((c - u.x) - u.y) / c2};
    for (int i = 0; i < 4; i++)
        out[i] = Color(t[i] * (sr - er) + er, t[i] * (sg - eg) + eg, t[i] * (sb - eb) + eb, t[i] * (sa - ea) + ea);
    return true;
}
#endif

const Color32& LayerGradient::getStartColor() const
{
    return _realColor;
}

void LayerGradient::setStartColor(const Color32& color)
{
    setColor(color);
}

void LayerGradient::setEndColor(const Color32& color)
{
    _endColor = color;
    updateColor();
}

const Color32& LayerGradient::getEndColor() const
{
    return _endColor;
}

void LayerGradient::setStartOpacity(uint8_t o)
{
    _startColor.a = o;
    updateColor();
}

uint8_t LayerGradient::getStartOpacity() const
{
    return _startColor.a;
}

void LayerGradient::setEndOpacity(uint8_t o)
{
    _endColor.a = o;
    updateColor();
}

uint8_t LayerGradient::getEndOpacity() const
{
    return _endColor.a;
}

void LayerGradient::setVector(const Vec2& var)
{
    _alongVector = var;
    updateColor();
}

const Vec2& LayerGradient::getVector() const
{
    return _alongVector;
}

bool LayerGradient::isCompressedInterpolation() const
{
    return _compressedInterpolation;
}

void LayerGradient::setCompressedInterpolation(bool compress)
{
    _compressedInterpolation = compress;
    updateColor();
}

std::string LayerGradient::getDescription() const
{
    return fmt::format("<LayerGradient | Tag = {}>", _tag);
}

/**
 * LayerRadialGradient
 */
LayerRadialGradient* LayerRadialGradient::create(const Color32& startColor,
                                                 const Color32& endColor,
                                                 float radius,
                                                 const Vec2& center,
                                                 float expand)
{
    auto layerGradient = new LayerRadialGradient();
    if (layerGradient && layerGradient->initWithColor(startColor, endColor, radius, center, expand))
    {
        layerGradient->autorelease();
        return layerGradient;
    }

    delete layerGradient;
    return nullptr;
}

LayerRadialGradient* LayerRadialGradient::create()
{
    auto layerGradient = new LayerRadialGradient();
    if (layerGradient && layerGradient->initWithColor(Color32::black, Color32::black, 0, Vec2(0, 0), 0))
    {
        layerGradient->autorelease();
        return layerGradient;
    }

    delete layerGradient;
    return nullptr;
}

LayerRadialGradient::LayerRadialGradient()
{
    auto* program = axpm->getBuiltinProgram(rhi::ProgramType::LAYER_RADIA_GRADIENT);
    //!!! LayerRadialGradient private programState don't want affect by Node::_programState, so store at _customCommand
    auto pipelinePS = new rhi::ProgramState(program);
    _customCommand.setOwnPSVL(pipelinePS, program->getVertexLayout(), RenderCommand::ADOPT_FLAG_PS);
    _mvpMatrixLocation  = pipelinePS->getUniformLocation("u_MVPMatrix");
    _startColorLocation = pipelinePS->getUniformLocation("u_startColor");
    _endColorLocation   = pipelinePS->getUniformLocation("u_endColor");
    _centerLocation     = pipelinePS->getUniformLocation("u_center");
    _radiusLocation     = pipelinePS->getUniformLocation("u_radius");
    _expandLocation     = pipelinePS->getUniformLocation("u_expand");

    _customCommand.createVertexBuffer(sizeof(_vertices[0]), sizeof(_vertices) / sizeof(_vertices[0]),
                                      CustomCommand::BufferUsage::STATIC);
    _customCommand.setDrawType(CustomCommand::DrawType::ARRAY);
    _customCommand.setPrimitiveType(CustomCommand::PrimitiveType::TRIANGLE_STRIP);
}

LayerRadialGradient::~LayerRadialGradient()
{
    _customCommand.releasePSVL();
}

bool LayerRadialGradient::initWithColor(const ax::Color32& startColor,
                                        const ax::Color32& endColor,
                                        float radius,
                                        const Vec2& center,
                                        float expand)
{
    // should do it before Layer::init()
    for (int i = 0; i < 4; ++i)
        _vertices[i] = {0.0f, 0.0f, 0.0f};

    if (Node::initLayer())
    {
        _startColorRend = static_cast<ax::Color>(startColor);
        _startColor     = startColor;

        _endColorRend = static_cast<ax::Color>(endColor);
        _endColor     = endColor;

        _expand = expand;

        setRadius(radius);
        setCenter(center);

        return true;
    }

    return false;
}

void LayerRadialGradient::axDraw(Renderer* renderer, const Mat4& transform, uint32_t flags)
{
    _customCommand.init(_globalZOrder, _blendFunc);
    renderer->addCommand(&_customCommand);

    const auto& projectionMat = _director->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);
    auto ps                   = _customCommand.unsafePS();
    Mat4 finalMat             = projectionMat * transform;
    ps->setUniform(_mvpMatrixLocation, finalMat.m, sizeof(finalMat.m));

    ps->setUniform(_startColorLocation, &_startColorRend, sizeof(_startColorRend));
    ps->setUniform(_endColorLocation, &_endColorRend, sizeof(_endColorRend));
    ps->setUniform(_centerLocation, &_center, sizeof(_center));
    ps->setUniform(_radiusLocation, &_radius, sizeof(_radius));
    ps->setUniform(_expandLocation, &_expand, sizeof(_expand));
}

void LayerRadialGradient::setContentSize(const Size& size)
{
    _vertices[1].x = size.width;
    _vertices[2].y = size.height;
    _vertices[3].x = size.width;
    _vertices[3].y = size.height;
    Node::setContentSize(size);

    _customCommand.updateVertexBuffer(_vertices, sizeof(_vertices));
}

void LayerRadialGradient::setStartOpacity(uint8_t opacity)
{
    _startColorRend.a = opacity / 255.0f;
    _startColor.a     = opacity;
}

uint8_t LayerRadialGradient::getStartOpacity() const
{
    return _startColor.a;
}

void LayerRadialGradient::setEndOpacity(uint8_t opacity)
{
    _endColorRend.a = opacity / 255.0f;
    _endColor.a     = opacity;
}

uint8_t LayerRadialGradient::getEndOpacity() const
{
    return _endColor.a;
}

void LayerRadialGradient::setRadius(float radius)
{
    _radius = radius;
}

float LayerRadialGradient::getRadius() const
{
    return _radius;
}

void LayerRadialGradient::setCenter(const Vec2& center)
{
    _center = center;
}

Vec2 LayerRadialGradient::getCenter() const
{
    return _center;
}

void LayerRadialGradient::setExpand(float expand)
{
    _expand = expand;
}

float LayerRadialGradient::getExpand() const
{
    return _expand;
}

void LayerRadialGradient::setStartColor(const ax::Color32& color)
{
    _startColor     = color;
    _startColorRend = static_cast<ax::Color>(color);
}

Color32 LayerRadialGradient::getStartColor() const
{
    return _startColor;
}

void LayerRadialGradient::setEndColor(const ax::Color32& color)
{
    _endColor     = color;
    _endColorRend = static_cast<ax::Color>(color);
}

Color32 LayerRadialGradient::getEndColor() const
{
    return _endColor;
}

void LayerRadialGradient::setBlendFunc(const BlendFunc& blendFunc)
{
    _blendFunc = blendFunc;
}

const BlendFunc& LayerRadialGradient::getBlendFunc() const
{
    return _blendFunc;
}

/// MultiplexLayer

LayerMultiplex::LayerMultiplex() : _enabledLayer(0) {}

LayerMultiplex::~LayerMultiplex()
{
    for (const auto& layer : _layers)
    {
        layer->cleanup();
    }
}

LayerMultiplex* LayerMultiplex::create(Node* layer, ...)
{
    va_list args;
    va_start(args, layer);

    LayerMultiplex* ret = new LayerMultiplex();
    if (ret->initWithLayers(layer, args))
    {
        ret->autorelease();
        va_end(args);
        return ret;
    }
    va_end(args);
    AX_SAFE_DELETE(ret);
    return nullptr;
}

LayerMultiplex* LayerMultiplex::createWithLayer(Node* layer)
{
    return LayerMultiplex::create(layer, nullptr);
}

LayerMultiplex* LayerMultiplex::create()
{
    LayerMultiplex* ret = new LayerMultiplex();
    if (ret->init())
    {
        ret->autorelease();
    }
    else
    {
        AX_SAFE_DELETE(ret);
    }
    return ret;
}

LayerMultiplex* LayerMultiplex::createWithArray(const Vector<Node*>& arrayOfLayers)
{
    LayerMultiplex* ret = new LayerMultiplex();
    if (ret->initWithArray(arrayOfLayers))
    {
        ret->autorelease();
    }
    else
    {
        AX_SAFE_DELETE(ret);
    }
    return ret;
}

void LayerMultiplex::addLayer(Node* layer)
{
#if AX_ENABLE_GC_FOR_NATIVE_OBJECTS
    auto sEngine = ScriptEngineManager::getInstance()->getScriptEngine();
    if (sEngine)
    {
        sEngine->retainScriptObject(this, layer);
    }
#endif  // AX_ENABLE_GC_FOR_NATIVE_OBJECTS
    _layers.pushBack(layer);
}

bool LayerMultiplex::init()
{
    if (Node::initLayer())
    {
        _enabledLayer = 0;
        return true;
    }
    return false;
}

bool LayerMultiplex::initWithLayers(Node* layer, va_list params)
{
    if (Node::initLayer())
    {
        _layers.reserve(5);
#if AX_ENABLE_GC_FOR_NATIVE_OBJECTS
        auto sEngine = ScriptEngineManager::getInstance()->getScriptEngine();
        if (sEngine)
        {
            sEngine->retainScriptObject(this, layer);
        }
#endif  // AX_ENABLE_GC_FOR_NATIVE_OBJECTS
        _layers.pushBack(layer);

        Node* l = va_arg(params, Node*);
        while (l)
        {
#if AX_ENABLE_GC_FOR_NATIVE_OBJECTS
            if (sEngine)
            {
                sEngine->retainScriptObject(this, l);
            }
#endif  // AX_ENABLE_GC_FOR_NATIVE_OBJECTS
            _layers.pushBack(l);
            l = va_arg(params, Node*);
        }

        _enabledLayer = 0;
        this->addChild(_layers.at(_enabledLayer));
        return true;
    }

    return false;
}

bool LayerMultiplex::initWithArray(const Vector<Node*>& arrayOfLayers)
{
    if (Node::initLayer())
    {
#if AX_ENABLE_GC_FOR_NATIVE_OBJECTS
        auto sEngine = ScriptEngineManager::getInstance()->getScriptEngine();
        if (sEngine)
        {
            for (const auto& layer : arrayOfLayers)
            {
                if (layer)
                {
                    sEngine->retainScriptObject(this, layer);
                }
            }
        }
#endif  // AX_ENABLE_GC_FOR_NATIVE_OBJECTS
        _layers.reserve(arrayOfLayers.size());
        _layers.pushBack(arrayOfLayers);

        _enabledLayer = 0;
        this->addChild(_layers.at(_enabledLayer));
        return true;
    }
    return false;
}

void LayerMultiplex::switchTo(int n)
{

    switchTo(n, true);
}

void LayerMultiplex::switchTo(int n, bool cleanup)
{
    AXASSERT(n < _layers.size(), "Invalid index in MultiplexLayer switchTo message");

    this->removeChild(_layers.at(_enabledLayer), cleanup);

    _enabledLayer = n;

    this->addChild(_layers.at(n));
}

void LayerMultiplex::switchToAndReleaseMe(int n)
{
    AXASSERT(n < _layers.size(), "Invalid index in MultiplexLayer switchTo message");

    this->removeChild(_layers.at(_enabledLayer), true);
#if AX_ENABLE_GC_FOR_NATIVE_OBJECTS
    auto sEngine = ScriptEngineManager::getInstance()->getScriptEngine();
    if (sEngine)
    {
        sEngine->releaseScriptObject(this, _layers.at(_enabledLayer));
    }
#endif  // AX_ENABLE_GC_FOR_NATIVE_OBJECTS

    _layers.replace(_enabledLayer, nullptr);

    _enabledLayer = n;

    this->addChild(_layers.at(n));
}

std::string LayerMultiplex::getDescription() const
{
    return fmt::format("<LayerMultiplex | Tag = {}, Layers = {}", _tag, static_cast<int>(_children.size()));
}

}  // namespace ax
