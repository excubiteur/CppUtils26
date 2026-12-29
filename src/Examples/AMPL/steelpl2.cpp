// AMPL book steelpl2.mod: multi-week production with a piecewise-linear charge
// for hours worked.
#include <cmath>

import std;
import SafeArray26.Highs;
import SafeArray26.Scip;

#include "common.h"

namespace M {
using namespace SafeArray26;
using namespace SafeArray26::Abbreviated;

using PROD = Set<"PROD">;
using WEEKS = Set<"WEEKS">;    // 1..T
using STOCKS = Set<"STOCKS">;  // 0..T, so Inv can't be indexed by a week

using rate = Param<"rate", double, PROD>;
using inv0 = Param<"inv0", double, PROD>;
using prodcost = Param<"prodcost", double, PROD>;
using invcost = Param<"invcost", double, PROD>;
using avail_min = Param<"avail_min", double, WEEKS>;
using avail_max = Param<"avail_max", double, WEEKS>;
using time_penalty = Param<"time_penalty", double, WEEKS>;
using revenue = Param<"revenue", double, PROD, WEEKS>;
using commit = Param<"commit", double, PROD, WEEKS>;
using market = Param<"market", double, PROD, WEEKS>;

using steel = Model<"steelpl2">;
using Make = Var<steel, "Make", double, PROD, WEEKS>;
using Inv = Var<steel, "Inv", double, PROD, STOCKS>;
using Sell = Var<steel, "Sell", double, PROD, WEEKS>;
using Use = Var<steel, "Use", double, WEEKS>;
using Time = Param<"Time", Row, WEEKS>;

static_assert(!Indexable<Inv, PROD::IndexType, WEEKS::IndexType>);
// A convex cost can be subtracted from a profit, never added to one.
template <class Objective>
concept Maximizable = requires(SolverColumns& s, Objective e) { maximize(s, e); };
static_assert(Maximizable<Concave>);
static_assert(!Maximizable<Convex>);
}  // namespace M

// Parameters are shared by both runs; variables belong to one solver.
constexpr auto model = [](SafeArray26::SolverColumns& solver,
                          const auto& data) {
  using namespace SafeArray26;
  using namespace SafeArray26::Abbreviated;

  auto instance = data
      .template declare<M::Make>(solver)
      .template declare<M::Inv>(solver)
      .template declare<M::Sell>(solver)
      .template declare<M::Use>(solver)
      .template param<M::Time>();

  const auto& PROD = instance.template get<M::PROD>();
  const auto& WEEKS = instance.template get<M::WEEKS>();
  const auto& STOCKS = instance.template get<M::STOCKS>();
  const auto& rate = instance.template get<M::rate>();
  const auto& inv0 = instance.template get<M::inv0>();
  const auto& prodcost = instance.template get<M::prodcost>();
  const auto& invcost = instance.template get<M::invcost>();
  const auto& avail_min = instance.template get<M::avail_min>();
  const auto& avail_max = instance.template get<M::avail_max>();
  const auto& time_penalty = instance.template get<M::time_penalty>();
  const auto& revenue = instance.template get<M::revenue>();
  const auto& commit = instance.template get<M::commit>();
  const auto& market = instance.template get<M::market>();
  const auto& Make = instance.template get<M::Make>();
  const auto& Inv = instance.template get<M::Inv>();
  const auto& Sell = instance.template get<M::Sell>();
  const auto& Use = instance.template get<M::Use>();
  auto& Time = instance.template get<M::Time>();

  // The stock level at the start and at the end of week t.
  const auto before = [&](M::WEEKS::IndexType t) {
    return STOCKS.at(t.position());
  };
  const auto after = [&](M::WEEKS::IndexType t) {
    return STOCKS.at(t.position() + 1);
  };

  for (auto p : PROD)
    for (auto t : WEEKS) Sell[p, t].bounds(commit[p, t], market[p, t]);

  const auto trading = PROD | Sum([&](auto p) {
    return WEEKS | Sum([&](auto t) {
             return revenue[p, t] * Sell[p, t] - prodcost[p] * Make[p, t] -
                    invcost[p] * Inv[p, after(t)];
           });
  });
  // As in the book, Inv[p,0] is fixed and carries no charge.
  const auto hours = WEEKS | Sum([&](auto t) {
    return convexPiecewise(solver, Use[t], {avail_min[t], avail_max[t]},
                           {0, time_penalty[t], 100000});
  });
  maximize(solver, trading - hours);

  for (auto t : WEEKS)
    Time[t] = subjectTo(
        solver,
        (PROD | Sum([&](auto p) { return (1 / rate[p]) * Make[p, t]; })) ==
            Use[t]);
  for (auto p : PROD)
    subjectTo(solver, Inv[p, STOCKS.at(0)] == inv0[p]);
  for (auto p : PROD)
    for (auto t : WEEKS)
      subjectTo(solver, Make[p, t] + Inv[p, before(t)] ==
                            Sell[p, t] + Inv[p, after(t)]);

  solveOptimally(solver);
  expectObjective(solver, -1576814.857142857);
  for (auto t : WEEKS)
    std::println("  week {}: {:.2f} hours", t.position() + 1, Use[t].solution());
};

auto makeData() {
  using namespace M;

  const std::initializer_list<std::string> weeks = {"1", "2", "3", "4"};
  auto data =
      Data<>{}
          .init<PROD, rate, inv0, prodcost, invcost>(
              {{"bands", 200, 10, 10, 2.5}, {"coils", 140, 0, 11, 3}})
          .init<WEEKS, avail_min, avail_max, time_penalty>(
              {{"1", 35, 42, 3100}, {"2", 35, 42, 3000},
               {"3", 30, 40, 3700}, {"4", 35, 42, 3100}})
          .set<STOCKS>({"0", "1", "2", "3", "4"})
          .param<revenue>()
          .param<commit>()
          .param<market>();

  data.table<revenue>(weeks, {{"bands", {25, 26, 27, 27}},
                              {"coils", {30, 35, 37, 39}}});
  data.table<commit>(weeks, {{"bands", {3500, 5900, 3900, 6400}},
                             {"coils", {2500, 2400, 3400, 4100}}});
  data.table<market>(weeks, {{"bands", {6000, 6000, 4000, 6500}},
                             {"coils", {4000, 2500, 3500, 4200}}});

  return data;
}

int main() { return runOnBothSolvers("steelpl2", model, makeData); }
