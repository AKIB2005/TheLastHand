#include "game.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

constexpr float kDt = 0.05f;
constexpr int kMaxSteps = 20000;

void Check(bool cond, const char *expr, int line) {
  if (!cond) {
    std::cerr << "game_loop_test failed at line " << line << ": " << expr << "\n";
    std::exit(1);
  }
}

#define CHECK(expr) Check((expr), #expr, __LINE__)

GameData LoadValidData() {
  std::vector<std::string> errors;
  GameData data = LoadGameData("data", errors);
  CHECK(errors.empty());
  CHECK(!data.runs.empty());
  return data;
}

TowerDef MakeStrongTowerDef(const TowerDef &base) {
  TowerDef strong = base;
  strong.projectileSpeed = 0.0f;
  for (TowerLevelStats &lvl : strong.levels) {
    lvl.damage = 10000.0f;
    lvl.range = 10000.0f;
    lvl.fireRate = 50.0f;
  }
  return strong;
}

void RunUntilPhaseLeavesWave(GameState &state) {
  int steps = 0;
  while (state.phase == Phase::Wave && steps < kMaxSteps) {
    UpdateGame(state, kDt);
    ++steps;
  }
  CHECK(steps < kMaxSteps);
}

void TestPressStartOnlyInReady() {
  GameData data = LoadValidData();
  const RunDef &run = data.runs[0];
  GameState state(data, run, 42);

  CHECK(state.phase == Phase::Ready);

  const Phase nonReadyPhases[] = {Phase::Wave, Phase::WaveReward,
                                  Phase::LevelReward, Phase::Won, Phase::Lost};
  for (Phase p : nonReadyPhases) {
    state.phase = p;
    CHECK(!PressStart(state));
    CHECK(state.phase == p);
  }

  state.phase = Phase::Ready;
  CHECK(PressStart(state));
  CHECK(state.phase == Phase::Wave);
}

void TestUpdateGameNoOpOutsideWave() {
  GameData data = LoadValidData();
  const RunDef &run = data.runs[0];
  GameState state(data, run, 42);

  const Phase idlePhases[] = {Phase::Ready, Phase::WaveReward,
                              Phase::LevelReward, Phase::Won, Phase::Lost};
  for (Phase p : idlePhases) {
    state.phase = p;
    const int livesBefore = state.lives;
    const int waveBefore = state.wave;
    const float timeBefore = state.spawner.time;
    const size_t enemiesBefore = state.enemies.size();

    UpdateGame(state, kDt);

    CHECK(state.phase == p);
    CHECK(state.lives == livesBefore);
    CHECK(state.wave == waveBefore);
    CHECK(state.spawner.time == timeBefore);
    CHECK(state.enemies.size() == enemiesBefore);
  }
}

void TestNoTowersLosesAndClearsWaveMods() {
  GameData data = LoadValidData();
  const RunDef &run = data.runs[0];
  GameState state(data, run, 42);

  for (Slot &slot : state.slots) {
    slot.tower.reset();
  }

  // Set lives equal to the exact enemy count of wave 0 so lives hit 0 on the
  // same frame the wave finishes — verifying lives are checked before wave clear.
  int wave0Enemies = 0;
  for (const auto &g : state.waves->waves[0].groups) {
    wave0Enemies += g.count;
  }
  CHECK(wave0Enemies > 0);
  state.lives = wave0Enemies;

  state.waveGlobalMods.damage = 2.5f;
  state.waveGlobalMods.range = 1.5f;
  state.waveGlobalMods.fireRate = 2.0f;

  CHECK(PressStart(state));
  RunUntilPhaseLeavesWave(state);

  CHECK(state.lives == 0);
  CHECK(state.phase == Phase::Lost);
  CHECK(state.waveGlobalMods.damage == 1.0f);
  CHECK(state.waveGlobalMods.range == 1.0f);
  CHECK(state.waveGlobalMods.fireRate == 1.0f);
}

