#include "tower_system.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

// These tests read the live files in data/. They assume that cannon has a
// splash radius over 2 pixels, that frost has a slow but no splash, and that
// archer has neither.

namespace {

constexpr float kDt = 0.05f; // the longest step Enemy::Update takes

void Check(bool passed, const std::string &name) {
  if (!passed)
    throw std::runtime_error(name);
  std::cout << "[PASS] " << name << '\n';
}

bool Near(float a, float b) { return std::fabs(a - b) < 0.01f; }

// Files in data/ can change, so a missing one is reported by name.
const TowerDef &FindTower(const GameData &data, const char *id) {
  const TowerDef *tower = data.FindTower(id);
  if (!tower)
    throw std::runtime_error(std::string("tower not found: ") + id);
  return *tower;
}

const EnemyDef &FindEnemy(const GameData &data, const char *id) {
  const EnemyDef *enemy = data.FindEnemy(id);
  if (!enemy)
    throw std::runtime_error(std::string("enemy not found: ") + id);
  return *enemy;
}

// A grunt without armor or resist, so it loses exactly the damage of the hit.
EnemyDef PlainGrunt(const GameData &data) {
  EnemyDef grunt = FindEnemy(data, "grunt");
  grunt.armor = 0.0f;
  grunt.resist.clear();
  return grunt;
}

void Walk(Enemy &enemy, float seconds) {
  for (; seconds > kDt; seconds -= kDt)
    enemy.Update(kDt);
  enemy.Update(seconds);
}

// One tower on a long straight path. Enemies are placed by how many pixels past
// the tower they are (negative = before it), so a distance is a subtraction.
struct Field {
  static constexpr float kTowerAt = 300.0f; // pixels along the path
  GameState state;

  Field(const GameData &data, const TowerDef &def, int level = 1)
      : state(data, data.runs[0], 1) {
    state.phase = Phase::Wave;
    state.path = Path({{0, 0}, {6000, 8000}});
    Tower tower;
    tower.def = &def;
    tower.level = level;
    state.slots = {Slot{{180, 240}, tower}};
  }

  void Add(const EnemyDef &def, float pastTower) {
    state.enemies.emplace_back(def, state.path);
    Walk(state.enemies.back(), (kTowerAt + pastTower) / def.speed);
  }

  void Shoot() { UpdateTowers(state, kDt); }
  float Hp(int i) const { return state.enemies[i].Hp(); }

