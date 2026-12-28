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

export module SafeArray26:SolverColumns;

import std;

export namespace SafeArray26 {

inline constexpr double infinity = std::numeric_limits<double>::infinity();

struct Term {
  std::size_t column;
  double coefficient;
};

enum class Sense { minimize, maximize };
enum class Status { optimal, infeasible, unbounded, other };

// The solver-owned model: columns, rows, objective and (after solve) results.
class SolverColumns {
 public:
  virtual ~SolverColumns() = default;
  // Adds n continuous columns (0 <= x, zero cost); returns the first one.
  virtual std::size_t addColumns(std::size_t n) = 0;
  [[nodiscard]] virtual std::size_t columnCount() const = 0;
  [[nodiscard]] virtual double cost(std::size_t column) const = 0;
  virtual void setCost(std::size_t column, double value) = 0;
  // Use +/-SafeArray26::infinity for a missing bound.
  virtual void setBounds(std::size_t column, double lower, double upper) = 0;
  virtual void setInteger(std::size_t column, bool integer) = 0;
  // Columns in `terms` must be distinct. Returns the row number.
  virtual std::size_t addRow(double lower, double upper,
                             std::span<const Term> terms) = 0;
  virtual void setObjective(Sense sense, double offset) = 0;

  virtual Status solve() = 0;
  // Only meaningful after solve() has returned Status::optimal.
  [[nodiscard]] virtual double objectiveValue() const = 0;
  [[nodiscard]] virtual double solution(std::size_t column) const = 0;
  // Shadow price of a row; throws if the backend or model has none.
  [[nodiscard]] virtual double rowDual(std::size_t row) const = 0;
};

}  // namespace SafeArray26
