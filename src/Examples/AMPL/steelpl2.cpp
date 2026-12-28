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

void model(SafeArray26::SolverColumns& solver) {
  using namespace M;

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
          .param<market>()
          .declare<Make>(solver)
          .declare<Inv>(solver)
          .declare<Sell>(solver)
          .declare<Use>(solver)
          .param<Time>();

  data.table<revenue>({"1", "2", "3", "4"}, {{"bands", {25, 26, 27, 27}},
                                             {"coils", {30, 35, 37, 39}}});
  data.table<commit>({"1", "2", "3", "4"},
                     {{"bands", {3500, 5900, 3900, 6400}},
                      {"coils", {2500, 2400, 3400, 4100}}});
  data.table<market>({"1", "2", "3", "4"},
                     {{"bands", {6000, 6000, 4000, 6500}},
                      {"coils", {4000, 2500, 3500, 4200}}});

  const auto& P = data.get<PROD>();
  const auto& T = data.get<WEEKS>();
  const auto& stocks = data.get<STOCKS>();
  const auto& r = data.get<rate>();
  const auto& start = data.get<inv0>();
  const auto& pc = data.get<prodcost>();
  const auto& ic = data.get<invcost>();
  const auto& lo = data.get<avail_min>();
  const auto& hi = data.get<avail_max>();
  const auto& pen = data.get<time_penalty>();
  const auto& rev = data.get<revenue>();
  const auto& least = data.get<commit>();
  const auto& most = data.get<market>();
  const auto& make = data.get<Make>();
  const auto& inv = data.get<Inv>();
  const auto& sell = data.get<Sell>();
  const auto& use = data.get<Use>();

  // The stock level at the start and at the end of week t.
  const auto before = [&](WEEKS::IndexType t) {
    return stocks.at(t.position());
  };
  const auto after = [&](WEEKS::IndexType t) {
    return stocks.at(t.position() + 1);
  };

  for (auto p : P)
    for (auto t : T) sell[p, t].bounds(least[p, t], most[p, t]);

  const auto trading = P | Sum([&](auto p) {
    return T | Sum([&](auto t) {
             return rev[p, t] * sell[p, t] - pc[p] * make[p, t] -
                    ic[p] * inv[p, after(t)];
           });
  });
  // As in the book, Inv[p,0] is fixed and carries no charge.
  const auto hours = T | Sum([&](auto t) {
    return convexPiecewise(solver, use[t], {lo[t], hi[t]},
                           {0, pen[t], 100000});
  });
  maximize(solver, trading - hours);

  for (auto t : T)
    data.get<Time>()[t] = subjectTo(
        solver,
        (P | Sum([&](auto p) { return (1 / r[p]) * make[p, t]; })) == use[t]);
  for (auto p : P)
    subjectTo(solver, inv[p, stocks.at(0)] == start[p]);
  for (auto p : P)
    for (auto t : T)
      subjectTo(solver, make[p, t] + inv[p, before(t)] ==
                            sell[p, t] + inv[p, after(t)]);

  solveOptimally(solver);
  expectObjective(solver, -1576814.857142857);
  for (auto t : T)
    std::println("  week {}: {:.2f} hours", t.position() + 1, use[t].solution());
}

int main() { return runOnBothSolvers("steelpl2", model); }
