// AMPL book sched.mod: cover 17 shifts with 126 five-shift schedules.
#include <cmath>

import std;
import SafeArray26.Highs;
import SafeArray26.Scip;

#include "common.h"
#include "sched_data.h"

namespace M {
using namespace SafeArray26;
using namespace SafeArray26::Abbreviated;

using SHIFTS = Set<"SHIFTS">;
using SCHEDS = Set<"SCHEDS">;  // 1..Nsched

// set SHIFT_LIST {SCHEDS} within SHIFTS;
using SHIFT_LIST =
    Param<"SHIFT_LIST", std::vector<SHIFTS::IndexType>, SCHEDS>;
using rate = Param<"rate", double, SCHEDS>;
using required = Param<"required", double, SHIFTS>;

using Work = Var<Model<"sched">, "Work", double, SCHEDS>;
using Shift_Needs = Param<"Shift_Needs", Row, SHIFTS>;

static_assert(!Indexable<Work, SHIFTS::IndexType>);
}  // namespace M

// Parameters are shared by both runs; variables belong to one solver.
constexpr auto model = [](SafeArray26::SolverColumns& solver,
                          const auto& data) {
  using namespace SafeArray26;
  using namespace SafeArray26::Abbreviated;

  auto instance = data
      .template declare<M::Work>(solver)
      .template param<M::Shift_Needs>();

  const auto& SHIFTS = instance.template get<M::SHIFTS>();
  const auto& SCHEDS = instance.template get<M::SCHEDS>();
  const auto& required = instance.template get<M::required>();
  const auto& rate = instance.template get<M::rate>();
  const auto& SHIFT_LIST = instance.template get<M::SHIFT_LIST>();
  const auto& Work = instance.template get<M::Work>();
  auto& Shift_Needs = instance.template get<M::Shift_Needs>();

  minimize(solver, SCHEDS | Sum([&](auto j) { return rate[j] * Work[j]; }));

  for (auto i : SHIFTS)
    Shift_Needs[i] = subjectTo(
        solver, (SCHEDS | std::views::filter([&](auto j) {
                   return std::ranges::contains(SHIFT_LIST[j], i);
                 }) |
                 Sum([&](auto j) { return Work[j]; })) >= required[i]);

  solveOptimally(solver);
  std::println("  LP relaxation:");
  expectObjective(solver, 265.6);

  for (auto j : SCHEDS) Work[j].integer();
  solveOptimally(solver);
  std::println("  whole workers:");
  expectObjective(solver, 266);

  for (auto i : SHIFTS) {
    double staffed = 0;
    for (auto j : SCHEDS)
      if (std::ranges::contains(SHIFT_LIST[j], i))
        staffed += Work[j].solution();
    expect(staffed >= required[i] - 1e-6, "a shift is understaffed");
  }
};

auto makeData() {
  using namespace M;
  auto data = Data<>{}
                  .init<SHIFTS, required>(
                      {{"Mon1", 100}, {"Tue1", 100}, {"Wed1", 100},
                       {"Thu1", 100}, {"Fri1", 100}, {"Sat1", 100},
                       {"Mon2", 78},  {"Tue2", 78},  {"Wed2", 78},
                       {"Thu2", 78},  {"Fri2", 78},  {"Sat2", 78},
                       {"Mon3", 52},  {"Tue3", 52},  {"Wed3", 52},
                       {"Thu3", 52},  {"Fri3", 52}})
                  .set<SCHEDS>(std::size(shiftLists))
                  .param<SHIFT_LIST>()
                  .param<rate>(1.0);  // param rate default 1;

  for (auto j : data.get<SCHEDS>())
    for (const char* shift : shiftLists[j.position()])
      data.get<SHIFT_LIST>()[j].push_back(data.index<SHIFTS>(shift));

  return data;
}

int main() { return runOnBothSolvers("sched", model, makeData); }
