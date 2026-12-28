// Shared by the AMPL book examples. Include after the imports.
#pragma once

// For static_asserts showing that ill-typed model code does not compile.
template <class Array, class... Indices>
concept Indexable = requires(Array& a, Indices... i) { a[i...]; };

inline void expect(bool ok, std::string_view what) {
  if (!ok) throw std::runtime_error(std::string(what));
}

inline void solveOptimally(SafeArray26::SolverColumns& solver) {
  expect(solver.solve() == SafeArray26::Status::optimal,
         "not solved to optimality");
}

inline void expectObjective(const SafeArray26::SolverColumns& solver,
                            double wanted) {
  const double got = solver.objectiveValue();
  std::println("  objective {:.3f} (reference {:.3f})", got, wanted);
  expect(std::abs(got - wanted) <= 1e-6 * std::max(1.0, std::abs(wanted)),
         "objective differs from the reference value");
}

// One model definition, run unchanged on both backends.
template <class Model>
int runOnBothSolvers(std::string_view name, Model model) {
  try {
    std::println("{} / HiGHS", name);
    SafeArray26::HighsColumns highs;
    model(highs);
    std::println("{} / SCIP", name);
    SafeArray26::ScipColumns scip;
    model(scip);
  } catch (const std::exception& e) {
    std::println(std::cerr, "{}: {}", name, e.what());
    return 1;
  }
  return 0;
}

int runOnBothSolversWithData(std::string_view name, auto model, auto& data) {
  try {
    std::println("{} / HiGHS", name);
    SafeArray26::HighsColumns highs;
    model(highs, data);
    std::println("{} / SCIP", name);
    SafeArray26::ScipColumns scip;
    model(scip, data);
  } catch (const std::exception& e) {
    std::println(std::cerr, "{}: {}", name, e.what());
    return 1;
  }
  return 0;
}
