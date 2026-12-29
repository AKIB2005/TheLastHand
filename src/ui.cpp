#include "ui.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "card_system.hpp"
#include "game.hpp"
#include "raylib.h"
#include "tower_system.hpp"
#include "view.hpp"

namespace {

constexpr int kBarHeight = kWorldH / 14;
constexpr int kMargin = kWorldW / 80;
constexpr int kSlotGap = kMargin / 2;
constexpr int kHudFont = 16;
constexpr int kSlotFont = 12;
constexpr int kHintFont = 15;
constexpr int kButtonFont = 18;
constexpr int kTitleFont = 36;
constexpr int kPromptFont = 20;
constexpr int kCardTitleFont = 18;
constexpr int kCardBodyFont = 14;
constexpr int kSectionFont = 22;
constexpr float kTowerClickRadius = 20.0f;

std::string FitText(const std::string& text, int fontSize, int maxWidth) {
    if (MeasureText(text.c_str(), fontSize) <= maxWidth) {
        return text;
    }
    std::string out = text;
    while (!out.empty() && MeasureText((out + "...").c_str(), fontSize) > maxWidth) {
        out.pop_back();
    }
    return out.empty() ? "..." : out + "...";
}

std::vector<std::string> WrapText(const std::string& text, int fontSize, int maxWidth, int maxLines) {
    std::vector<std::string> lines;
    if (text.empty() || maxWidth <= 0 || maxLines <= 0) {
        return lines;
    }

    std::string current;
    std::size_t pos = 0;
    while (pos < text.size()) {
        while (pos < text.size() && text[pos] == ' ') {
            ++pos;
        }
        if (pos >= text.size()) {
            break;
        }
        std::size_t end = text.find(' ', pos);
        if (end == std::string::npos) {
            end = text.size();
        }
        const std::string word = text.substr(pos, end - pos);
        pos = end;

        const std::string candidate = current.empty() ? word : (current + " " + word);
        if (MeasureText(candidate.c_str(), fontSize) <= maxWidth) {
            current = candidate;
        } else {
            if (!current.empty()) {
                if (static_cast<int>(lines.size()) == maxLines - 1) {
                    lines.push_back(FitText(current + " " + word, fontSize, maxWidth));
                    return lines;
                }
                lines.push_back(current);
                current = word;
            } else {
                if (static_cast<int>(lines.size()) == maxLines - 1) {
                    lines.push_back(FitText(word, fontSize, maxWidth));
                    return lines;
                }
                lines.push_back(FitText(word, fontSize, maxWidth));
                current.clear();
            }
        }
    }
    if (!current.empty()) {
        lines.push_back(FitText(current, fontSize, maxWidth));
    }
    return lines;
}

void DrawWrappedText(const std::string& text, int x, int y, int maxWidth, int maxHeight,
                     int fontSize, Color color) {
    const int lineStep = fontSize + 4;
    const int maxLines = std::max(1, maxHeight / lineStep);
    const std::vector<std::string> lines = WrapText(text, fontSize, maxWidth, maxLines);
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        DrawText(lines[i].c_str(), x, y + i * lineStep, fontSize, color);
    }
}

bool IsOfferVisible(const GameState& state) {
    return (state.phase == Phase::WaveReward || state.phase == Phase::LevelReward) &&
           !state.pending.Active() && state.pendingJoker.empty() && !state.offered.empty();
}

bool IsModalOverlayVisible(const GameState& state) {
    return IsOfferVisible(state) || !state.pendingJoker.empty() ||
           state.phase == Phase::Won || state.phase == Phase::Lost;
}

Rectangle StartButtonRect() {
    const float w = static_cast<float>(kWorldW) / 6.0f;
    const float h = static_cast<float>(kBarHeight);
    const float x = static_cast<float>(kWorldW - kMargin) - w;
    const float y = static_cast<float>(kWorldH - kBarHeight) - h - static_cast<float>(kMargin);
    return {x, y, w, h};
}

Rectangle JokerSlotRect(int index) {
    const int areaW = (kWorldW / 2) - kMargin;
    const int slotW = (areaW - kSlotGap * (kMaxJokers - 1)) / kMaxJokers;
    const int slotH = kBarHeight - kMargin;
    const int slotY = (kBarHeight - slotH) / 2;
    const int startX = kWorldW - kMargin - areaW;
    const int x = startX + index * (slotW + kSlotGap);
    return {static_cast<float>(x), static_cast<float>(slotY),
            static_cast<float>(slotW), static_cast<float>(slotH)};
}

