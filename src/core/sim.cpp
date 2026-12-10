#include "core/sim.hpp"

#include <cstdio>

#include "core/ai.hpp"

namespace hh {

void RunSimulation(int games) {
  const std::array<Personality, kPlayers> pers = {
      Personality::Balanced, Personality::Cautious, Personality::Greedy,
      Personality::Reckless};
  const std::array<std::string, kPlayers> names = {"BALANCED", "CAUTIOUS",
                                                   "GREEDY", "RECKLESS"};
  int wins[kPlayers] = {};
  long rounds = 0, flips = 0, busts = 0, blowouts = 0, wipes = 0, swipes = 0,
       fullHeists = 0, stashes = 0;
  long pointsBy[kPlayers] = {};
  long roundEndLevel = 0;
  int maxRounds = 0;

  for (int g = 0; g < games; ++g) {
    Engine e(static_cast<uint32_t>(g * 7919 + 13));
    e.SetupPlayers(pers, names);
    e.NewGame();
    std::mt19937 rng(static_cast<uint32_t>(g));
    int gameRounds = 0;
    while (e.phase() != Phase::GameOver) {
      e.BeginRound();
      ++gameRounds;
      while (e.phase() != Phase::RoundOver && e.phase() != Phase::GameOver) {
        const int a = e.actor();
        switch (e.phase()) {
        case Phase::Turn:
          if (ai::WantsStash(e, a, rng))
            e.Stash();
          else
            e.Flip();
          break;
        case Phase::ForcedFlip:
          e.Flip();
          break;
        case Phase::Reveal:
          e.Resolve();
          break;
        case Phase::ChooseSwipe:
          e.ChooseSwipe(ai::PickSwipe(e, a));
          break;
        case Phase::ChooseTarget:
          e.ChooseTarget(ai::PickTarget(e, a));
          break;
        default:
          break;
        }
        for (const Event &ev : e.TakeEvents()) {
          switch (ev.type) {
          case Ev::Flip: ++flips; break;
          case Ev::Bust: ++busts; break;
          case Ev::Blowout: ++blowouts; break;
          case Ev::Wiped: ++wipes; break;
          case Ev::Swipe: ++swipes; break;
          case Ev::Stash: ++stashes; break;
          case Ev::RoundScore:
            pointsBy[ev.player] += ev.value;
            fullHeists += ev.other;
            break;
          default: break;
          }
        }
      }
      roundEndLevel += e.alarmLevel();
    }
    rounds += gameRounds;
    maxRounds = std::max(maxRounds, gameRounds);
    ++wins[e.winner()];
  }
  std::printf("=== %d games ===\n", games);
  std::printf("rounds/game %.2f (max %d)  flips/round %.1f  end alarm %.1f\n",
              double(rounds) / games, maxRounds, double(flips) / rounds,
              double(roundEndLevel) / rounds);
  std::printf("per round: busts %.2f  stashes %.2f  swipes %.2f  blowouts %.2f "
              "(wiped %.2f)  full heists %.3f\n",
              double(busts) / rounds, double(stashes) / rounds,
              double(swipes) / rounds, double(blowouts) / rounds,
              double(wipes) / rounds, double(fullHeists) / rounds);
  for (int i = 0; i < kPlayers; ++i)
    std::printf("  %-9s wins %5.1f%%  pts/round %.1f\n", names[i].c_str(),
                100.0 * wins[i] / games, double(pointsBy[i]) / rounds);
}

}
