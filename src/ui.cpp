#include "ui.hpp"

#include <algorithm>
#include <string>

#include "game.hpp"
#include "raylib.h"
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

Rectangle StartButtonRect() {
    const float w = static_cast<float>(kWorldW) / 6.0f;
    const float h = static_cast<float>(kBarHeight);
    const float x = static_cast<float>(kWorldW - kMargin) - w;
    const float y = static_cast<float>(kWorldH - kBarHeight) - h - static_cast<float>(kMargin);
    return {x, y, w, h};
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
    const int areaW = (kWorldW / 2) - kMargin;
    const int slotW = (areaW - kSlotGap * (kMaxJokers - 1)) / kMaxJokers;
    const int slotH = kBarHeight - kMargin;
    const int slotY = (kBarHeight - slotH) / 2;
    const int startX = kWorldW - kMargin - areaW;

    for (int i = 0; i < kMaxJokers; ++i) {
        const int x = startX + i * (slotW + kSlotGap);
        const bool filled = i < static_cast<int>(state.jokers.size());

        const char* label = "Empty";
        Color fill = Fade(BLACK, 0.35f);
        Color border = Fade(LIGHTGRAY, 0.45f);
        Color textColor = Fade(LIGHTGRAY, 0.7f);

        if (filled) {
            const CardDef* card = state.data.FindCard(state.jokers[i].id);
            label = card ? card->name.c_str() : state.jokers[i].id.c_str();
            fill = Color{45, 52, 70, 235};
            border = GOLD;
            textColor = RAYWHITE;
        }

        DrawRectangle(x, slotY, slotW, slotH, fill);
        DrawRectangleLines(x, slotY, slotW, slotH, border);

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

} // namespace

void HandleInput(GameState& state, UiState&) {
    if (state.phase != Phase::Ready) {
        return;
    }
    if (IsKeyPressed(KEY_SPACE) ||
        (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
         CheckCollisionPointRec(WorldMouse(), StartButtonRect()))) {
        PressStart(state);
    }
}

void DrawUi(const GameState& state, const UiState&) {
    DrawHud(state);
    DrawJokers(state);
    DrawStartButton(state);
    DrawHint(state);
    DrawEndOverlay(state);
}