Rectangle CardOfferRect(int index, int count) {
    const int safeCount = std::max(1, count);
    const int gap = kMargin * 2;
    const int maxRowW = kWorldW - kMargin * 6;
    const int cardW = std::min(kWorldW / 4, (maxRowW - gap * (safeCount - 1)) / safeCount);
    const int cardH = kWorldH / 2;
    const int totalW = cardW * safeCount + gap * (safeCount - 1);
    const int startX = (kWorldW - totalW) / 2;
    const int y = kBarHeight + (kWorldH - kBarHeight - cardH) / 2 + kMargin;
    const int x = startX + index * (cardW + gap);
    return {static_cast<float>(x), static_cast<float>(y),
            static_cast<float>(cardW), static_cast<float>(cardH)};
}

Rectangle WaitingJokerRect() {
    const int w = kWorldW / 3;
    const int h = kWorldH / 4;
    const int x = (kWorldW - w) / 2;
    const int y = kBarHeight + kMargin * 4;
    return {static_cast<float>(x), static_cast<float>(y),
            static_cast<float>(w), static_cast<float>(h)};
}

Rectangle HeldJokerReplaceRect(int index, int count) {
    const int safeCount = std::max(1, count);
    const int gap = kMargin;
    const int rowW = kWorldW - kMargin * 4;
    const int cardW = (rowW - gap * (safeCount - 1)) / safeCount;
    const int cardH = kWorldH / 3;
    const int totalW = cardW * safeCount + gap * (safeCount - 1);
    const int startX = (kWorldW - totalW) / 2;
    const int y = kBarHeight + kMargin * 6 + kWorldH / 4;
    const int x = startX + index * (cardW + gap);
    return {static_cast<float>(x), static_cast<float>(y),
            static_cast<float>(cardW), static_cast<float>(cardH)};
}

const char* PhaseHint(const GameState& state) {
    switch (state.phase) {
        case Phase::Ready:
            return "Click Start or press Space to begin the wave";
        case Phase::Wave:
            return "Defend the path until the wave ends";
        case Phase::WaveReward:
            return state.pending.Active() ? "Click a tower to apply the card"
                                          : "Choose a reward card";
        case Phase::LevelReward:
            if (!state.pendingJoker.empty()) {
                return "Click a joker slot to replace it";
            }
            return state.pending.Active() ? "Click a tower to apply the card"
                                          : "Choose a joker reward";
        case Phase::Won:
            return "Run complete - press R to play again";
        case Phase::Lost:
            return "Out of lives - press R to play again";
    }
    return "";
}

std::string TowerPickMessage(const GameState& state) {
    const CardDef* card = state.data.FindCard(state.pending.cardId);
    if (!card || state.pending.effect < 0 ||
        state.pending.effect >= static_cast<int>(card->effects.size())) {
        return "Pick a tower";
    }

    const Effect& eff = card->effects[state.pending.effect];
    switch (eff.type) {
        case EffectType::LevelUp: {
            if (eff.target.empty() || eff.target == "any") {
                return "Pick a tower to level up";
            }
            const TowerDef* targetDef = state.data.FindTower(eff.target);
            const std::string targetName = targetDef ? targetDef->name : eff.target;
            return "Pick a " + targetName + " tower to level up";
        }
        case EffectType::Merge:
            if (state.pending.slots.empty()) {
                return "Pick the first tower to merge";
            }
            return "Pick a second matching tower to merge";
        case EffectType::ChangeTower: {
            const TowerDef* toDef = state.data.FindTower(eff.to);
            const std::string toName = toDef ? toDef->name : eff.to;
            if (toName.empty()) {
                return "Pick a tower to retrain";
            }
            return "Pick a tower to turn into " + toName;
        }
        default:
            return "Pick a tower";
    }
}

int FindClickedTowerSlot(const GameState& state, Vector2 mouse) {
    int bestSlot = -1;
    float bestDistSq = kTowerClickRadius * kTowerClickRadius;
    for (int i = 0; i < static_cast<int>(state.slots.size()); ++i) {
        const Vec2& pos = state.slots[i].pos;
        const float dx = mouse.x - pos.x;
        const float dy = mouse.y - pos.y;
        const float distSq = dx * dx + dy * dy;
        if (distSq <= bestDistSq) {
            bestDistSq = distSq;
            bestSlot = i;
        }
    }
    return bestSlot;
}

