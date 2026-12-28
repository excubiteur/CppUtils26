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

module;

#include <cstddef>

export module SafeArray26:SolverColumns;

export namespace SafeArray26 {

// The solver-owned column data that decision variables write into.
class SolverColumns {
 public:
  virtual ~SolverColumns() = default;
  // Adds n continuous columns (0 <= x, zero cost); returns the first one.
  virtual std::size_t addColumns(std::size_t n) = 0;
  [[nodiscard]] virtual double cost(std::size_t column) const = 0;
  virtual void setCost(std::size_t column, double value) = 0;
};

}  // namespace SafeArray26