void TestWaveClearRewardAndFinishReward() {
  GameData data = LoadValidData();
  const RunDef &run = data.runs[0];
  GameState state(data, run, 42);

  CHECK(!state.slots.empty() && state.slots[0].tower.has_value());
  TowerDef strong = MakeStrongTowerDef(*state.slots[0].tower->def);
  state.slots[0].tower->def = &strong;

  state.waveGlobalMods.damage = 2.0f;
  state.waveGlobalMods.range = 1.5f;
  state.waveGlobalMods.fireRate = 1.5f;

  CHECK(PressStart(state));
  RunUntilPhaseLeavesWave(state);

  CHECK(state.phase == Phase::WaveReward);
  CHECK(state.wave == 1);
  CHECK(!state.offered.empty());
  for (const std::string &id : state.offered) {
    const CardDef *card = data.FindCard(id);
    CHECK(card != nullptr);
    CHECK(card->pool == kPoolWave);
  }
  CHECK(state.waveGlobalMods.damage == 1.0f);
  CHECK(state.waveGlobalMods.range == 1.0f);
  CHECK(state.waveGlobalMods.fireRate == 1.0f);

  state.pending = PendingPick{state.offered[0], 0, {0}};
  state.pendingJoker = "pending_joker_test";

  FinishReward(state);

  CHECK(state.phase == Phase::Ready);
  CHECK(state.offered.empty());
  CHECK(!state.pending.Active());
  CHECK(state.pending.cardId.empty());
  CHECK(state.pendingJoker.empty());
}

void TestLevelEndRewardAdvanceAndWin() {
  GameData data = LoadValidData();
  const RunDef &run = data.runs[0];
  CHECK(run.levels.size() >= 2);
  GameState state(data, run, 42);

  TowerDef strong = MakeStrongTowerDef(*state.slots[0].tower->def);
  state.slots[0].tower->def = &strong;

  // Clear the last wave of level 0.
  state.wave = state.TotalWaves() - 1;
  CHECK(PressStart(state));
  RunUntilPhaseLeavesWave(state);

  CHECK(state.phase == Phase::LevelReward);
  CHECK(!state.offered.empty());
  for (const std::string &id : state.offered) {
    const CardDef *card = data.FindCard(id);
    CHECK(card != nullptr);
    CHECK(card->pool == kPoolLevelEnd);
  }

  // Set persistent run state and modified level state before advancing.
  state.coins = 77;
  state.jokers.push_back(HeldJoker{state.offered[0], 0});
  state.globalMods.damage = 1.75f;
  state.lives = 2;

  FinishReward(state);

  CHECK(state.levelIndex == 1);
  CHECK(state.phase == Phase::Ready);
  CHECK(state.wave == 0);
  // Coins, jokers, and mods are kept across levels.
  CHECK(state.coins == 77);
  CHECK(state.jokers.size() == 1);
  CHECK(state.globalMods.damage == 1.75f);
  // Lives and towers reset on the new level.
  CHECK(state.lives == state.level->startLives);
  CHECK(!state.slots.empty() && state.slots[0].tower.has_value());
  CHECK(state.slots[0].tower->def != &strong);
  CHECK(state.slots[0].tower->level == 1);

  // Clear the last wave of the final level -> LevelReward -> Won.
  StartLevel(state, static_cast<int>(run.levels.size()) - 1);
  state.slots[0].tower->def = &strong;
  state.wave = state.TotalWaves() - 1;
  CHECK(PressStart(state));
  RunUntilPhaseLeavesWave(state);
  CHECK(state.phase == Phase::LevelReward);

  FinishReward(state);
  CHECK(state.phase == Phase::Won);
  CHECK(state.offered.empty());
}

void TestEmptyOfferSkipsReward() {
  GameData data = LoadValidData();
  data.cards.clear(); // No cards can be offered in any pool.
  const RunDef &run = data.runs[0];
  GameState state(data, run, 42);

  TowerDef strong = MakeStrongTowerDef(*state.slots[0].tower->def);
  state.slots[0].tower->def = &strong;

  // Wave 0 finishes with nothing to offer -> skips WaveReward straight to Ready.
  CHECK(PressStart(state));
  RunUntilPhaseLeavesWave(state);
  CHECK(state.phase == Phase::Ready);
  CHECK(state.wave == 1);
  CHECK(state.offered.empty());

  // Last wave of level 0 finishes with nothing to offer -> skips LevelReward
  // straight into level 1.
  state.wave = state.TotalWaves() - 1;
  CHECK(PressStart(state));
  RunUntilPhaseLeavesWave(state);
  CHECK(state.levelIndex == 1);
  CHECK(state.phase == Phase::Ready);
  CHECK(state.wave == 0);
  CHECK(state.offered.empty());
}

