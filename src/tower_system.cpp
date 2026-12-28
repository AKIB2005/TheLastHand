#include "tower_system.hpp"

#include <algorithm>
#include <random>

namespace {
constexpr float kTowerSpriteSize = 32.0f;
constexpr float kTowerShapeSize = 24.0f;
constexpr float kShotFlashDuration = 0.1f;

Color TowerBaseColor(const TowerDef &def) {
  return Color{
      static_cast<unsigned char>(std::clamp(def.color[0], 0, 255)),
      static_cast<unsigned char>(std::clamp(def.color[1], 0, 255)),
      static_cast<unsigned char>(std::clamp(def.color[2], 0, 255)),
      255,
  };
}

void DrawFallbackTower(Vector2 center, Color baseColor) {
  const float half = kTowerShapeSize * 0.5f;
  const Rectangle body{center.x - half, center.y - half, kTowerShapeSize,
                       kTowerShapeSize};
  DrawRectangleRounded(body, 0.30f, 6, baseColor);
  DrawRectangleRoundedLinesEx(body, 0.30f, 6, 1.5f, Fade(BLACK, 0.6f));
  DrawCircleV(center, 4.5f, Fade(WHITE, 0.45f));
  DrawCircleLinesV(center, 4.5f, Fade(BLACK, 0.35f));
}

void DrawTowerLevel(Vector2 center, int level) {
  const int pips = std::clamp(level, 1, kTowerLevels);
  constexpr float kPipRadius = 2.3f;
  constexpr float kPipSpacing = 6.5f;
  const float span = static_cast<float>(pips - 1) * kPipSpacing;
  const float pillW = span + 9.0f;
  constexpr float pillH = 8.0f;
  const float barY = center.y + 14.0f;
  const Rectangle badge{center.x - pillW * 0.5f, barY - pillH * 0.5f, pillW,
                        pillH};

  DrawRectangleRounded(badge, 0.5f, 4, Fade(BLACK, 0.78f));
  DrawRectangleRoundedLinesEx(badge, 0.5f, 4, 1.0f, Fade(WHITE, 0.35f));

  const float startX = center.x - span * 0.5f;
  for (int i = 0; i < pips; ++i) {
    DrawCircleV(Vector2{startX + static_cast<float>(i) * kPipSpacing, barY},
                kPipRadius, GOLD);
  }
}

void DrawShotTracer(const GameState &state, Vector2 origin, const Tower &tower,
                    Color baseColor) {
  if (state.phase != Phase::Wave || tower.shotFlash <= 0.0f)
    return;

  const Vector2 target{tower.shotX, tower.shotY};
  const float alpha =
      std::clamp(tower.shotFlash / kShotFlashDuration, 0.25f, 1.0f);
  DrawLineEx(origin, target, 3.2f, Fade(baseColor, 0.85f * alpha));
  DrawLineEx(origin, target, 1.5f, Fade(RAYWHITE, alpha));
}

const Tower *TowerAt(const GameState &state, int slot) {
  if (slot < 0 || slot >= static_cast<int>(state.slots.size()))
    return nullptr;
  const auto &tower = state.slots[slot].tower;
  return tower && tower->def ? &*tower : nullptr;
}

// Both the selection check and the merge must agree on the resulting tower.
const TowerDef *MergeResult(const GameState &state, int slotA, int slotB) {
  if (slotA == slotB)
    return nullptr;
  const Tower *a = TowerAt(state, slotA);
  const Tower *b = TowerAt(state, slotB);
  if (!a || !b || a->level != b->level || a->level >= kTowerLevels)
    return nullptr;

  const auto &first = a->def->id;
  const auto &second = b->def->id;
  if (first == second)
    return a->def;

  // A hybrid is registered as <type>_<type> in either order. If both
  // names exist, selecting a different slot first must not decide the result.
  const auto *forward = state.data.FindTower(first + "_" + second);
  const auto *reverse = state.data.FindTower(second + "_" + first);
  if (forward && reverse)
    return nullptr;
  return forward ? forward : reverse;
}
} // namespace

TowerStats EffectiveStats(const GameState &state, const Tower &tower) {
  const TowerLevelStats &base = tower.def->levels[tower.level - 1];
  StatMods m = state.globalMods;
  auto it = state.typeMods.find(tower.def->id);
  if (it != state.typeMods.end()) {
    m.damage *= it->second.damage;
    m.range *= it->second.range;
    m.fireRate *= it->second.fireRate;
  }
  // Wave-only buffs from wave_start jokers.
  m.damage *= state.waveGlobalMods.damage;
  m.range *= state.waveGlobalMods.range;
  m.fireRate *= state.waveGlobalMods.fireRate;
  auto waveIt = state.waveTypeMods.find(tower.def->id);
  if (waveIt != state.waveTypeMods.end()) {
    m.damage *= waveIt->second.damage;
    m.range *= waveIt->second.range;
    m.fireRate *= waveIt->second.fireRate;
  }
  m.damage *= tower.bonus.damage;
  m.range *= tower.bonus.range;
  m.fireRate *= tower.bonus.fireRate;
  return TowerStats{base.damage * m.damage,
                    base.range * m.range,
                    base.fireRate * m.fireRate,
                    base.splashRadius,
                    base.slowFactor,
                    base.slowDuration,
                    tower.def->projectileSpeed};
}