int FindHoveredTowerSlot(const GameState& state, Vector2 mouse) {
    int bestSlot = -1;
    float bestDistSq = kTowerClickRadius * kTowerClickRadius;
    for (int i = 0; i < static_cast<int>(state.slots.size()); ++i) {
        const auto& slot = state.slots[i];
        if (!slot.tower || !slot.tower->def) {
            continue;
        }
        const float dx = mouse.x - slot.pos.x;
        const float dy = mouse.y - slot.pos.y;
        const float distSq = dx * dx + dy * dy;
        if (distSq <= bestDistSq) {
            bestDistSq = distSq;
            bestSlot = i;
        }
    }
    return bestSlot;
}

int FindHoveredJokerSlot(const GameState& state, Vector2 mouse) {
    if (state.phase == Phase::Won || state.phase == Phase::Lost) {
        return -1;
    }
    const int count = std::min(kMaxJokers, static_cast<int>(state.jokers.size()));
    for (int i = 0; i < count; ++i) {
        if (CheckCollisionPointRec(mouse, JokerSlotRect(i))) {
            return i;
        }
    }
    return -1;
}

// ---- HUD & overlays ----

void DrawHud(const GameState& state) {
    DrawRectangle(0, 0, kWorldW, kBarHeight, Fade(BLACK, 0.72f));
    DrawLine(0, kBarHeight, kWorldW, kBarHeight, Fade(RAYWHITE, 0.25f));

    const int totalLevels = static_cast<int>(state.run.levels.size());
    const int shownLevel = (totalLevels > 0) ? std::min(state.levelIndex + 1, totalLevels) : 0;
    const int totalWaves = state.TotalWaves();
    const int shownWave = (totalWaves > 0) ? std::min(state.wave + 1, totalWaves) : 0;

    const char* text = TextFormat("Lvl %d/%d  Wave %d/%d  Lives %d  Coins %d",
                                  shownLevel, totalLevels, shownWave, totalWaves,
                                  state.lives, state.coins);
    const int textY = (kBarHeight - kHudFont) / 2;
    DrawText(text, kMargin, textY, kHudFont, RAYWHITE);
}

void DrawJokers(const GameState& state) {
    const int hoveredJoker = FindHoveredJokerSlot(state, WorldMouse());
    for (int i = 0; i < kMaxJokers; ++i) {
        const Rectangle rect = JokerSlotRect(i);
        const int x = static_cast<int>(rect.x);
        const int slotY = static_cast<int>(rect.y);
        const int slotW = static_cast<int>(rect.width);
        const int slotH = static_cast<int>(rect.height);
        const bool filled = i < static_cast<int>(state.jokers.size());
        const bool hovered = filled && (i == hoveredJoker);

        const char* label = "Empty";
        Color fill = Fade(BLACK, 0.35f);
        Color border = Fade(LIGHTGRAY, 0.45f);
        Color textColor = Fade(LIGHTGRAY, 0.7f);

        if (filled) {
            const CardDef* card = state.data.FindCard(state.jokers[i].id);
            label = card ? card->name.c_str() : state.jokers[i].id.c_str();
            fill = hovered ? Color{60, 70, 94, 245} : Color{45, 52, 70, 235};
            border = hovered ? Color{255, 238, 128, 255} : GOLD;
            textColor = RAYWHITE;
        }

        DrawRectangle(x, slotY, slotW, slotH, fill);
        DrawRectangleLinesEx(rect, hovered ? 2.0f : 1.0f, border);

        const int maxTextW = std::max(0, slotW - 4);
        const std::string shown = FitText(label, kSlotFont, maxTextW);
        const int textW = MeasureText(shown.c_str(), kSlotFont);
        const int textX = x + std::max(2, (slotW - textW) / 2);
        const int textY = slotY + (slotH - kSlotFont) / 2;
        DrawText(shown.c_str(), textX, textY, kSlotFont, textColor);
    }
}

void DrawStartButton(const GameState& state) {
    if (state.phase != Phase::Ready) {
        return;
    }

    const Rectangle btn = StartButtonRect();
    const bool hovered = CheckCollisionPointRec(WorldMouse(), btn);
    const Color fill = hovered ? Color{67, 160, 71, 245} : Color{46, 125, 50, 235};

    DrawRectangleRec(btn, fill);
    DrawRectangleLinesEx(btn, 2.0f, RAYWHITE);

    const char* label = "Start (Space)";
    const int textW = MeasureText(label, kButtonFont);
    const int textX = static_cast<int>(btn.x) + (static_cast<int>(btn.width) - textW) / 2;
    const int textY = static_cast<int>(btn.y) + (static_cast<int>(btn.height) - kButtonFont) / 2;
    DrawText(label, textX, textY, kButtonFont, RAYWHITE);
}

