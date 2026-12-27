#include "ui.hpp"

#include <algorithm>
#include <string>

#include "game.hpp"
#include "raylib.h"
#include "view.hpp"

namespace {

constexpr Rectangle kStartButtonRect = {
    static_cast<float>(kWorldW) - 180.0f,
    static_cast<float>(kWorldH) - 72.0f,
    164.0f,
    40.0f,
};

std::string FitText(const std::string& text, int fontSize, int maxWidth) {
    if (MeasureText(text.c_str(), fontSize) <= maxWidth) {
        return text;
    }
    const std::string ellipsis = "...";
    std::string out = text;
    while (!out.empty() && MeasureText((out + ellipsis).c_str(), fontSize) > maxWidth) {
        out.pop_back();
    }
    return out.empty() ? ellipsis : (out + ellipsis);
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
    DrawRectangle(0, 0, kWorldW, 38, Fade(BLACK, 0.72f));
    DrawLine(0, 38, kWorldW, 38, Fade(RAYWHITE, 0.25f));

    const int totalLevels = static_cast<int>(state.run.levels.size());
    const int shownLevel = (totalLevels > 0) ? std::min(state.levelIndex + 1, totalLevels) : 0;
    const int totalWaves = state.TotalWaves();
    const int shownWave = (totalWaves > 0) ? std::min(state.wave + 1, totalWaves) : 0;

    const char* hudText = TextFormat("Lvl %d/%d  Wave %d/%d  Lives %d  Coins %d",
                                     shownLevel, totalLevels, shownWave, totalWaves,
                                     state.lives, state.coins);
    DrawText(hudText, 12, 11, 16, RAYWHITE);
}

void DrawJokers(const GameState& state) {
    constexpr int kSlotY = 6;
    constexpr int kSlotW = 94;
    constexpr int kSlotH = 26;
    constexpr int kGap = 5;
    constexpr int kStartX = 460;
    constexpr int kFontSize = 12;

    const char* countText = TextFormat("Jokers %d/%d",
                                       static_cast<int>(state.jokers.size()), kMaxJokers);
    const int countW = MeasureText(countText, 13);
    DrawText(countText, kStartX - countW - 8, 13, 13, LIGHTGRAY);

    for (int i = 0; i < kMaxJokers; ++i) {
        const int x = kStartX + i * (kSlotW + kGap);
        const bool filled = i < static_cast<int>(state.jokers.size());

        if (filled) {
            const CardDef* card = state.data.FindCard(state.jokers[i].id);
            const std::string rawName = card ? card->name : state.jokers[i].id;
            const std::string label = FitText(rawName, kFontSize, kSlotW - 8);

            DrawRectangle(x, kSlotY, kSlotW, kSlotH, Color{45, 52, 70, 235});
            DrawRectangleLines(x, kSlotY, kSlotW, kSlotH, GOLD);
            const int textW = MeasureText(label.c_str(), kFontSize);
            DrawText(label.c_str(), x + (kSlotW - textW) / 2, kSlotY + 7, kFontSize, RAYWHITE);
        } else {
            DrawRectangle(x, kSlotY, kSlotW, kSlotH, Fade(BLACK, 0.35f));
            DrawRectangleLines(x, kSlotY, kSlotW, kSlotH, Fade(LIGHTGRAY, 0.45f));
            const char* emptyLabel = "Empty";
            const int textW = MeasureText(emptyLabel, kFontSize);
            DrawText(emptyLabel, x + (kSlotW - textW) / 2, kSlotY + 7, kFontSize,
                     Fade(LIGHTGRAY, 0.65f));
        }
    }
}

void DrawStartButton(const GameState& state) {
    if (state.phase != Phase::Ready) {
        return;
    }

    const bool hovered = CheckCollisionPointRec(WorldMouse(), kStartButtonRect);
    const Color fill = hovered ? Color{67, 160, 71, 245} : Color{46, 125, 50, 235};

    DrawRectangleRec(kStartButtonRect, fill);
    DrawRectangleLinesEx(kStartButtonRect, 2.0f, RAYWHITE);

    const char* label = "Start (Space)";
    constexpr int kFontSize = 18;
    const int textW = MeasureText(label, kFontSize);
    const int tx = static_cast<int>(kStartButtonRect.x) +
                   (static_cast<int>(kStartButtonRect.width) - textW) / 2;
    const int ty = static_cast<int>(kStartButtonRect.y) +
                   (static_cast<int>(kStartButtonRect.height) - kFontSize) / 2;
    DrawText(label, tx, ty, kFontSize, RAYWHITE);
}

void DrawHint(const GameState& state) {
    const char* hint = PhaseHint(state);
    if (!hint || hint[0] == '\0') {
        return;
    }

    constexpr int kFontSize = 15;
    constexpr int kPadX = 10;
    const int textW = MeasureText(hint, kFontSize);
    const int boxW = std::min(textW + kPadX * 2, kWorldW - 510);
    const int boxH = 26;
    const int x = 12;
    const int y = kWorldH - boxH - 6;

    DrawRectangle(x, y, boxW, boxH, Fade(BLACK, 0.65f));
    DrawRectangleLines(x, y, boxW, boxH, Fade(RAYWHITE, 0.25f));
    const std::string fitted = FitText(hint, kFontSize, boxW - kPadX * 2);
    DrawText(fitted.c_str(), x + kPadX, y + 5, kFontSize, RAYWHITE);
}

void DrawEndOverlay(const GameState& state) {
    if (state.phase != Phase::Won && state.phase != Phase::Lost) {
        return;
    }

    DrawRectangle(0, 0, kWorldW, kWorldH, Fade(BLACK, 0.72f));

    constexpr int kPanelW = 360;
    constexpr int kPanelH = 150;
    const int px = (kWorldW - kPanelW) / 2;
    const int py = (kWorldH - kPanelH) / 2;

    const bool won = (state.phase == Phase::Won);
    const char* title = won ? "You Won!" : "You Lost";
    const Color accent = won ? GOLD : Color{239, 83, 80, 255};

    DrawRectangle(px, py, kPanelW, kPanelH, Color{24, 28, 36, 240});
    DrawRectangleLines(px, py, kPanelW, kPanelH, accent);

    constexpr int kTitleSize = 40;
    const int titleW = MeasureText(title, kTitleSize);
    DrawText(title, px + (kPanelW - titleW) / 2, py + 32, kTitleSize, accent);

    const char* prompt = "R: play again";
    constexpr int kPromptSize = 22;
    const int promptW = MeasureText(prompt, kPromptSize);
    DrawText(prompt, px + (kPanelW - promptW) / 2, py + 96, kPromptSize, RAYWHITE);
}

} // namespace

void HandleInput(GameState& state, UiState& ui) {
    (void)ui;
    if (state.phase == Phase::Ready) {
        if (IsKeyPressed(KEY_SPACE)) {
            PressStart(state);
            return;
        }
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
            CheckCollisionPointRec(WorldMouse(), kStartButtonRect)) {
            PressStart(state);
            return;
        }
    }
}

void DrawUi(const GameState& state, const UiState& ui) {
    (void)ui;
    DrawHud(state);
    DrawJokers(state);
    DrawStartButton(state);
    DrawHint(state);
    DrawEndOverlay(state);
}
