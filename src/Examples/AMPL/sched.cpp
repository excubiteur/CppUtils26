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

void model(SafeArray26::SolverColumns& solver) {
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
                  .param<rate>(1.0)  // param rate default 1;
                  .declare<Work>(solver)
                  .param<Shift_Needs>();

  const auto& S = data.get<SHIFTS>();
  const auto& J = data.get<SCHEDS>();
  const auto& need = data.get<required>();
  const auto& r = data.get<rate>();
  auto& list = data.get<SHIFT_LIST>();
  const auto& x = data.get<Work>();

  for (auto j : J)
    for (const char* shift : shiftLists[j.position()])
      list[j].push_back(data.index<SHIFTS>(shift));

  minimize(solver, J | Sum([&](auto j) { return r[j] * x[j]; }));

  for (auto i : S)
    data.get<Shift_Needs>()[i] = subjectTo(
        solver, (J | std::views::filter([&](auto j) {
                   return std::ranges::contains(list[j], i);
                 }) |
                 Sum([&](auto j) { return x[j]; })) >= need[i]);

  solveOptimally(solver);
  std::println("  LP relaxation:");
  expectObjective(solver, 265.6);

  for (auto j : J) x[j].integer();
  solveOptimally(solver);
  std::println("  whole workers:");
  expectObjective(solver, 266);

  for (auto i : S) {
    double staffed = 0;
    for (auto j : J)
      if (std::ranges::contains(list[j], i)) staffed += x[j].solution();
    expect(staffed >= need[i] - 1e-6, "a shift is understaffed");
  }
}

int main() { return runOnBothSolvers("sched", model); }
