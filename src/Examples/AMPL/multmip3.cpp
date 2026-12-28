// AMPL book multmip3.mod: multmip1 plus minimum loads and a route limit.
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
using PROD = Set<"PROD">;

using supply = Param<"supply", double, ORIG, PROD>;
using demand = Param<"demand", double, DEST, PROD>;
using limit = Param<"limit", double, ORIG, DEST>;
using vcost = Param<"vcost", double, ORIG, DEST, PROD>;
using fcost = Param<"fcost", double, ORIG, DEST>;

using multmip3 = Model<"multmip3">;
using Trans = Var<multmip3, "Trans", double, ORIG, DEST, PROD>;
using Use = Var<multmip3, "Use", double, ORIG, DEST>;

static_assert(
    Indexable<vcost, ORIG::IndexType, DEST::IndexType, PROD::IndexType>);
static_assert(
    !Indexable<vcost, DEST::IndexType, ORIG::IndexType, PROD::IndexType>);
static_assert(
    !Indexable<Trans, ORIG::IndexType, PROD::IndexType, DEST::IndexType>);
}  // namespace M

void model(SafeArray26::SolverColumns& solver) {
  using namespace M;
  constexpr double minload = 375;
  constexpr double maxserve = 5;

  auto data =
      Data<>{}
          .set<ORIG>({"GARY", "CLEV", "PITT"})
          .set<DEST>({"FRA", "DET", "LAN", "WIN", "STL", "FRE", "LAF"})
          .set<PROD>({"bands", "coils", "plate"})
          .param<supply>()
          .param<demand>()
          .param<limit>(625)  // param limit default 625;
          .param<vcost>()
          .param<fcost>()
          .declare<Trans>(solver)
          .declare<Use>(solver);

  // (tr): these two tables are printed with the second index down the side.
  data.tableTransposed<supply>({"GARY", "CLEV", "PITT"},
                               {{"bands", {400, 700, 800}},
                                {"coils", {800, 1600, 1800}},
                                {"plate", {200, 300, 300}}});
  data.tableTransposed<demand>(
      {"FRA", "DET", "LAN", "WIN", "STL", "FRE", "LAF"},
      {{"bands", {300, 300, 100, 75, 650, 225, 250}},
       {"coils", {500, 750, 400, 250, 950, 850, 500}},
       {"plate", {100, 100, 0, 50, 200, 100, 250}}});

  data.slice<vcost>("bands", {"FRA", "DET", "LAN", "WIN", "STL", "FRE", "LAF"},
                    {{"GARY", {30, 10, 8, 10, 11, 71, 6}},
                     {"CLEV", {22, 7, 10, 7, 21, 82, 13}},
                     {"PITT", {19, 11, 12, 10, 25, 83, 15}}});
  data.slice<vcost>("coils", {"FRA", "DET", "LAN", "WIN", "STL", "FRE", "LAF"},
                    {{"GARY", {39, 14, 11, 14, 16, 82, 8}},
                     {"CLEV", {27, 9, 12, 9, 26, 95, 17}},
                     {"PITT", {24, 14, 17, 13, 28, 99, 20}}});
  data.slice<vcost>("plate", {"FRA", "DET", "LAN", "WIN", "STL", "FRE", "LAF"},
                    {{"GARY", {41, 15, 12, 16, 17, 86, 8}},
                     {"CLEV", {29, 9, 13, 9, 28, 99, 18}},
                     {"PITT", {26, 14, 17, 13, 31, 104, 20}}});

  data.table<fcost>(
      {"FRA", "DET", "LAN", "WIN", "STL", "FRE", "LAF"},
      {{"GARY", {3000, 1200, 1200, 1200, 2500, 3500, 2500}},
       {"CLEV", {2000, 1000, 1500, 1200, 2500, 3000, 2200}},
       {"PITT", {2000, 1200, 1500, 1500, 2500, 3500, 2200}}});

  const auto& O = data.get<ORIG>();
  const auto& D = data.get<DEST>();
  const auto& P = data.get<PROD>();
  const auto& s = data.get<supply>();
  const auto& d = data.get<demand>();
  const auto& cap = data.get<limit>();
  const auto& v = data.get<vcost>();
  const auto& f = data.get<fcost>();
  const auto& x = data.get<Trans>();
  const auto& y = data.get<Use>();

  // check {p in PROD}: sum supply[i,p] = sum demand[j,p];
  for (auto p : P)
    expect((O | Sum([&](auto i) { return s[i, p]; })) ==
               (D | Sum([&](auto j) { return d[j, p]; })),
           "check: supply and demand differ");

  for (auto i : O)
    for (auto j : D) y[i, j].binary();

  minimize(solver, (O | Sum([&](auto i) {
                     return D | Sum([&](auto j) {
                              return P | Sum([&](auto p) {
                                       return v[i, j, p] * x[i, j, p];
                                     });
                            });
                   })) + (O | Sum([&](auto i) {
                     return D | Sum([&](auto j) { return f[i, j] * y[i, j]; });
                   })));

  for (auto i : O)
    for (auto p : P)
      subjectTo(solver,
                (D | Sum([&](auto j) { return x[i, j, p]; })) == s[i, p]);
  for (auto j : D)
    for (auto p : P)
      subjectTo(solver,
                (O | Sum([&](auto i) { return x[i, j, p]; })) == d[j, p]);
  for (auto i : O)
    for (auto j : D) {
      const auto load = P | Sum([&](auto p) { return x[i, j, p]; });
      subjectTo(solver, load <= cap[i, j] * y[i, j]);  // Multi
      subjectTo(solver, load >= minload * y[i, j]);  // Min_Ship
    }
  for (auto i : O)  // Max_Serve
    subjectTo(solver, (D | Sum([&](auto j) { return y[i, j]; })) <= maxserve);

  solveOptimally(solver);
  expectObjective(solver, 235625);

  std::size_t used = 0;
  for (auto i : O)
    for (auto j : D) used += y[i, j].solution() > 0.5;
  std::println("  routes used: {}", used);
}

int main() { return runOnBothSolvers("multmip3", model); }