void DrawHint(const GameState& state) {
    const char* hint = PhaseHint(state);
    if (!hint || hint[0] == '\0') {
        return;
    }

    const int padX = kMargin;
    const int boxH = kBarHeight - kSlotGap;
    const int boxW = MeasureText(hint, kHintFont) + padX * 2;
    const int x = kMargin;
    const int y = kWorldH - boxH - kSlotGap;

    DrawRectangle(x, y, boxW, boxH, Fade(BLACK, 0.65f));
    DrawRectangleLines(x, y, boxW, boxH, Fade(RAYWHITE, 0.25f));
    DrawText(hint, x + padX, y + (boxH - kHintFont) / 2, kHintFont, RAYWHITE);
}

void DrawEndOverlay(const GameState& state) {
    if (state.phase != Phase::Won && state.phase != Phase::Lost) {
        return;
    }

    DrawRectangle(0, 0, kWorldW, kWorldH, Fade(BLACK, 0.72f));

    const int panelW = kWorldW / 3;
    const int panelH = kWorldH / 4;
    const int px = (kWorldW - panelW) / 2;
    const int py = (kWorldH - panelH) / 2;

    const bool won = (state.phase == Phase::Won);
    const char* title = won ? "You Won!" : "You Lost";
    const Color accent = won ? GOLD : Color{239, 83, 80, 255};

    DrawRectangle(px, py, panelW, panelH, Color{24, 28, 36, 240});
    DrawRectangleLines(px, py, panelW, panelH, accent);

    const int titleW = MeasureText(title, kTitleFont);
    DrawText(title, px + (panelW - titleW) / 2, py + panelH / 5, kTitleFont, accent);

    const char* prompt = "R: play again";
    const int promptW = MeasureText(prompt, kPromptFont);
    DrawText(prompt, px + (panelW - promptW) / 2, py + (panelH * 3) / 5, kPromptFont, RAYWHITE);
}

// ---- Card screen, tower picking & joker replacement ----

void DrawCardPanel(const Rectangle& rect, const std::string& header, const std::string& name,
                   const std::string& description, Color fill, Color border, Color titleColor) {
    const int x = static_cast<int>(rect.x);
    const int y = static_cast<int>(rect.y);
    const int w = static_cast<int>(rect.width);
    const int h = static_cast<int>(rect.height);
    const int pad = kMargin;
    const int innerW = std::max(0, w - pad * 2);

    DrawRectangle(x, y, w, h, fill);
    DrawRectangleLinesEx(rect, 2.0f, border);

    int cursorY = y + pad;
    if (!header.empty()) {
        const std::string fittedHeader = FitText(header, kSlotFont, innerW);
        DrawText(fittedHeader.c_str(), x + pad, cursorY, kSlotFont, Fade(LIGHTGRAY, 0.85f));
        cursorY += kSlotFont + kSlotGap;
    }

    const std::string fittedName = FitText(name, kCardTitleFont, innerW);
    DrawText(fittedName.c_str(), x + pad, cursorY, kCardTitleFont, titleColor);
    cursorY += kCardTitleFont + kSlotGap;

    DrawLine(x + pad, cursorY, x + w - pad, cursorY, Fade(RAYWHITE, 0.25f));
    cursorY += kSlotGap + 2;

    const int bodyH = std::max(0, (y + h - pad) - cursorY);
    DrawWrappedText(description, x + pad, cursorY, innerW, bodyH, kCardBodyFont, RAYWHITE);
}

