#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/HudDrawList-rationale.md · docs/HudDrawList-guards.md

#include "OGBrawler/BrawlerControlsHud.h"
#include "OGBrawler/BrawlerJoinScreen.h"
#include "OGBrawler/BrawlerScoreboardVisualization.h"
#include "OGSimulation/InputMapping/InputActionDescriptor.h"

#include "glm/vec2.hpp"

#include <algorithm>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hudDrawList
{

inline constexpr std::uint32_t kHudSmallFont = 0u;

inline constexpr float kLocalPlayerNoticeTopFraction = 0.12f;
inline constexpr float kLocalCoopHintTopFraction = 0.88f;
inline constexpr float kBannerPaddingPixels = 8.f;

template <typename MeasureT>
concept TextMeasure = requires(const MeasureT& measure, std::string_view text, std::uint32_t font, float scale) {
    { measure.size(text, font, scale) } -> std::same_as<glm::vec2>;
};

struct HudColor
{
    float r = 1.f;
    float g = 1.f;
    float b = 1.f;
    float a = 1.f;
};
static_assert(sizeof(HudColor) == 4u * sizeof(float), "hudDrawList::HudColor is four linear 0..1 floats, alpha last");

enum class HudCommandKind : std::uint8_t
{
    Rect = 1u,
    Line = 2u,
    Text = 3u,
};

struct HudRect
{
    float x = 0.f;
    float y = 0.f;
    float width = 0.f;
    float height = 0.f;
    HudColor color{};
};

struct HudLine
{
    float startX = 0.f;
    float startY = 0.f;
    float endX = 0.f;
    float endY = 0.f;
    float thickness = 0.f;
    HudColor color{};
};

struct HudText
{
    float x = 0.f;
    float y = 0.f;
    float scale = 1.f;
    HudColor color{};
    std::uint32_t font = kHudSmallFont;
    std::uint32_t textOffset = 0u;
    std::uint32_t textLength = 0u;
};

struct HudCommand
{
    HudCommandKind kind = HudCommandKind::Rect;
    std::uint32_t index = 0u;
};

class HudDrawList
{
public:
    void clear()
    {
        m_commands.clear();
        m_rects.clear();
        m_lines.clear();
        m_texts.clear();
        m_textBytes.clear();
    }

    void rect(const HudColor& color, float x, float y, float width, float height)
    {
        m_commands.push_back(HudCommand{HudCommandKind::Rect, static_cast<std::uint32_t>(m_rects.size())});
        m_rects.push_back(HudRect{x, y, width, height, color});
    }

    void line(const HudColor& color, float startX, float startY, float endX, float endY, float thickness)
    {
        m_commands.push_back(HudCommand{HudCommandKind::Line, static_cast<std::uint32_t>(m_lines.size())});
        m_lines.push_back(HudLine{startX, startY, endX, endY, thickness, color});
    }

    void text(std::string_view text, const HudColor& color, float x, float y, std::uint32_t font, float scale)
    {
        m_commands.push_back(HudCommand{HudCommandKind::Text, static_cast<std::uint32_t>(m_texts.size())});
        m_texts.push_back(HudText{x, y, scale, color, font, static_cast<std::uint32_t>(m_textBytes.size()),
            static_cast<std::uint32_t>(text.size())});
        m_textBytes.append(text);
    }

    const std::vector<HudCommand>& commands() const { return m_commands; }
    const std::vector<HudRect>& rects() const { return m_rects; }
    const std::vector<HudLine>& lines() const { return m_lines; }
    const std::vector<HudText>& texts() const { return m_texts; }
    const std::string& textBytes() const { return m_textBytes; }

    std::string_view textOf(const HudText& text) const
    {
        return std::string_view(m_textBytes).substr(text.textOffset, text.textLength);
    }

private:
    std::vector<HudCommand> m_commands;
    std::vector<HudRect> m_rects;
    std::vector<HudLine> m_lines;
    std::vector<HudText> m_texts;
    std::string m_textBytes;
};

template <typename DrawT>
void drawCommand(const HudDrawList& list, std::size_t commandIndex, DrawT& draw)
{
    const HudCommand& command = list.commands()[commandIndex];
    switch (command.kind)
    {
    case HudCommandKind::Rect:
        draw.rect(list.rects()[command.index]);
        return;
    case HudCommandKind::Line:
        draw.line(list.lines()[command.index]);
        return;
    case HudCommandKind::Text:
    {
        const HudText& text = list.texts()[command.index];
        draw.text(text, list.textOf(text));
        return;
    }
    }
}

template <typename DrawT>
void replay(const HudDrawList& list, DrawT& draw)
{
    for (std::size_t index = 0u; index < list.commands().size(); ++index)
        drawCommand(list, index, draw);
}

class HudHash
{
public:
    void mix(std::uint32_t value)
    {
        for (int shift = 0; shift < 32; shift += 8)
        {
            m_value ^= static_cast<std::uint64_t>((value >> shift) & 0xffu);
            m_value *= 0x100000001b3ull;
        }
    }

    void mixFloat(float value) { mix(std::bit_cast<std::uint32_t>(value)); }

    void mixColor(const HudColor& color)
    {
        mixFloat(color.r);
        mixFloat(color.g);
        mixFloat(color.b);
        mixFloat(color.a);
    }

    void mixBytes(std::string_view bytes)
    {
        for (const char byte : bytes)
        {
            m_value ^= static_cast<std::uint64_t>(static_cast<unsigned char>(byte));
            m_value *= 0x100000001b3ull;
        }
    }

    std::uint64_t value() const { return m_value; }

private:
    std::uint64_t m_value = 0xcbf29ce484222325ull;
};

inline std::uint64_t hashOf(const HudDrawList& list)
{
    HudHash hash;
    hash.mix(static_cast<std::uint32_t>(list.commands().size()));
    for (const HudCommand& command : list.commands())
    {
        hash.mix(static_cast<std::uint32_t>(command.kind));
        switch (command.kind)
        {
        case HudCommandKind::Rect:
        {
            const HudRect& rect = list.rects()[command.index];
            hash.mixFloat(rect.x);
            hash.mixFloat(rect.y);
            hash.mixFloat(rect.width);
            hash.mixFloat(rect.height);
            hash.mixColor(rect.color);
            break;
        }
        case HudCommandKind::Line:
        {
            const HudLine& line = list.lines()[command.index];
            hash.mixFloat(line.startX);
            hash.mixFloat(line.startY);
            hash.mixFloat(line.endX);
            hash.mixFloat(line.endY);
            hash.mixFloat(line.thickness);
            hash.mixColor(line.color);
            break;
        }
        case HudCommandKind::Text:
        {
            const HudText& text = list.texts()[command.index];
            hash.mixFloat(text.x);
            hash.mixFloat(text.y);
            hash.mixFloat(text.scale);
            hash.mixColor(text.color);
            hash.mix(text.font);
            hash.mix(text.textLength);
            hash.mixBytes(list.textOf(text));
            break;
        }
        }
    }
    return hash.value();
}

constexpr HudColor opaque(float r, float g, float b)
{
    return HudColor{r, g, b, 1.f};
}

template <TextMeasure MeasureT>
void appendScoreboard(HudDrawList& list, const MeasureT& measure,
    const std::vector<brawlerScoreboardVisualization::ScoreboardRow>& rows, float scale, float backgroundAlpha,
    float canvasWidth, float canvasHeight)
{
    using namespace brawlerScoreboardVisualization;

    if (rows.empty())
        return;

    // ⛔G-01  docs/HudDrawList-guards.md
    const ScoreboardLayout layout = placedScoreboardLayout(ScoreboardLayout{}, scale, rows.size(), canvasWidth, canvasHeight);
    const std::size_t drawnRows = scoreboardDrawnRowCount(layout, rows.size());

    // ⛔G-02  docs/HudDrawList-guards.md
    if (backgroundAlpha > 0.f)
    {
        list.rect(HudColor{kScoreboardBackdropInk.r, kScoreboardBackdropInk.g, kScoreboardBackdropInk.b, backgroundAlpha},
            layout.originX, layout.originY, layout.rowWidth, scoreboardHeight(layout, drawnRows));
    }

    for (std::size_t slot = 0u; slot < drawnRows; ++slot)
    {
        const ScoreboardRow& row = rows[slot];
        // ⛔G-03  docs/HudDrawList-guards.md
        const ScoreboardInk ink = scoreboardRowInk(row.isDead);
        const HudColor color = opaque(ink.r, ink.g, ink.b);
        const float textY = scoreboardRowTopY(layout, slot) + layout.textOffsetY;

        // ⛔G-05  docs/HudDrawList-guards.md
        const ScoreboardInk swatch = scoreboardRowSwatch(row);
        // ⛔G-06  docs/HudDrawList-guards.md
        const ScoreboardSwatchRect swatchRect = scoreboardSwatchRect(layout, slot);
        list.rect(opaque(swatch.r, swatch.g, swatch.b), swatchRect.x, swatchRect.y, swatchRect.width, swatchRect.height);

        const std::string scoreText = std::to_string(row.score);
        // ⛔G-04  docs/HudDrawList-guards.md
        const glm::vec2 scoreSize = measure.size(scoreText, kHudSmallFont, layout.textScale);
        list.text(scoreText, color, layout.originX + layout.scoreRightX - scoreSize.x, textY, kHudSmallFont,
            layout.textScale);

        // ⛔G-07  docs/HudDrawList-guards.md
        if (scoreboardRowDrawsCountdown(row))
        {
            // ⛔G-08  docs/HudDrawList-guards.md
            const std::string statusText = "OUT " + std::to_string(row.ticksUntilRespawn);
            const glm::vec2 statusSize = measure.size(statusText, kHudSmallFont, layout.textScale);
            list.text(statusText, color, layout.originX + layout.statusRightX - statusSize.x, textY, kHudSmallFont,
                layout.textScale);
        }
    }
}

template <TextMeasure MeasureT>
void appendControlsHud(HudDrawList& list, const MeasureT& measure, const dInput::MappingContext& context,
    const brawlerControlsHud::ControlsHudInput& input, float scale, float backgroundAlpha)
{
    using namespace brawlerControlsHud;

    const std::vector<IndicatorRow> rows = indicatorRows(context, input);
    const std::vector<std::string> legend = legendLines(context, input);
    const ControlsHudLayout layout = scaledControlsHudLayout(ControlsHudLayout{}, scale);
    // ⛔G-09  docs/HudDrawList-guards.md
    const HudColor backdropColor{kControlsHudBackdropInk.r, kControlsHudBackdropInk.g, kControlsHudBackdropInk.b,
        backgroundAlpha};

    // ⛔G-10  docs/HudDrawList-guards.md
    const auto paddedRightEdge = [&](std::string_view text, float x)
    {
        return x + measure.size(text, kHudSmallFont, layout.textScale).x + layout.padding;
    };

    float indicatorRight = layout.originX + indicatorPanelWidth(layout, input.legendOpen);
    for (const IndicatorRow& row : rows)
    {
        indicatorRight = std::max(indicatorRight, paddedRightEdge(row.keys, indicatorKeysX(layout)));
        if (!row.label.empty())
            indicatorRight = std::max(indicatorRight, paddedRightEdge(row.label, indicatorLabelX(layout)));
        if (!row.state.empty())
            indicatorRight = std::max(indicatorRight, paddedRightEdge(row.state, indicatorStateX(layout)));
    }

    if (backgroundAlpha > 0.f)
    {
        list.rect(backdropColor, layout.originX, layout.originY, indicatorRight - layout.originX,
            indicatorHeight(layout, rows.size()));
    }

    for (std::size_t index = 0u; index < rows.size(); ++index)
    {
        const ControlsHudInk ink = controlsHudRowInk(rows[index].ink);
        const HudColor color = opaque(ink.r, ink.g, ink.b);
        const float topY = indicatorRowTopY(layout, index);

        list.text(rows[index].keys, color, indicatorKeysX(layout), topY, kHudSmallFont, layout.textScale);
        if (!rows[index].label.empty())
            list.text(rows[index].label, color, indicatorLabelX(layout), topY, kHudSmallFont, layout.textScale);
        if (!rows[index].state.empty())
            list.text(rows[index].state, color, indicatorStateX(layout), topY, kHudSmallFont, layout.textScale);
    }

    if (legend.empty())
        return;

    float legendRight = layout.originX + layout.legendWidth;
    for (const std::string& line : legend)
    {
        if (!line.empty())
            legendRight = std::max(legendRight, paddedRightEdge(line, legendTextX(layout)));
    }

    if (backgroundAlpha > 0.f)
    {
        list.rect(backdropColor, layout.originX, legendTopY(layout, rows.size()), legendRight - layout.originX,
            legendHeight(layout, legend.size()));
    }

    const HudColor legendColor = opaque(kControlsHudNormalInk.r, kControlsHudNormalInk.g, kControlsHudNormalInk.b);
    for (std::size_t index = 0u; index < legend.size(); ++index)
    {
        if (legend[index].empty())
            continue;
        list.text(legend[index], legendColor, legendTextX(layout), legendLineTopY(layout, rows.size(), index),
            kHudSmallFont, layout.textScale);
    }
}

template <TextMeasure MeasureT>
void appendBanner(HudDrawList& list, const MeasureT& measure, std::string_view text, const brawlerJoinScreen::JoinScreenInk& ink,
    float topFraction, float joinScreenScale, float canvasWidth, float canvasHeight)
{
    using namespace brawlerJoinScreen;

    const float scale = joinScreenScale * canvasHeight / kJoinScreenReferenceCanvasHeight;
    const glm::vec2 size = measure.size(text, kHudSmallFont, scale);

    const float padding = kBannerPaddingPixels * scale;
    const float x = (canvasWidth - size.x) * 0.5f;
    const float y = canvasHeight * topFraction;

    list.rect(HudColor{kJoinScreenBackdropInk.r, kJoinScreenBackdropInk.g, kJoinScreenBackdropInk.b, kJoinScreenBackdropAlpha},
        x - padding, y - padding, size.x + 2.f * padding, size.y + 2.f * padding);
    list.text(text, opaque(ink.r, ink.g, ink.b), x, y, kHudSmallFont, scale);
}

template <TextMeasure MeasureT>
void appendLocalPlayerNotice(HudDrawList& list, const MeasureT& measure, std::string_view notice, float joinScreenScale,
    float canvasWidth, float canvasHeight)
{
    appendBanner(list, measure, notice, brawlerJoinScreen::kJoinScreenFocusInk, kLocalPlayerNoticeTopFraction,
        joinScreenScale, canvasWidth, canvasHeight);
}

template <TextMeasure MeasureT>
void appendLocalCoopHint(HudDrawList& list, const MeasureT& measure, std::string_view hint, float joinScreenScale,
    float canvasWidth, float canvasHeight)
{
    appendBanner(list, measure, hint, brawlerJoinScreen::kJoinScreenDimTextInk, kLocalCoopHintTopFraction,
        joinScreenScale, canvasWidth, canvasHeight);
}

// ⛔G-11  docs/HudDrawList-guards.md
template <TextMeasure MeasureT>
void appendJoinScreen(HudDrawList& list, const MeasureT& measure, const brawlerJoinScreen::JoinScreenModel& model,
    std::string_view ownBuildLabel, float joinScreenScale, float canvasWidth, float canvasHeight)
{
    using namespace brawlerJoinScreen;

    const auto inkColor = [](const JoinScreenInk& ink) { return opaque(ink.r, ink.g, ink.b); };

    const std::vector<JoinListEntry> entries = model.listEntries();
    const JoinScreenLayout layout = placedJoinScreenLayout(entries.size(), joinScreenScale, canvasWidth, canvasHeight);
    const JoinFocus focus = model.focus();

    const auto drawLine = [&](const JoinScreenRect& rect, std::string_view text, const HudColor& color, float textScale)
    {
        list.text(text, color, rect.x + layout.textInsetX, rect.y + layout.textOffsetY, kHudSmallFont, textScale);
    };

    list.rect(HudColor{kJoinScreenBackdropInk.r, kJoinScreenBackdropInk.g, kJoinScreenBackdropInk.b, kJoinScreenBackdropAlpha},
        layout.panel.x, layout.panel.y, layout.panel.width, layout.panel.height);

    drawLine(layout.title, kJoinScreenTitle, inkColor(kJoinScreenTextInk), layout.titleTextScale);
    drawLine(layout.buildLabel, buildLabelLine(ownBuildLabel), inkColor(kJoinScreenDimTextInk), layout.scale);

    for (std::size_t row = 0u; row < layout.listRowCount && row < entries.size(); ++row)
    {
        const JoinListEntry& entry = entries[row];
        const JoinScreenRect& rect = layout.listRows[row];
        const bool focused = focus.area == JoinFocusArea::List && focus.listIndex == row;

        if (focused)
            list.rect(inkColor(kJoinScreenFocusInk), rect.x, rect.y, layout.textInsetX * 0.5f, rect.height);

        const std::string label = entry.isThisPc ? entry.label + "   " + entry.address : entry.label;
        drawLine(rect, label, inkColor(focused ? kJoinScreenFocusInk : kJoinScreenTextInk), layout.scale);
    }

    const bool fieldFocused = focus.area == JoinFocusArea::Field;
    list.rect(inkColor(kJoinScreenFieldInk), layout.field.x, layout.field.y, layout.field.width, layout.field.height);
    drawLine(layout.field, model.field().text(), inkColor(kJoinScreenTextInk), layout.scale);

    if (fieldFocused && model.acceptsInput())
    {
        const float caretOffset = measure.size(model.field().textBeforeCursor(), kHudSmallFont, layout.scale).x;
        const float caretWidth = layout.scale * 2.f;
        list.rect(inkColor(kJoinScreenFocusInk), layout.field.x + layout.textInsetX + caretOffset,
            layout.field.y + layout.textOffsetY, (caretWidth < 1.f) ? 1.f : caretWidth,
            layout.field.height - 2.f * layout.textOffsetY);
    }

    const bool buttonFocused = focus.area == JoinFocusArea::JoinButton;
    list.rect(inkColor(buttonFocused ? kJoinScreenFocusInk : kJoinScreenFieldInk), layout.joinButton.x, layout.joinButton.y,
        layout.joinButton.width, layout.joinButton.height);
    {
        const float textWidth = measure.size(kJoinButtonLabel, kHudSmallFont, layout.scale).x;
        list.text(kJoinButtonLabel, inkColor(buttonFocused ? kJoinScreenBackdropInk : kJoinScreenTextInk),
            layout.joinButton.x + (layout.joinButton.width - textWidth) * 0.5f, layout.joinButton.y + layout.textOffsetY,
            kHudSmallFont, layout.scale);
    }

    const JoinStatusLine status = model.statusLine(ownBuildLabel);
    const HudColor statusColor = inkColor(joinStatusInk(status.tone));
    drawLine(layout.statusHeadline, status.text.headline, statusColor, layout.scale);
    drawLine(layout.statusDetail, status.text.detail, statusColor, layout.scale);

    drawLine(layout.hint, localCoopHintText(), inkColor(kJoinScreenDimTextInk), layout.scale);
}

struct MatchHudScoreboard
{
    std::vector<brawlerScoreboardVisualization::ScoreboardRow> rows;
    float scale = brawlerScoreboardVisualization::kScoreboardDefaultScale;
    float backgroundAlpha = brawlerScoreboardVisualization::kScoreboardDefaultBackgroundAlpha;
};

struct MatchHudControls
{
    const dInput::MappingContext* context = nullptr;
    brawlerControlsHud::ControlsHudInput input{};
    float scale = brawlerControlsHud::kControlsHudDefaultScale;
    float backgroundAlpha = brawlerControlsHud::kControlsHudDefaultBackgroundAlpha;
};

struct MatchHud
{
    float canvasWidth = 0.f;
    float canvasHeight = 0.f;
    float joinScreenScale = brawlerJoinScreen::kJoinScreenDefaultScale;
    std::optional<MatchHudScoreboard> scoreboard;
    std::optional<MatchHudControls> controls;
    std::optional<std::string> localPlayerNotice;
    std::optional<std::string> localCoopHint;
};

template <TextMeasure MeasureT>
void appendMatchHud(HudDrawList& list, const MeasureT& measure, const MatchHud& hud)
{
    if (hud.scoreboard.has_value())
    {
        appendScoreboard(list, measure, hud.scoreboard->rows, hud.scoreboard->scale, hud.scoreboard->backgroundAlpha,
            hud.canvasWidth, hud.canvasHeight);
    }
    if (hud.controls.has_value() && hud.controls->context != nullptr)
    {
        appendControlsHud(list, measure, *hud.controls->context, hud.controls->input, hud.controls->scale,
            hud.controls->backgroundAlpha);
    }
    if (hud.localPlayerNotice.has_value())
    {
        appendLocalPlayerNotice(list, measure, *hud.localPlayerNotice, hud.joinScreenScale, hud.canvasWidth,
            hud.canvasHeight);
    }
    if (hud.localCoopHint.has_value())
        appendLocalCoopHint(list, measure, *hud.localCoopHint, hud.joinScreenScale, hud.canvasWidth, hud.canvasHeight);
}

} // namespace hudDrawList