bool LevelUpTower(GameState &state, int slot) {
  const Tower *tower = TowerAt(state, slot);
  if (!tower || tower->level >= kTowerLevels)
    return false;
  ++state.slots[slot].tower->level;
  return true;
}

bool CanMerge(const GameState &state, int slotA, int slotB) {
  return MergeResult(state, slotA, slotB) != nullptr;
}

bool MergeTowers(GameState &state, int slotA, int slotB, const Effect &merge) {
  const TowerDef *result = MergeResult(state, slotA, slotB);
  if (!result)
    return false;

  Tower &a = *state.slots[slotA].tower;
  if (a.def != result && !ChangeTowerType(state, slotA, result->id))
    return false;
  if (!LevelUpTower(state, slotA))
    return false;
  state.slots[slotB].tower.reset();

  if (std::bernoulli_distribution(merge.bonusChance)(state.rng)) {
    auto boost = [&](float &stat) {
      stat = std::min(stat * merge.bonusValue, kMaxMergeBonus);
    };
    switch (merge.bonusStat) {
    case BuffStat::Damage:
      boost(a.bonus.damage);
      break;
    case BuffStat::Range:
      boost(a.bonus.range);
      break;
    case BuffStat::FireRate:
      boost(a.bonus.fireRate);
      break;
    }
  }
  return true;
}

bool ChangeTowerType(GameState &state, int slot, const std::string &towerId) {
  const Tower *current = TowerAt(state, slot);
  if (!current || current->def->id == towerId)
    return false;
  const TowerDef *next = state.data.FindTower(towerId);
  if (!next)
    return false;

  Tower &tower = *state.slots[slot].tower;
  tower.def = next;
  tower.cooldown = 0.0f;
  return true;
}

void UpdateTowers(GameState &state, float dt) {
  if (state.phase != Phase::Wave)
    return;

  for (Slot &slot : state.slots) {
    if (!slot.tower || !slot.tower->def)
      continue;

    Tower &tower = *slot.tower;
    const TowerStats stats = EffectiveStats(state, tower);

    tower.shotFlash = std::max(0.0f, tower.shotFlash - dt);
    tower.cooldown = std::max(0.0f, tower.cooldown - dt);

    if (tower.cooldown > 0.0f)
      continue;

    const float rangeSq = stats.range * stats.range;
    Enemy *target = nullptr;
    float bestTravelled = -1.0f;

    for (Enemy &enemy : state.enemies) {
      if (enemy.IsDead())
        continue;
      const Vector2 pos = enemy.Position();
      const float dx = pos.x - slot.pos.x;
      const float dy = pos.y - slot.pos.y;
      if (dx * dx + dy * dy > rangeSq)
        continue;

      const float travelled = enemy.DistanceTravelled();
      if (!target || travelled > bestTravelled) {
        target = &enemy;
        bestTravelled = travelled;
      }
    }

    if (!target)
      continue;

    const Vector2 hitPos = target->Position();
    const auto hit = [&](Enemy &enemy) {
      enemy.TakeDamage(stats.damage, tower.def->damageType);
      if (stats.slowFactor > 0.0f)
        enemy.ApplySlow(stats.slowFactor, stats.slowDuration);
    };

    hit(*target);
    // Splash is measured from the target's centre to each enemy's centre. It
    // ignores the enemy's radius on purpose. Without the check for 0, a tower
    // with no splash would still hit enemies standing exactly on the target.
    if (stats.splashRadius > 0.0f) {
      for (Enemy &enemy : state.enemies) {
        if (&enemy != target && !enemy.IsDead() &&
            CheckCollisionPointCircle(enemy.Position(), hitPos,
                                      stats.splashRadius))
          hit(enemy);
      }
    }

    if (stats.fireRate > 0.0f)
      tower.cooldown = 1.0f / stats.fireRate;
    tower.shotX = hitPos.x;
    tower.shotY = hitPos.y;
    tower.shotFlash = 0.1f;
  }
}

void DrawTowers(const GameState &state, const Assets &assets) {
  for (const Slot &slot : state.slots) {
    if (!slot.tower || !slot.tower->def)
      continue;

    const Tower &tower = *slot.tower;
    const Vector2 center{slot.pos.x, slot.pos.y};
    const Color baseColor = TowerBaseColor(*tower.def);

    if (!assets.DrawSprite("tower_" + tower.def->id, center,
                           kTowerSpriteSize)) {
      DrawFallbackTower(center, baseColor);
    }

    DrawShotTracer(state, center, tower, baseColor);
    DrawTowerLevel(center, tower.level);
  }
}
