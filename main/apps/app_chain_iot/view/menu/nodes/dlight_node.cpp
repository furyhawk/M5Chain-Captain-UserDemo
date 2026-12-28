/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "dlight_node.h"

#include "../node_draw.h"

#include <M5GFX.h>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>
#include <variant>

namespace {

constexpr int DetailCardSize      = 92;
constexpr int DetailCardRadius    = 12;
constexpr float Pi                = 3.14159265358979323846F;
constexpr std::uint32_t RayColor  = 0xF2B84B;
constexpr std::uint32_t CoreColor = 0xFFD45E;
constexpr std::uint32_t TextColor = 0x6F6B7C;

const lgfx::LVGLFont LabelFont{&font_noto_sans_semibold_14};
const lgfx::LVGLFont ValueFont{&font_noto_sans_semibold_32};
const lgfx::LVGLFont CompactValueFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont SmallValueFont{&font_noto_sans_semibold_16};

void drawSun(lgfx::LGFX_Sprite& canvas, int centerX, int centerY, int rayDistance, int rayRadius, int coreRadius)
{
    for (int index = 0; index < 8; ++index) {
        const float angle = static_cast<float>(index) * Pi / 4.0F;
        const int x       = centerX + static_cast<int>(std::lround(std::sin(angle) * static_cast<float>(rayDistance)));
        const int y       = centerY - static_cast<int>(std::lround(std::cos(angle) * static_cast<float>(rayDistance)));
        canvas.fillSmoothCircle(x, y, rayRadius, RayColor);
    }
    canvas.fillSmoothCircle(centerX, centerY, coreRadius, CoreColor);
}

void renderDlightIcon(lgfx::LGFX_Sprite& canvas, int centerX, int centerY)
{
    canvas.fillSmoothRoundRect(centerX - 15, centerY - 15, 30, 30, 4, chain_iot::view::draw::TileColor);
    drawSun(canvas, centerX, centerY, 10, 2, 5);
}

void drawDetailIcon(lgfx::LGFX_Sprite& canvas, int centerX, int centerY)
{
    drawSun(canvas, centerX, centerY, 16, 4, 9);
}

const lgfx::LVGLFont* fitValueFont(lgfx::LGFX_Sprite& canvas, const char* text, int availableWidth)
{
    for (const auto* font : {&ValueFont, &CompactValueFont, &SmallValueFont, &LabelFont}) {
        if (canvas.textWidth(text, font) <= availableWidth) return font;
    }
    return &LabelFont;
}

}  // namespace

namespace chain_iot::view {

DlightNode::DlightNode(std::uint32_t id) : _id(id)
{
}

std::uint32_t DlightNode::id() const
{
    return _id;
}

NodeKind DlightNode::kind() const
{
    return NodeKind::DLight;
}

std::string_view DlightNode::title() const
{
    return "DLight";
}

bool DlightNode::detailAvailable() const
{
    return true;
}

DetailLayout DlightNode::detailLayout() const
{
    return DetailLayout::InfoPanel;
}

bool DlightNode::apply(const ChainSnapshot& snapshot)
{
    const auto* device = findChainDevice(snapshot, _id);
    if (device == nullptr || device->kind != ChainDeviceKind::DLight) return false;
    const auto* data = std::get_if<ChainDlightData>(&device->data);
    if (data == nullptr) return false;
    bool changed = _rgb_control.setColor(data->rgb);
    if (data->lux != _lux) {
        _lux    = data->lux;
        changed = true;
    }
    return changed;
}

void DlightNode::prepareIcon(lgfx::LGFX_Sprite& canvas) const
{
    _icon_cache.prepare(canvas, renderDlightIcon);
}

void DlightNode::drawIcon(lgfx::LGFX_Sprite& canvas, int centerX, int centerY) const
{
    _icon_cache.draw(canvas, centerX, centerY, renderDlightIcon);
}

void DlightNode::drawInfo(lgfx::LGFX_Sprite& canvas, int panelY) const
{
    draw::drawInfoChrome(canvas, panelY, title(), detailAvailable());
    char line[32];
    std::snprintf(line, sizeof(line), "Lux: %lu", static_cast<unsigned long>(_lux));
    draw::drawInfoLine(canvas, panelY, 0, line);
    const auto rgb = _rgb_control.color();
    std::snprintf(line, sizeof(line), "RGB: #%02X%02X%02X", rgb.red, rgb.green, rgb.blue);
    draw::drawInfoLine(canvas, panelY, 1, line);
}

bool DlightNode::handleDetailInput(input::KeyEvent event)
{
    const auto before  = _rgb_control.color();
    const bool handled = _rgb_control.handleInput(event);
    const auto after   = _rgb_control.color();
    if (before.red != after.red || before.green != after.green || before.blue != after.blue) {
        GetHAL().setChainRgb(_id, after);
    }
    return handled;
}

bool DlightNode::updateDetail(std::uint32_t currentTime)
{
    return _rgb_control.update(currentTime);
}

void DlightNode::drawDetail(lgfx::LGFX_Sprite& canvas, const Frame& frame) const
{
    const int card_y = frame.y + 14;
    const int card_x = frame.x + 15;

    canvas.setBaseColor(draw::InfoPanelColor);
    canvas.fillSmoothRoundRect(card_x, card_y, DetailCardSize, DetailCardSize, DetailCardRadius, draw::TileColor);
    canvas.setBaseColor(draw::TileColor);
    drawDetailIcon(canvas, card_x + DetailCardSize / 2, card_y + 26);

    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::top_left);
    canvas.setFont(&LabelFont);
    canvas.setTextColor(TextColor);
    canvas.drawString("Lux", card_x + 10, card_y + 50);

    char value[16];
    std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(_lux));
    canvas.setFont(fitValueFont(canvas, value, DetailCardSize - 20));
    canvas.drawString(value, card_x + 10, card_y + 64);

    _rgb_control.draw(canvas, {frame.x + 133, card_y, DetailCardSize, DetailCardSize},
                      {frame.x + 15, card_y, frame.width - 30, DetailCardSize});
}

}  // namespace chain_iot::view