  // True if the tracer points at enemy i and the tower waits for one shot.
  bool ShotRecorded(int i, float fireRate) const {
    const Tower &tower = *state.slots[0].tower;
    const Vector2 pos = state.enemies[i].Position();
    return Near(tower.shotX, pos.x) && Near(tower.shotY, pos.y) &&
           tower.shotFlash > 0.0f && Near(tower.cooldown, 1.0f / fireRate);
  }
};

float HpAfterOneHit(Enemy enemy, float damage, const TowerDef &tower) {
  enemy.TakeDamage(damage, tower.damageType);
  return enemy.Hp();
}

// True if the enemy is slowed by exactly this much, for exactly this long.
bool IsSlowed(Enemy enemy, float factor, float duration) {
  const float start = enemy.DistanceTravelled();
  const float speed = enemy.Def().speed;
  Walk(enemy, duration);
  const float slowed = enemy.DistanceTravelled();
  Walk(enemy, 1.0f);
  return Near(slowed - start, speed * (1.0f - factor) * duration) &&
         Near(enemy.DistanceTravelled() - slowed, speed);
}

bool IsNotSlowed(const Enemy &enemy) { return IsSlowed(enemy, 0.0f, 1.0f); }

void TestSplashRadius(const GameData &data) {
  const TowerDef &cannon = FindTower(data, "cannon");
  const EnemyDef &grunt = FindEnemy(data, "grunt");
  for (int level = 1; level <= kTowerLevels; ++level) {
    const TowerLevelStats &stats = cannon.levels[level - 1];
    const float target = stats.range - 1.0f;
    Field field(data, cannon, level);
    field.Add(grunt, target - stats.splashRadius - 1.0f);
    field.Add(grunt, target - stats.splashRadius + 1.0f);
    field.Add(grunt, target);
    field.Add(grunt, stats.range + 1.0f); // the tower itself can't reach it

    const float full = field.Hp(0);
    const float hit =
        HpAfterOneHit(field.state.enemies[0], stats.damage, cannon);
    field.Shoot();
    const std::string name = "cannon level " + std::to_string(level) + ": ";
    Check(Near(field.Hp(2), hit), name + "the target is hit once");
    Check(Near(field.Hp(1), hit) && Near(field.Hp(3), hit),
          name + "enemies inside the splash radius are hit");
    Check(Near(field.Hp(0), full), name + "an enemy outside it is not hit");
    Check(field.ShotRecorded(2, stats.fireRate),
          name + "tracer and cooldown are for one shot at the target");
  }
}

void TestDeadEnemies(const GameData &data) {
  const TowerDef &cannon = FindTower(data, "cannon");
  const EnemyDef &grunt = FindEnemy(data, "grunt");
  EnemyDef weak = PlainGrunt(data);
  weak.hp = 1; // one hit of 1 damage kills it
  Field field(data, cannon);
  field.Add(grunt, -2.0f);
  field.Add(weak, 0.0f);
  field.Add(weak, -1.0f);
  const Enemy &target = field.state.enemies[1];
  Enemy &dead = field.state.enemies[2];
  dead.TakeDamage(1.0f, cannon.damageType);
  const float deadHp = dead.Hp();

  const float hit =
      HpAfterOneHit(field.state.enemies[0], cannon.levels[0].damage, cannon);
  field.Shoot();
  Check(dead.IsDead() && Near(field.Hp(2), deadHp),
        "a dead enemy in the radius is ignored");
  Check(target.IsDead() && Near(field.Hp(0), hit),
        "a shot that kills the target still splashes");
}

void TestArmorAndResist(const GameData &data) {
  const TowerDef &cannon = FindTower(data, "cannon");
  const EnemyDef plain = PlainGrunt(data);
  EnemyDef armored = plain;
  armored.armor = 2.0f;
  EnemyDef resistant = plain;
  resistant.resist[cannon.damageType] = 0.5f;

  Field field(data, cannon);
  // Buff the shot to exactly 10 damage.
  field.state.globalMods.damage = 10.0f / cannon.levels[0].damage;
  // All three stand on the same spot. A tie goes to the first enemy in spawn
  // order, so plain is the target and the other two are splashed.
  field.Add(plain, 0.0f);
  field.Add(armored, 0.0f);
  field.Add(resistant, 0.0f);
  const float full = field.Hp(0);
  field.Shoot();
  Check(Near(full - field.Hp(0), 10.0f) && Near(full - field.Hp(1), 8.0f) &&
            Near(full - field.Hp(2), 5.0f),
        "splash: armor and resist count per enemy");
}

void TestSlow(const GameData &data) {
  const TowerDef &frost = FindTower(data, "frost");
  const EnemyDef &grunt = FindEnemy(data, "grunt");
  for (int level = 1; level <= kTowerLevels; ++level) {
    const TowerLevelStats &stats = frost.levels[level - 1];
    Field field(data, frost, level);
    field.Add(grunt, 0.0f);
    field.Add(grunt, -1.0f);
    const float full = field.Hp(1);
    field.Shoot();
    const std::string name = "frost level " + std::to_string(level) + ": ";
    Check(
        IsSlowed(field.state.enemies[0], stats.slowFactor, stats.slowDuration),
        name + "the target is slowed");
    Check(Near(field.Hp(1), full) && IsNotSlowed(field.state.enemies[1]),
          name + "the enemy next to it is not");
  }
}

void TestSplashWithSlow(const GameData &data) {
  const TowerLevelStats &frost = FindTower(data, "frost").levels[0];
  const EnemyDef &grunt = FindEnemy(data, "grunt");
  TowerDef both = FindTower(data, "cannon");
  both.levels[0].slowFactor = frost.slowFactor;
  both.levels[0].slowDuration = frost.slowDuration;

  Field field(data, both);
  const float radius = both.levels[0].splashRadius;
  field.Add(grunt, 0.0f);
  field.Add(grunt, -radius + 1.0f);
  field.Add(grunt, -radius - 1.0f);
  field.Shoot();
  Check(
      IsSlowed(field.state.enemies[0], frost.slowFactor, frost.slowDuration) &&
          IsSlowed(field.state.enemies[1], frost.slowFactor,
                   frost.slowDuration),
      "splash with slow: every enemy that was hit is slowed");
  Check(IsNotSlowed(field.state.enemies[2]),
        "splash with slow: an enemy outside the radius is not");
}

void TestPlainTower(const GameData &data) {
  const TowerDef &archer = FindTower(data, "archer");
  const EnemyDef &grunt = FindEnemy(data, "grunt");
  Field field(data, archer);
  // Both stand on the same spot. A tie goes to the first enemy in spawn order,
  // so enemy 0 is the target and enemy 1 is 0 pixels away from it.
  field.Add(grunt, 0.0f);
  field.Add(grunt, 0.0f);
  const float full = field.Hp(1);
  const float hit =
      HpAfterOneHit(field.state.enemies[0], archer.levels[0].damage, archer);
  field.Shoot();
  Check(Near(field.Hp(0), hit) && Near(field.Hp(1), full),
        "no splash: only the target is hit");
  Check(IsNotSlowed(field.state.enemies[0]),
        "no slow: the target is not slowed");
  Check(field.ShotRecorded(0, archer.levels[0].fireRate),
        "tracer and cooldown are set as before");
}

} // namespace

int main() {
  try {
    std::vector<std::string> errors;
    const GameData data = LoadGameData("data", errors);
    Check(errors.empty() && !data.runs.empty(), "data loads");
    TestSplashRadius(data);
    TestDeadEnemies(data);
    TestArmorAndResist(data);
    TestSlow(data);
    TestSplashWithSlow(data);
    TestPlainTower(data);
  } catch (const std::exception &error) {
    std::cerr << "[FAIL] " << error.what() << '\n';
    return 1;
  }
  std::cout << "All tower splash checks passed.\n";
  return 0;
}