void DrawCardOfferScreen(const GameState& state) {
    if (!IsOfferVisible(state)) {
        return;
    }

    DrawRectangle(0, kBarHeight, kWorldW, kWorldH - kBarHeight, Fade(BLACK, 0.62f));

    const bool isLevelReward = (state.phase == Phase::LevelReward);
    const char* heading = isLevelReward ? "Choose a Joker (Click or press 1-3)"
                                        : "Choose a Card (Click or press 1-3)";
    const int headingW = MeasureText(heading, kSectionFont);
    DrawText(heading, (kWorldW - headingW) / 2, kBarHeight + kMargin * 2, kSectionFont,
             isLevelReward ? GOLD : RAYWHITE);

    const int count = static_cast<int>(state.offered.size());
    for (int i = 0; i < count; ++i) {
        const std::string& id = state.offered[i];
        const CardDef* card = state.data.FindCard(id);
        const std::string name = card ? card->name : id;
        const std::string desc = card ? card->description : "";
        const std::string badge = TextFormat("[%d]", i + 1);

        const Color fill = isLevelReward ? Color{42, 40, 56, 245} : Color{28, 36, 48, 245};
        const Color border = isLevelReward ? GOLD : Color{120, 175, 225, 255};
        const Color titleColor = isLevelReward ? GOLD : RAYWHITE;

        DrawCardPanel(CardOfferRect(i, count), badge, name, desc, fill, border, titleColor);
    }
}

void DrawTowerPickPrompt(const GameState& state) {
    if (!state.pending.Active()) {
        return;
    }

    const std::string msg = TowerPickMessage(state);
    const int padX = kMargin * 2;
    const int boxH = kBarHeight;
    const int maxBoxW = kWorldW - kMargin * 4;
    const std::string shown = FitText(msg, kPromptFont, std::max(0, maxBoxW - padX * 2));
    const int boxW = MeasureText(shown.c_str(), kPromptFont) + padX * 2;
    const int x = (kWorldW - boxW) / 2;
    const int y = kBarHeight + kMargin;

    DrawRectangle(x, y, boxW, boxH, Color{24, 30, 42, 235});
    DrawRectangleLines(x, y, boxW, boxH, GOLD);
    DrawText(shown.c_str(), x + padX, y + (boxH - kPromptFont) / 2, kPromptFont, RAYWHITE);
}

void DrawJokerReplaceScreen(const GameState& state) {
    if (state.pendingJoker.empty()) {
        return;
    }

    DrawRectangle(0, kBarHeight, kWorldW, kWorldH - kBarHeight, Fade(BLACK, 0.72f));

    const char* heading = "Jokers Full - Click a Held Joker to Replace It";
    const int headingW = MeasureText(heading, kSectionFont);
    DrawText(heading, (kWorldW - headingW) / 2, kBarHeight + kMargin, kSectionFont, GOLD);

    const CardDef* waiting = state.data.FindCard(state.pendingJoker);
    const std::string waitName = waiting ? waiting->name : state.pendingJoker;
    const std::string waitDesc = waiting ? waiting->description : "";
    DrawCardPanel(WaitingJokerRect(), "Waiting Joker", waitName, waitDesc,
                  Color{50, 44, 32, 245}, GOLD, GOLD);

    const int heldCount = static_cast<int>(state.jokers.size());
    for (int i = 0; i < heldCount; ++i) {
        const std::string& id = state.jokers[i].id;
        const CardDef* held = state.data.FindCard(id);
        const std::string name = held ? held->name : id;
        const std::string desc = held ? held->description : "";
        const std::string badge = TextFormat("Replace #%d", i + 1);

        DrawCardPanel(HeldJokerReplaceRect(i, heldCount), badge, name, desc,
                      Color{34, 40, 56, 245}, LIGHTGRAY, RAYWHITE);
    }
}

// ---- Target highlights & hover tooltips ----

bool IsPendingChosenSlot(const GameState& state, int slot) {
    return std::find(state.pending.slots.begin(), state.pending.slots.end(), slot) !=
           state.pending.slots.end();
}

const Tower* HoveredTower(const GameState& state, const UiState& ui) {
    if (IsModalOverlayVisible(state) || ui.hoverSlot < 0 ||
        ui.hoverSlot >= static_cast<int>(state.slots.size())) {
        return nullptr;
    }
    const auto& tower = state.slots[ui.hoverSlot].tower;
    return (tower && tower->def) ? &*tower : nullptr;
}

Color TowerAccentColor(const TowerDef& def) {
    return Color{
        static_cast<unsigned char>(std::clamp(def.color[0], 0, 255)),
        static_cast<unsigned char>(std::clamp(def.color[1], 0, 255)),
        static_cast<unsigned char>(std::clamp(def.color[2], 0, 255)),
        255,
    };
}

std::string FormatStatValue(float value) {
    const float rounded = std::round(value);
    if (std::fabs(value - rounded) < 0.05f) {
        return TextFormat("%.0f", rounded);
    }
    const float tenth = std::round(value * 10.0f) / 10.0f;
    if (std::fabs(value - tenth) < 0.01f) {
        return TextFormat("%.1f", tenth);
    }
    return TextFormat("%.2f", value);
}

