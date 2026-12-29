// AMPL book transp3.mod: transportation over a sparse set of links.
#include <cmath>

import std;
import SafeArray26.Highs;
import SafeArray26.Scip;

#include "common.h"

namespace M {
using namespace SafeArray26;
using namespace SafeArray26::Abbreviated;

using ORIG = Set<"ORIG">;
using DEST = Set<"DEST">;
using LINKS = Set<"LINKS">;  // within {ORIG, DEST}

using supply = Param<"supply", double, ORIG>;
using demand = Param<"demand", double, DEST>;
using orig = Param<"orig", ORIG::IndexType, LINKS>;
using dest = Param<"dest", DEST::IndexType, LINKS>;
using cost = Param<"cost", double, LINKS>;

using Trans = Var<Model<"transp3">, "Trans", double, LINKS>;
using Supply = Param<"Supply", Row, ORIG>;
using Demand = Param<"Demand", Row, DEST>;

static_assert(Indexable<supply, ORIG::IndexType>);
static_assert(!Indexable<supply, DEST::IndexType>);
static_assert(!Indexable<cost, ORIG::IndexType>);
}  // namespace M

// Parameters are shared by both runs; variables belong to one solver.
constexpr auto model = [](SafeArray26::SolverColumns& solver,
                          const auto& data) {
  using namespace SafeArray26;
  using namespace SafeArray26::Abbreviated;

  auto instance = data
      .template declare<M::Trans>(solver)
      .template param<M::Supply>()
      .template param<M::Demand>();

  const auto& ORIG = instance.template get<M::ORIG>();
  const auto& DEST = instance.template get<M::DEST>();
  const auto& LINKS = instance.template get<M::LINKS>();
  const auto& supply = instance.template get<M::supply>();
  const auto& demand = instance.template get<M::demand>();
  const auto& orig = instance.template get<M::orig>();
  const auto& dest = instance.template get<M::dest>();
  const auto& cost = instance.template get<M::cost>();
  const auto& Trans = instance.template get<M::Trans>();
  auto& Supply = instance.template get<M::Supply>();
  auto& Demand = instance.template get<M::Demand>();

  // check: sum {i in ORIG} supply[i] = sum {j in DEST} demand[j];
  expect(Sum(supply) == Sum(demand), "check: supply and demand differ");

  minimize(solver, LINKS | Sum([&](auto l) { return cost[l] * Trans[l]; }));

  for (auto i : ORIG)
    Supply[i] = subjectTo(
        solver,
        (LINKS | std::views::filter([&](auto l) { return orig[l] == i; }) |
                 Sum([&](auto l) { return Trans[l]; })) == supply[i]);
  for (auto j : DEST)
    Demand[j] = subjectTo(
        solver,
        (LINKS | std::views::filter([&](auto l) { return dest[l] == j; }) |
                 Sum([&](auto l) { return Trans[l]; })) == demand[j]);

  solveOptimally(solver);
  expectObjective(solver, 201700);
};

auto makeData() {
  using namespace M;
  auto data =
      Data<>{}
          .init<ORIG, supply>({{"GARY", 1400}, {"CLEV", 2600}, {"PITT", 2900}})
          .init<DEST, demand>({{"FRA", 900}, {"DET", 1200}, {"LAN", 600},
                               {"WIN", 400}, {"STL", 1700}, {"FRE", 1100},
                               {"LAF", 1000}})
          .arcs<LINKS, orig, dest, cost>(
              {{"GARY", "DET", 14}, {"GARY", "LAN", 11}, {"GARY", "STL", 16},
               {"GARY", "LAF", 8},  {"CLEV", "FRA", 27}, {"CLEV", "DET", 9},
               {"CLEV", "LAN", 12}, {"CLEV", "WIN", 9},  {"CLEV", "STL", 26},
               {"CLEV", "LAF", 17}, {"PITT", "FRA", 24}, {"PITT", "WIN", 13},
               {"PITT", "STL", 28}, {"PITT", "FRE", 99}});

  return data;
}

int main() { return runOnBothSolvers("transp3", model, makeData); }
