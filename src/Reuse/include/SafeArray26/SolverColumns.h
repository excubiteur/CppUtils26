#pragma once
#include <cstddef>

namespace SafeArray26 {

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
