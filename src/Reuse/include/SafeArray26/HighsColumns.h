#pragma once
#include <Highs.h>

#include "SolverColumns.h"

namespace SafeArray26 {

class HighsColumns final : public SolverColumns {
 public:
  std::size_t addColumns(std::size_t n) override {
    const auto first = static_cast<std::size_t>(m_lp.num_col_);
    const auto total = first + n;
    m_lp.col_cost_.resize(total, 0.0);
    m_lp.col_lower_.resize(total, 0.0);
    m_lp.col_upper_.resize(total, kHighsInf);
    m_lp.a_matrix_.start_.resize(total + 1, 0);
    m_lp.num_col_ = m_lp.a_matrix_.num_col_ = static_cast<HighsInt>(total);
    return first;
  }
  double cost(std::size_t column) const override {
    return m_lp.col_cost_.at(column);
  }
  void setCost(std::size_t column, double value) override {
    m_lp.col_cost_.at(column) = value;
  }

  // Hand this to Highs::passModel.
  [[nodiscard]] HighsLp& lp() noexcept { return m_lp; }

 private:
  HighsLp m_lp;
};

}  // namespace SafeArray26