Color StatDeltaColor(float effective, float base) {
    constexpr float kEps = 0.01f;
    if (effective > base + kEps) {
        return Color{129, 230, 140, 255};
    }
    if (effective < base - kEps) {
        return Color{255, 138, 128, 255};
    }
    return RAYWHITE;
}

Vector2 PlaceTooltipBox(float anchorX, float anchorY, float anchorOffset,
                        float panelW, float panelH, int minY) {
    float x = anchorX + anchorOffset;
    if (x + panelW > static_cast<float>(kWorldW - kMargin)) {
        x = anchorX - anchorOffset - panelW;
    }
    x = std::clamp(x, static_cast<float>(kMargin),
                   static_cast<float>(kWorldW - kMargin) - panelW);

    float y = anchorY - panelH * 0.5f;
    const float topLimit = static_cast<float>(minY);
    const float bottomLimit = static_cast<float>(kWorldH - kMargin) - panelH;
    y = std::clamp(y, topLimit, std::max(topLimit, bottomLimit));
    return Vector2{x, y};
}

void DrawTowerTargets(const GameState& state, const UiState& ui) {
    if (!state.pending.Active() || IsModalOverlayVisible(state)) {
        return;
    }

    const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(GetTime()) * 5.0f);
    for (int i = 0; i < static_cast<int>(state.slots.size()); ++i) {
        const Vector2 center{state.slots[i].pos.x, state.slots[i].pos.y};
        const bool chosen = IsPendingChosenSlot(state, i);
        const bool valid = CanChooseTower(state, i);
        const bool hovered = (i == ui.hoverSlot);

        if (chosen) {
            const Color chosenColor{64, 224, 255, 255};
            DrawCircleV(center, 22.0f, Fade(chosenColor, 0.20f));
            DrawRing(center, 19.5f, 23.0f, 0.0f, 360.0f, 48, chosenColor);
            DrawRing(center, 25.0f, 27.5f, 0.0f, 360.0f, 48, Fade(RAYWHITE, 0.85f));

            const char* tag = "Selected";
            const int tagFont = 11;
            const int tagW = MeasureText(tag, tagFont);
            const int pillW = tagW + 10;
            const int pillH = 15;
            const int pillX = std::clamp(static_cast<int>(center.x) - pillW / 2,
                                         kMargin, kWorldW - kMargin - pillW);
            const int pillY = std::max(kBarHeight + 2, static_cast<int>(center.y) - 38);
            DrawRectangle(pillX, pillY, pillW, pillH, Color{18, 42, 54, 235});
            DrawRectangleLines(pillX, pillY, pillW, pillH, chosenColor);
            DrawText(tag, pillX + 5, pillY + 2, tagFont, chosenColor);
            continue;
        }

        if (!valid) {
            continue;
        }

        const Color validColor = hovered ? Color{255, 238, 120, 255} : GOLD;
        const float innerR = 20.0f;
        const float outerR = hovered ? 25.5f : (23.0f + pulse * 2.2f);
        DrawCircleV(center, innerR, Fade(validColor, hovered ? 0.22f : 0.14f));
        DrawRing(center, innerR, outerR, 0.0f, 360.0f, 48, Fade(validColor, 0.92f));
    }
}

void DrawTowerRange(const GameState& state, const UiState& ui) {
    const Tower* tower = HoveredTower(state, ui);
    if (!tower) {
        return;
    }

    const Vector2 center{state.slots[ui.hoverSlot].pos.x, state.slots[ui.hoverSlot].pos.y};
    const TowerStats stats = EffectiveStats(state, *tower);
    const Color accent = TowerAccentColor(*tower->def);

    DrawCircleV(center, stats.range, Fade(accent, 0.10f));
    DrawRing(center, std::max(0.0f, stats.range - 2.0f), stats.range,
             0.0f, 360.0f, 72, Fade(accent, 0.72f));
    DrawCircleLinesV(center, stats.range, Fade(RAYWHITE, 0.50f));

    if (!state.pending.Active()) {
        DrawRing(center, 18.5f, 21.0f, 0.0f, 360.0f, 40, Fade(RAYWHITE, 0.85f));
    }
}

struct StatRow {
    const char* label;
    std::string value;
    Color valueColor;
};

