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

// Scalar parameters.
inline constexpr double minload = 375;
inline constexpr double maxserve = 5;
}  // namespace M

// Parameters are shared by both runs; variables belong to one solver.
constexpr auto model = [](SafeArray26::SolverColumns& solver,
                          const auto& data) {
  using namespace SafeArray26;
  using namespace SafeArray26::Abbreviated;

  const auto instance = data
      .template declare<M::Trans>(solver)
      .template declare<M::Use>(solver);

  const auto& ORIG = instance.template get<M::ORIG>();
  const auto& DEST = instance.template get<M::DEST>();
  const auto& PROD = instance.template get<M::PROD>();
  const auto& supply = instance.template get<M::supply>();
  const auto& demand = instance.template get<M::demand>();
  const auto& limit = instance.template get<M::limit>();
  const auto& vcost = instance.template get<M::vcost>();
  const auto& fcost = instance.template get<M::fcost>();
  const auto& Trans = instance.template get<M::Trans>();
  const auto& Use = instance.template get<M::Use>();

  // check {p in PROD}: sum supply[i,p] = sum demand[j,p];
  for (auto p : PROD)
    expect((ORIG | Sum([&](auto i) { return supply[i, p]; })) ==
               (DEST | Sum([&](auto j) { return demand[j, p]; })),
           "check: supply and demand differ");

  for (auto i : ORIG)
    for (auto j : DEST) Use[i, j].binary();

  minimize(solver, (ORIG | Sum([&](auto i) {
                     return DEST | Sum([&](auto j) {
                              return PROD | Sum([&](auto p) {
                                       return vcost[i, j, p] * Trans[i, j, p];
                                     });
                            });
                   })) + (ORIG | Sum([&](auto i) {
                     return DEST | Sum([&](auto j) {
                              return fcost[i, j] * Use[i, j];
                            });
                   })));

  for (auto i : ORIG)
    for (auto p : PROD)
      subjectTo(solver,
                (DEST | Sum([&](auto j) { return Trans[i, j, p]; })) ==
                    supply[i, p]);
  for (auto j : DEST)
    for (auto p : PROD)
      subjectTo(solver,
                (ORIG | Sum([&](auto i) { return Trans[i, j, p]; })) ==
                    demand[j, p]);
  for (auto i : ORIG)
    for (auto j : DEST) {
      const auto load = PROD | Sum([&](auto p) { return Trans[i, j, p]; });
      subjectTo(solver, load <= limit[i, j] * Use[i, j]);  // Multi
      subjectTo(solver, load >= M::minload * Use[i, j]);  // Min_Ship
    }
  for (auto i : ORIG)  // Max_Serve
    subjectTo(solver,
              (DEST | Sum([&](auto j) { return Use[i, j]; })) <= M::maxserve);

  solveOptimally(solver);
  expectObjective(solver, 235625);

  std::size_t used = 0;
  for (auto i : ORIG)
    for (auto j : DEST) used += Use[i, j].solution() > 0.5;
  std::println("  routes used: {}", used);
};

auto makeData() {
  using namespace M;

  const std::initializer_list<std::string> origins = {"GARY", "CLEV", "PITT"};
  const std::initializer_list<std::string> destinations = {
      "FRA", "DET", "LAN", "WIN", "STL", "FRE", "LAF"};
  const std::initializer_list<std::string> products = {
      "bands", "coils", "plate"};
  auto data =
      Data<>{}
          .set<ORIG>(origins)
          .set<DEST>(destinations)
          .set<PROD>(products)
          .param<supply>()
          .param<demand>()
          .param<limit>(625)  // param limit default 625;
          .param<vcost>()
          .param<fcost>();

  // (tr): these two tables are printed with the second index down the side.
  data.tableTransposed<supply>(origins,
                               {{"bands", {400, 700, 800}},
                                {"coils", {800, 1600, 1800}},
                                {"plate", {200, 300, 300}}});
  data.tableTransposed<demand>(
      destinations,
      {{"bands", {300, 300, 100, 75, 650, 225, 250}},
       {"coils", {500, 750, 400, 250, 950, 850, 500}},
       {"plate", {100, 100, 0, 50, 200, 100, 250}}});

  data.slice<vcost>("bands", destinations,
                    {{"GARY", {30, 10, 8, 10, 11, 71, 6}},
                     {"CLEV", {22, 7, 10, 7, 21, 82, 13}},
                     {"PITT", {19, 11, 12, 10, 25, 83, 15}}});
  data.slice<vcost>("coils", destinations,
                    {{"GARY", {39, 14, 11, 14, 16, 82, 8}},
                     {"CLEV", {27, 9, 12, 9, 26, 95, 17}},
                     {"PITT", {24, 14, 17, 13, 28, 99, 20}}});
  data.slice<vcost>("plate", destinations,
                    {{"GARY", {41, 15, 12, 16, 17, 86, 8}},
                     {"CLEV", {29, 9, 13, 9, 28, 99, 18}},
                     {"PITT", {26, 14, 17, 13, 31, 104, 20}}});

  data.table<fcost>(
      destinations,
      {{"GARY", {3000, 1200, 1200, 1200, 2500, 3500, 2500}},
       {"CLEV", {2000, 1000, 1500, 1200, 2500, 3000, 2200}},
       {"PITT", {2000, 1200, 1500, 1500, 2500, 3500, 2200}}});

  return data;
}

int main() { return runOnBothSolvers("multmip3", model, makeData); }
