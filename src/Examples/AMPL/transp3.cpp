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

void model(SafeArray26::SolverColumns& solver) {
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
               {"PITT", "STL", 28}, {"PITT", "FRE", 99}})
          .declare<Trans>(solver)
          .param<Supply>()
          .param<Demand>();

  const auto& O = data.get<ORIG>();
  const auto& D = data.get<DEST>();
  const auto& L = data.get<LINKS>();
  const auto& s = data.get<supply>();
  const auto& d = data.get<demand>();
  const auto& from = data.get<orig>();
  const auto& to = data.get<dest>();
  const auto& c = data.get<cost>();
  const auto& x = data.get<Trans>();

  // check: sum {i in ORIG} supply[i] = sum {j in DEST} demand[j];
  expect(Sum(s) == Sum(d), "check: supply and demand differ");

  minimize(solver, L | Sum([&](auto l) { return c[l] * x[l]; }));

  for (auto i : O)
    data.get<Supply>()[i] = subjectTo(
        solver, (L | std::views::filter([&](auto l) { return from[l] == i; }) |
                 Sum([&](auto l) { return x[l]; })) == s[i]);
  for (auto j : D)
    data.get<Demand>()[j] = subjectTo(
        solver, (L | std::views::filter([&](auto l) { return to[l] == j; }) |
                 Sum([&](auto l) { return x[l]; })) == d[j]);

  solveOptimally(solver);
  expectObjective(solver, 201700);
}

int main() { return runOnBothSolvers("transp3", model); }