void DrawTowerPanel(const GameState& state, const UiState& ui) {
    const Tower* tower = HoveredTower(state, ui);
    if (!tower) {
        return;
    }

    const TowerDef& def = *tower->def;
    const TowerStats stats = EffectiveStats(state, *tower);
    const int levelIdx = std::clamp(tower->level, 1, static_cast<int>(def.levels.size())) - 1;
    const TowerLevelStats& base = def.levels[levelIdx];

    std::vector<StatRow> rows;
    rows.push_back({"Damage", FormatStatValue(stats.damage), StatDeltaColor(stats.damage, base.damage)});
    rows.push_back({"Range", FormatStatValue(stats.range), StatDeltaColor(stats.range, base.range)});
    rows.push_back({"Fire rate", FormatStatValue(stats.fireRate) + "/s",
                    StatDeltaColor(stats.fireRate, base.fireRate)});
    if (stats.splashRadius > 0.0f) {
        rows.push_back({"Splash", FormatStatValue(stats.splashRadius), Color{255, 200, 120, 255}});
    }
    if (stats.slowFactor > 0.0f) {
        const int pct = static_cast<int>(std::lround(stats.slowFactor * 100.0f));
        const std::string slowText = (stats.slowDuration > 0.0f)
                                         ? TextFormat("%d%% (%ss)", pct,
                                                      FormatStatValue(stats.slowDuration).c_str())
                                         : TextFormat("%d%%", pct);
        rows.push_back({"Slow", slowText, Color{135, 220, 255, 255}});
    }

    constexpr int kTitleSize = 15;
    constexpr int kRowSize = 13;
    constexpr int kPad = 10;
    constexpr int kColGap = 16;
    constexpr int kRowStep = 17;

    const std::string levelText = TextFormat("Lv %d", tower->level);
    int contentW = MeasureText(def.name.c_str(), kTitleSize) + kColGap +
                   MeasureText(levelText.c_str(), kRowSize);
    for (const StatRow& row : rows) {
        const int rowW = MeasureText(row.label, kRowSize) + kColGap +
                         MeasureText(row.value.c_str(), kRowSize);
        contentW = std::max(contentW, rowW);
    }

    const int panelW = std::max(176, contentW + kPad * 2);
    const int panelH = kPad + kTitleSize + 6 + 6 + static_cast<int>(rows.size()) * kRowStep + kPad - 4;
    const Vec2& pos = state.slots[ui.hoverSlot].pos;
    const Vector2 origin = PlaceTooltipBox(pos.x, pos.y, 26.0f,
                                           static_cast<float>(panelW),
                                           static_cast<float>(panelH),
                                           kBarHeight + kSlotGap);
    const int px = static_cast<int>(origin.x);
    const int py = static_cast<int>(origin.y);
    const Color accent = TowerAccentColor(def);

    DrawRectangle(px, py, panelW, panelH, Color{22, 27, 38, 244});
    DrawRectangle(px, py, 3, panelH, accent);
    DrawRectangleLines(px, py, panelW, panelH, Fade(RAYWHITE, 0.35f));

    int cursorY = py + kPad;
    const int innerLeft = px + kPad + 2;
    const int innerRight = px + panelW - kPad;
    const int maxNameW = std::max(40, (innerRight - innerLeft) - MeasureText(levelText.c_str(), kRowSize) - 8);
    const std::string shownName = FitText(def.name, kTitleSize, maxNameW);
    DrawText(shownName.c_str(), innerLeft, cursorY, kTitleSize, RAYWHITE);
    const int levelW = MeasureText(levelText.c_str(), kRowSize);
    DrawText(levelText.c_str(), innerRight - levelW, cursorY + 1, kRowSize, GOLD);

    cursorY += kTitleSize + 5;
    DrawLine(innerLeft, cursorY, innerRight, cursorY, Fade(RAYWHITE, 0.20f));
    cursorY += 6;

    for (const StatRow& row : rows) {
        DrawText(row.label, innerLeft, cursorY, kRowSize, Fade(LIGHTGRAY, 0.90f));
        const int valW = MeasureText(row.value.c_str(), kRowSize);
        DrawText(row.value.c_str(), innerRight - valW, cursorY, kRowSize, row.valueColor);
        cursorY += kRowStep;
    }
}