void TestJokerWaveStartAndWaveCleared() {
  auto makeJokerData = []() {
    GameData data = LoadValidData();

    CardDef onStart;
    onStart.id = "test_joker_wave_start";
    onStart.name = "Test Wave Start";
    onStart.pool = kPoolLevelEnd;
    onStart.trigger.on = JokerEvent::WaveStart;
    Effect startCoins;
    startCoins.type = EffectType::Coins;
    startCoins.value = 15.0f;
    Effect startGlobalBuff;
    startGlobalBuff.type = EffectType::Buff;
    startGlobalBuff.target = "all";
    startGlobalBuff.stat = BuffStat::Damage;
    startGlobalBuff.value = 1.5f;
    Effect startTypeBuff;
    startTypeBuff.type = EffectType::Buff;
    startTypeBuff.target = "archer";
    startTypeBuff.stat = BuffStat::FireRate;
    startTypeBuff.value = 1.25f;
    onStart.effects = {startCoins, startGlobalBuff, startTypeBuff};

    CardDef onClear;
    onClear.id = "test_joker_wave_cleared";
    onClear.name = "Test Wave Cleared";
    onClear.pool = kPoolLevelEnd;
    onClear.trigger.on = JokerEvent::WaveCleared;
    Effect clearCoins;
    clearCoins.type = EffectType::Coins;
    clearCoins.value = 25.0f;
    onClear.effects = {clearCoins};

    data.cards.push_back(onStart);
    data.cards.push_back(onClear);
    return data;
  };

  // Run 1: baseline without jokers (same seed & tower) to isolate enemy kill coins.
  GameData baseData = makeJokerData();
  GameState baseState(baseData, baseData.runs[0], 42);
  TowerDef strongBase = MakeStrongTowerDef(*baseState.slots[0].tower->def);
  baseState.slots[0].tower->def = &strongBase;
  CHECK(PressStart(baseState));
  RunUntilPhaseLeavesWave(baseState);
  const int killCoins = baseState.coins;

  // Run 2: with WaveStart and WaveCleared jokers equipped.
  GameData data = makeJokerData();
  GameState state(data, data.runs[0], 42);
  TowerDef strong = MakeStrongTowerDef(*state.slots[0].tower->def);
  state.slots[0].tower->def = &strong;
  state.jokers.push_back(HeldJoker{"test_joker_wave_start", 0});
  state.jokers.push_back(HeldJoker{"test_joker_wave_cleared", 0});

  CHECK(PressStart(state));
  CHECK(state.coins == 15);
  CHECK(state.waveGlobalMods.damage == 1.5f);
  CHECK(state.waveTypeMods.count("archer") == 1);
  CHECK(state.waveTypeMods["archer"].fireRate == 1.25f);

  RunUntilPhaseLeavesWave(state);
  CHECK(state.phase == Phase::WaveReward);
  CHECK(state.coins == killCoins + 15 + 25);
  CHECK(state.waveGlobalMods.damage == 1.0f);
  CHECK(state.waveTypeMods.empty());

  // Run 3: losing a wave fires WaveStart, does NOT fire WaveCleared, and clears wave mods.
  GameState loseState(data, data.runs[0], 42);
  for (Slot &slot : loseState.slots) {
    slot.tower.reset();
  }
  loseState.lives = 1;
  loseState.jokers.push_back(HeldJoker{"test_joker_wave_start", 0});
  loseState.jokers.push_back(HeldJoker{"test_joker_wave_cleared", 0});

  CHECK(PressStart(loseState));
  CHECK(loseState.coins == 15);
  CHECK(loseState.waveGlobalMods.damage == 1.5f);
  CHECK(!loseState.waveTypeMods.empty());

  RunUntilPhaseLeavesWave(loseState);
  CHECK(loseState.phase == Phase::Lost);
  CHECK(loseState.coins == 15);
  CHECK(loseState.waveGlobalMods.damage == 1.0f);
  CHECK(loseState.waveTypeMods.empty());
}

} // namespace

int main() {
  TestPressStartOnlyInReady();
  TestUpdateGameNoOpOutsideWave();
  TestNoTowersLosesAndClearsWaveMods();
  TestWaveClearRewardAndFinishReward();
  TestLevelEndRewardAdvanceAndWin();
  TestEmptyOfferSkipsReward();
  TestJokerWaveStartAndWaveCleared();
  std::cout << "game_loop_test passed\n";
  return 0;
}
