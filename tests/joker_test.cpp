#include "card_system.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using Ids = std::vector<std::string>;

void Check(bool passed, const char *name) {
  if (!passed)
    throw std::runtime_error(name);
  std::cout << "[PASS] " << name << '\n';
}

bool Near(float a, float b) { return std::fabs(a - b) < 0.0001f; }

bool Near(const StatMods &a, const StatMods &b) {
  return Near(a.damage, b.damage) && Near(a.range, b.range) &&
         Near(a.fireRate, b.fireRate);
}

// Cards in data/ can change, so a missing one is reported by name.
const CardDef &Card(const GameData &data, const std::string &id) {
  const CardDef *card = data.FindCard(id);
  if (!card)
    throw std::runtime_error("card not found: " + id);
  return *card;
}

void Apply(GameState &state, const std::string &id) {
  for (const Effect &e : Card(state.data, id).effects)
    ApplyEffect(state, e);
}

// True if the multipliers are what these cards give, each applied once.
bool ModsAre(GameState &state, const Ids &cards) {
  GameState expected(state.data, state.run, 1);
  for (const std::string &id : cards)
    Apply(expected, id);
  bool same = Near(state.globalMods, expected.globalMods) &&
              Near(state.waveGlobalMods, expected.waveGlobalMods) &&
              Near(state.coinMult, expected.coinMult);
  for (const TowerDef &tower : state.data.towers)
    same = same && Near(state.typeMods[tower.id], expected.typeMods[tower.id]);
  return same;
}

// True if exactly these jokers are held, in this order, with counter 0.
bool Holds(const GameState &state, const Ids &ids) {
  Ids held;
  for (const HeldJoker &joker : state.jokers) {
    if (joker.counter != 0)
      return false;
    held.push_back(joker.id);
  }
  return held == ids;
}

// A finished pick may leave LevelReward, so every pick sets the phase again.
bool Pick(GameState &state, const std::string &id) {
  state.phase = Phase::LevelReward;
  return PickJoker(state, Card(state.data, id));
}

void PickAll(GameState &state, const Ids &ids) {
  for (const std::string &id : ids)
    Pick(state, id);
}

void TestFreeSlot(const GameData &data) {
  GameState state(data, data.runs[0], 1);
  Apply(state, "battle_cry"); // a buff the player already had
  Check(Pick(state, "joker_arsenal") && Holds(state, {"joker_arsenal"}) &&
            state.pendingJoker.empty(),
        "free slot: the joker is held");
  Check(ModsAre(state, {"battle_cry", "joker_arsenal"}),
        "free slot: all effects of a passive joker are applied");

  Check(Pick(state, "joker_gold_rush") && Pick(state, "joker_gold_rush") &&
            Holds(state,
                  {"joker_arsenal", "joker_gold_rush", "joker_gold_rush"}) &&
            ModsAre(state, {"battle_cry", "joker_arsenal", "joker_gold_rush",
                            "joker_gold_rush"}),
        "copies stack: two entries, effect applied twice");
}

void TestTriggered(const GameData &data) {
  GameState state(data, data.runs[0], 1);
  Check(Pick(state, "frenzy") && Holds(state, {"frenzy"}) && ModsAre(state, {}),
        "triggered joker: held, but no multiplier changes");
}

void TestReplace(const GameData &data) {
  GameState state(data, data.runs[0], 1);
  Apply(state, "battle_cry");
  const Ids five = {"joker_glass_cannon", "joker_gold_rush",
                    "joker_glass_cannon", "joker_arsenal", "joker_gold_rush"};
  PickAll(state, five);
  const Ids before = {"battle_cry",      "joker_glass_cannon",
                      "joker_gold_rush", "joker_glass_cannon",
                      "joker_arsenal",   "joker_gold_rush"};

  Check(Pick(state, "joker_overclock") &&
            state.pendingJoker == "joker_overclock" && Holds(state, five) &&
            ModsAre(state, before),
        "full slots: the new joker waits and nothing else changes");

  Check(
      ReplaceJoker(state, 2) && state.pendingJoker.empty() &&
          Holds(state, {"joker_glass_cannon", "joker_gold_rush",
                        "joker_overclock", "joker_arsenal", "joker_gold_rush"}),
      "replace: the new joker takes the chosen place");
  Check(ModsAre(state, {"battle_cry", "joker_glass_cannon", "joker_gold_rush",
                        "joker_overclock", "joker_arsenal", "joker_gold_rush"}),
        "replace: one copy is undone and the new joker applied");
}

void TestReplaceTriggered(const GameData &data) {
  GameState state(data, data.runs[0], 1);
  PickAll(state, {"frenzy", "joker_arsenal", "joker_gold_rush",
                  "joker_gold_rush", "joker_gold_rush"});
  Pick(state, "joker_overclock");
  Check(
      ReplaceJoker(state, 0) &&
          Holds(state, {"joker_overclock", "joker_arsenal", "joker_gold_rush",
                        "joker_gold_rush", "joker_gold_rush"}) &&
          ModsAre(state, {"joker_overclock", "joker_arsenal", "joker_gold_rush",
                          "joker_gold_rush", "joker_gold_rush"}),
      "replace a triggered joker: nothing is reverted");

  Pick(state, "frenzy");
  Check(ReplaceJoker(state, 1) && state.jokers[1].id == "frenzy" &&
            ModsAre(state, {"joker_overclock", "joker_gold_rush",
                            "joker_gold_rush", "joker_gold_rush"}),
        "replace with a triggered joker: nothing is applied");
}

void TestInvalidReplace(const GameData &data) {
  GameState state(data, data.runs[0], 1);
  const Ids five(kMaxJokers, "joker_arsenal");
  PickAll(state, five);
  auto refused = [&](int index) {
    const Phase phase = state.phase;
    const std::string pending = state.pendingJoker;
    return !ReplaceJoker(state, index) && state.phase == phase &&
           state.pendingJoker == pending && Holds(state, five) &&
           ModsAre(state, five);
  };

  state.phase = Phase::LevelReward;
  Check(refused(0), "invalid replace: nothing pending");
  Pick(state, "joker_overclock");
  Check(refused(-1) && refused(kMaxJokers), "invalid replace: bad index");
  bool allRefused = true;
  for (Phase phase : {Phase::Ready, Phase::Wave, Phase::WaveReward, Phase::Won,
                      Phase::Lost}) {
    state.phase = phase;
    allRefused = allRefused && refused(0);
  }
  Check(allRefused, "invalid replace: wrong phase");
  state.phase = Phase::LevelReward;
  Check(ReplaceJoker(state, kMaxJokers - 1),
        "the same replace is accepted in LevelReward");
}

} // namespace

int main() {
  try {
    std::vector<std::string> errors;
    GameData data = LoadGameData("data", errors);
    Check(errors.empty(), "data loads");

    // A triggered joker with the same buffs as a passive one.
    CardDef frenzy = Card(data, "joker_overclock");
    frenzy.id = "frenzy";
    frenzy.trigger.on = JokerEvent::WaveStart;
    data.cards.push_back(frenzy);

    TestFreeSlot(data);
    TestTriggered(data);
    TestReplace(data);
    TestReplaceTriggered(data);
    TestInvalidReplace(data);
  } catch (const std::exception &error) {
    std::cerr << "[FAIL] " << error.what() << '\n';
    return 1;
  }
  std::cout << "All joker checks passed.\n";
}
