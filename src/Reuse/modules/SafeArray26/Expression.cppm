/*
 * Copyright © 2026 Frederick Koh
 *
 * This software is released into the public domain under The Unlicense.
 * You are free to use, modify, distribute, sublicense, and sell this software
 * for any purpose, commercial or non-commercial, without restriction.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND.
 *
 * See https://unlicense.org/ for the full license text.
 */

export module SafeArray26:Expression;

import std;
import :SolverColumns;

export namespace SafeArray26 {

// A linear expression over the columns of one solver: sum(a_k x_k) + constant.
class Expr {
 public:
  Expr() = default;
  Expr(double constant) : m_constant(constant) {}
  Expr(SolverColumns* solver, Term term) : m_solver(solver), m_terms{term} {}

  [[nodiscard]] SolverColumns* solver() const noexcept { return m_solver; }
  [[nodiscard]] double constant() const noexcept { return m_constant; }
  [[nodiscard]] const std::vector<Term>& terms() const noexcept {
    return m_terms;
  }

  Expr& operator+=(const Expr& other) {
    adopt(other.m_solver);
    m_terms.insert(m_terms.end(), other.m_terms.begin(), other.m_terms.end());
    m_constant += other.m_constant;
    return *this;
  }
  Expr& operator*=(double k) {
    for (auto& t : m_terms) t.coefficient *= k;
    m_constant *= k;
    return *this;
  }

  // Terms with repeated columns added together.
  [[nodiscard]] std::vector<Term> compacted() const {
    std::map<std::size_t, double> sum;
    for (const auto& t : m_terms) sum[t.column] += t.coefficient;
    std::vector<Term> result;
    for (const auto& [column, a] : sum)
      if (a != 0.0) result.push_back({column, a});
    return result;
  }

 private:
  void adopt(SolverColumns* other) {
    if (m_solver && other && m_solver != other)
      throw std::invalid_argument("Expression mixes two solver models");
    if (!m_solver) m_solver = other;
  }