void DrawJokerPanel(const GameState& state) {
    const int hovered = FindHoveredJokerSlot(state, WorldMouse());
    if (hovered < 0) {
        return;
    }

    const std::string& id = state.jokers[hovered].id;
    const CardDef* card = state.data.FindCard(id);
    const std::string name = card ? card->name : id;
    const std::string desc = (card && !card->description.empty())
                                 ? card->description
                                 : "No description";

    constexpr int kPanelW = 240;
    constexpr int kPad = 10;
    constexpr int kTitleSize = 15;
    constexpr int kBodySize = 13;
    constexpr int kLineStep = kBodySize + 4;
    const int innerW = kPanelW - kPad * 2;

    const std::string shownName = FitText(name, kTitleSize, innerW);
    const std::vector<std::string> lines = WrapText(desc, kBodySize, innerW, 6);
    const int bodyLines = std::max(1, static_cast<int>(lines.size()));
    const int panelH = kPad + kTitleSize + 5 + 6 + bodyLines * kLineStep + kPad - 4;

    const Rectangle slotRect = JokerSlotRect(hovered);
    const float desiredX = slotRect.x + (slotRect.width - static_cast<float>(kPanelW)) * 0.5f;
    const float x = std::clamp(desiredX, static_cast<float>(kMargin),
                               static_cast<float>(kWorldW - kMargin - kPanelW));
    const float y = static_cast<float>(kBarHeight + kSlotGap);
    const int px = static_cast<int>(x);
    const int py = static_cast<int>(y);

    DrawRectangle(px, py, kPanelW, panelH, Color{26, 32, 46, 246});
    DrawRectangleLines(px, py, kPanelW, panelH, GOLD);

    int cursorY = py + kPad;
    DrawText(shownName.c_str(), px + kPad, cursorY, kTitleSize, GOLD);
    cursorY += kTitleSize + 5;
    DrawLine(px + kPad, cursorY, px + kPanelW - kPad, cursorY, Fade(GOLD, 0.35f));
    cursorY += 6;

    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        DrawText(lines[i].c_str(), px + kPad, cursorY + i * kLineStep, kBodySize, RAYWHITE);
    }
}

// ---- Input handlers ----

void HandleStartInput(GameState& state) {
    if (IsKeyPressed(KEY_SPACE) ||
        (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
         CheckCollisionPointRec(WorldMouse(), StartButtonRect()))) {
        PressStart(state);
    }
}

void HandleOfferInput(GameState& state) {
    const int count = static_cast<int>(state.offered.size());
    const int keyLimit = std::min(count, 3);
    for (int i = 0; i < keyLimit; ++i) {
        if (IsKeyPressed(KEY_ONE + i) || IsKeyPressed(KEY_KP_1 + i)) {
            PickCard(state, i);
            return;
        }
    }

    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        return;
    }
    const Vector2 mouse = WorldMouse();
    for (int i = 0; i < count; ++i) {
        if (CheckCollisionPointRec(mouse, CardOfferRect(i, count))) {
            PickCard(state, i);
            return;
        }
    }
}

void HandleTowerPickInput(GameState& state) {
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        return;
    }
    const int slot = FindClickedTowerSlot(state, WorldMouse());
    if (slot >= 0) {
        ChooseTower(state, slot);
    }
}

void HandleJokerReplaceInput(GameState& state) {
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        return;
    }
    const Vector2 mouse = WorldMouse();
    const int heldCount = static_cast<int>(state.jokers.size());
    for (int i = 0; i < heldCount; ++i) {
        if (CheckCollisionPointRec(mouse, HeldJokerReplaceRect(i, heldCount)) ||
            CheckCollisionPointRec(mouse, JokerSlotRect(i))) {
            ReplaceJoker(state, i);
            return;
        }
    }
}

} // namespace

void HandleInput(GameState& state, UiState& ui) {
    if (state.phase == Phase::Ready) {
        HandleStartInput(state);
    } else if (!state.pendingJoker.empty()) {
        HandleJokerReplaceInput(state);
    } else if (state.pending.Active()) {
        HandleTowerPickInput(state);
    } else if (IsOfferVisible(state)) {
        HandleOfferInput(state);
    }
    ui.hoverSlot = IsModalOverlayVisible(state) ? -1 : FindHoveredTowerSlot(state, WorldMouse());
}

void DrawUi(const GameState& state, const UiState& ui) {
    DrawTowerTargets(state, ui);
    DrawTowerRange(state, ui);
    DrawHud(state);
    DrawJokers(state);
    DrawStartButton(state);
    DrawCardOfferScreen(state);
    DrawTowerPickPrompt(state);
    DrawJokerReplaceScreen(state);
    DrawHint(state);
    DrawTowerPanel(state, ui);
    DrawJokerPanel(state);
    DrawEndOverlay(state);
}
