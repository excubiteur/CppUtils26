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

#include <Highs.h>

export module SafeArray26.Highs;

import std;
export import SafeArray26;

 

export namespace SafeArray26 {

class HighsColumns final : public SolverColumns {
 public:
  HighsColumns() {
    m_lp.a_matrix_.format_ = MatrixFormat::kRowwise;
    m_lp.a_matrix_.start_ = {0};
  }

  std::size_t addColumns(std::size_t n) override {
    const auto first = static_cast<std::size_t>(m_lp.num_col_);
    const auto total = first + n;
    m_lp.col_cost_.resize(total, 0.0);
    m_lp.col_lower_.resize(total, 0.0);
    m_lp.col_upper_.resize(total, kHighsInf);
    m_integrality.resize(total, HighsVarType::kContinuous);
    m_lp.num_col_ = m_lp.a_matrix_.num_col_ = static_cast<HighsInt>(total);
    return first;
  }
  std::size_t columnCount() const override {
    return static_cast<std::size_t>(m_lp.num_col_);
  }
  double cost(std::size_t column) const override {
    return m_lp.col_cost_.at(column);
  }
  void setCost(std::size_t column, double value) override {
    m_lp.col_cost_.at(column) = value;
  }
  void setBounds(std::size_t column, double lower, double upper) override {
    m_lp.col_lower_.at(column) = lower;
    m_lp.col_upper_.at(column) = upper;
  }
  void setInteger(std::size_t column, bool integer) override {
    m_integrality.at(column) =
        integer ? HighsVarType::kInteger : HighsVarType::kContinuous;
  }
  std::size_t addRow(double lower, double upper,
                     std::span<const Term> terms) override {
    for (const auto& t : terms) {
      if (t.column >= columnCount())
        throw std::out_of_range("Row refers to an unknown column");
      m_lp.a_matrix_.index_.push_back(static_cast<HighsInt>(t.column));
      m_lp.a_matrix_.value_.push_back(t.coefficient);
    }
    m_lp.a_matrix_.start_.push_back(
        static_cast<HighsInt>(m_lp.a_matrix_.index_.size()));
    m_lp.row_lower_.push_back(lower);
    m_lp.row_upper_.push_back(upper);
    m_lp.a_matrix_.num_row_ = ++m_lp.num_row_;
    return static_cast<std::size_t>(m_lp.num_row_ - 1);
  }
  void setObjective(Sense sense, double offset) override {
    m_lp.sense_ = sense == Sense::minimize ? ObjSense::kMinimize
                                           : ObjSense::kMaximize;
    m_lp.offset_ = offset;
  }

  Status solve() override {
    m_highs.clear();
    m_highs.setOptionValue("output_flag", false);
    m_highs.setOptionValue("mip_rel_gap", 0.0);
    if (m_highs.passModel(lp()) == HighsStatus::kError ||
        m_highs.run() == HighsStatus::kError)
      throw std::runtime_error("HiGHS rejected the model");
    switch (m_highs.getModelStatus()) {
      case HighsModelStatus::kOptimal:
        return Status::optimal;
      case HighsModelStatus::kInfeasible:
        return Status::infeasible;
      case HighsModelStatus::kUnbounded:
        return Status::unbounded;
      default:
        return Status::other;
    }
  }
  double objectiveValue() const override {
    return m_highs.getInfo().objective_function_value;
  }
  double solution(std::size_t column) const override {
    return m_highs.getSolution().col_value.at(column);
  }
  double rowDual(std::size_t row) const override {
    if (!m_highs.getSolution().dual_valid)
      throw std::logic_error("No duals (integer model or not solved)");
    return m_highs.getSolution().row_dual.at(row);
  }

  // The complete model, as handed to Highs::passModel.
  [[nodiscard]] const HighsLp& lp() noexcept {
    const bool integer = std::ranges::any_of(m_integrality, [](HighsVarType t) {
      return t != HighsVarType::kContinuous;
    });
    if (integer)
      m_lp.integrality_ = m_integrality;
    else
      m_lp.integrality_.clear();
    return m_lp;
  }

 private:
  HighsLp m_lp;
  std::vector<HighsVarType> m_integrality;
  Highs m_highs;
};

}  // namespace SafeArray26