  SolverColumns* m_solver = nullptr;
  std::vector<Term> m_terms;
  double m_constant = 0.0;
};

// Expr itself, or a variable reference that converts to one.
template <class T>
concept VariableLike = std::same_as<std::remove_cvref_t<T>, Expr> ||
                       requires(const std::remove_cvref_t<T>& t) {
                         { t.toExpr() } -> std::same_as<Expr>;
                       };
template <class T>
concept Scalar = std::is_arithmetic_v<std::remove_cvref_t<T>>;
template <class T>
concept Operand = VariableLike<T> || Scalar<T>;
// Binary operators need at least one side that involves a variable.
template <class L, class R>
concept LinearPair = Operand<L> && Operand<R> &&
                     (VariableLike<L> || VariableLike<R>);

template <Operand T>
Expr toExpr(const T& value) {
  if constexpr (Scalar<T>)
    return Expr{static_cast<double>(value)};
  else if constexpr (std::same_as<T, Expr>)
    return value;
  else
    return value.toExpr();
}

template <class L, class R>
  requires LinearPair<L, R>
Expr operator+(const L& l, const R& r) {
  Expr e = toExpr(l);
  e += toExpr(r);
  return e;
}
template <class L, class R>
  requires LinearPair<L, R>
Expr operator-(const L& l, const R& r) {
  Expr e = toExpr(r);
  e *= -1.0;
  e += toExpr(l);
  return e;
}
template <VariableLike T>
Expr operator-(const T& t) {
  Expr e = toExpr(t);
  e *= -1.0;
  return e;
}
template <Scalar S, VariableLike T>
Expr operator*(S k, const T& t) {
  Expr e = toExpr(t);
  e *= static_cast<double>(k);
  return e;
}
template <VariableLike T, Scalar S>
Expr operator*(const T& t, S k) {
  return k * t;
}

// lower <= body <= upper, with the constant already moved into the bounds.
struct Constraint {
  Expr body;
  double lower;
  double upper;
};

template <class L, class R>
  requires LinearPair<L, R>
Constraint operator<=(const L& l, const R& r) {
  Expr e = l - r;
  const double rhs = -e.constant();
  return {std::move(e), -infinity, rhs};
}
template <class L, class R>
  requires LinearPair<L, R>
Constraint operator>=(const L& l, const R& r) {
  Expr e = l - r;
  const double rhs = -e.constant();
  return {std::move(e), rhs, infinity};
}
template <class L, class R>
  requires LinearPair<L, R>
Constraint operator==(const L& l, const R& r) {
  Expr e = l - r;
  const double rhs = -e.constant();
  return {std::move(e), rhs, rhs};
}

// Handle to a row. Default constructible so it can live in a typed array, which
// gives AMPL's indexed constraints: subject to Time {t in T}.
struct Row {
  SolverColumns* solver = nullptr;
  std::size_t id = 0;
  [[nodiscard]] double dual() const {
    if (!solver) throw std::logic_error("Row was never added to a model");
    return solver->rowDual(id);
  }
};

Row subjectTo(SolverColumns& solver, const Constraint& c) {
  if (c.body.solver() && c.body.solver() != &solver)
    throw std::invalid_argument("Constraint belongs to another solver model");
  const auto terms = c.body.compacted();
  return {&solver, solver.addRow(c.lower, c.upper, terms)};
}

// A convex (piecewise-linear) cost. It is its own type so that it can only be
// minimised: maximize(solver, profit + cost) does not compile.
struct Convex {
  Expr value;
};
// linear - convex: only meaningful when maximised.
struct Concave {
  Expr value;
};

inline Convex operator+(const Convex& a, const Convex& b) {
  return {a.value + b.value};
}
template <Operand L>
Convex operator+(const L& l, const Convex& c) {
  return {toExpr(l) + c.value};
}
template <Operand L>
Concave operator-(const L& l, const Convex& c) {
  return {toExpr(l) - c.value};
}

namespace Detail {
void setObjective(SolverColumns& solver, Sense sense, const Expr& e) {
  if (e.solver() && e.solver() != &solver)
    throw std::invalid_argument("Objective belongs to another solver model");
  for (std::size_t c = 0; c < solver.columnCount(); ++c) solver.setCost(c, 0.0);
  for (const auto& t : e.compacted()) solver.setCost(t.column, t.coefficient);
  solver.setObjective(sense, e.constant());
}
}  // namespace Detail

template <Operand T>
void minimize(SolverColumns& solver, const T& e) {
  Detail::setObjective(solver, Sense::minimize, toExpr(e));
}
template <Operand T>
void maximize(SolverColumns& solver, const T& e) {
  Detail::setObjective(solver, Sense::maximize, toExpr(e));
}
void minimize(SolverColumns& solver, const Convex& e) {
  Detail::setObjective(solver, Sense::minimize, e.value);
}
void maximize(SolverColumns& solver, const Concave& e) {
  Detail::setObjective(solver, Sense::maximize, e.value);
}

// AMPL's <<breakpoints; slopes>> x, for non-decreasing slopes and f(0) = 0.
// Adds a column z with z >= every linear piece of f(x).
template <VariableLike T>
Convex convexPiecewise(SolverColumns& solver, const T& x,
                       std::initializer_list<double> breakpoints,
                       std::initializer_list<double> slopes) {
  const std::vector<double> b(breakpoints), s(slopes);
  if (s.size() != b.size() + 1 || !std::ranges::is_sorted(b) ||
      !std::ranges::is_sorted(s))
    throw std::invalid_argument("Not a convex piecewise-linear function");
  const auto z = solver.addColumns(1);
  solver.setBounds(z, -infinity, infinity);
  const Expr zExpr{&solver, Term{z, 1.0}};
  // Piece k is s[k] * x + c[k]; adjacent pieces meet at b[k].
  std::vector<double> c(s.size(), 0.0);
  const auto zero = static_cast<std::size_t>(
      std::ranges::upper_bound(b, 0.0) - b.begin());
  for (std::size_t k = zero + 1; k < s.size(); ++k)
    c[k] = c[k - 1] + (s[k - 1] - s[k]) * b[k - 1];
  for (std::size_t k = zero; k-- > 0;) c[k] = c[k + 1] + (s[k + 1] - s[k]) * b[k];
  for (std::size_t k = 0; k < s.size(); ++k)
    subjectTo(solver, zExpr >= s[k] * toExpr(x) + c[k]);
  return {zExpr};
}

}  // namespace SafeArray26
