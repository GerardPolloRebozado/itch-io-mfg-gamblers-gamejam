#pragma once

#include "core/rules.hpp"

namespace hh::ai {

bool WantsStash(const Engine &e, int p, std::mt19937 &rng);
int PickSwipe(const Engine &e, int p);
int PickTarget(const Engine &e, int p);
const char *PersonalityName(Personality p);

}
