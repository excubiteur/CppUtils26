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

#include <scip/scip.h>
#include <scip/scipdefplugins.h>

export module SafeArray26.Scip;

import std;
export import SafeArray26;

export namespace SafeArray26 {

class ScipColumns final : public SolverColumns {
 public:
  ScipColumns() {
    check(SCIPcreate(&m_scip));
    check(SCIPincludeDefaultPlugins(m_scip));
    check(SCIPcreateProbBasic(m_scip, "model"));
  }
  ~ScipColumns() override {
    (void)SCIPfreeTransform(m_scip);
    for (auto*& var : m_vars) (void)SCIPreleaseVar(m_scip, &var);
    (void)SCIPfree(&m_scip);
  }
  ScipColumns(const ScipColumns&) = delete;
  ScipColumns& operator=(const ScipColumns&) = delete;

  std::size_t addColumns(std::size_t n) override {
    edit();
    const auto first = m_vars.size();
    m_vars.reserve(first + n);
    for (std::size_t i = 0; i < n; ++i) {
      const auto name = "x" + std::to_string(first + i);
      SCIP_VAR* var = nullptr;
      check(SCIPcreateVarBasic(m_scip, &var, name.c_str(), 0.0,
                               SCIPinfinity(m_scip), 0.0,
                               SCIP_VARTYPE_CONTINUOUS));
      m_vars.push_back(var);
      check(SCIPaddVar(m_scip, var));
    }
    return first;
  }
  double cost(std::size_t column) const override {
    return SCIPvarGetObj(m_vars.at(column));
  }
  void setCost(std::size_t column, double value) override {
    edit();
    check(SCIPchgVarObj(m_scip, m_vars.at(column), value));
  }

  std::size_t columnCount() const override { return m_vars.size(); }
  void setBounds(std::size_t column, double lower, double upper) override {
    edit();
    check(SCIPchgVarLb(m_scip, m_vars.at(column), clamp(lower)));
    check(SCIPchgVarUb(m_scip, m_vars.at(column), clamp(upper)));
  }
  void setInteger(std::size_t column, bool integer) override {
    edit();
    SCIP_Bool infeasible = FALSE;
    check(SCIPchgVarType(
        m_scip, m_vars.at(column),
        integer ? SCIP_VARTYPE_INTEGER : SCIP_VARTYPE_CONTINUOUS, &infeasible));
  }
  std::size_t addRow(double lower, double upper,
                     std::span<const Term> terms) override {
    edit();
    const auto name = "c" + std::to_string(m_rows);
    SCIP_CONS* cons = nullptr;
    check(SCIPcreateConsBasicLinear(m_scip, &cons, name.c_str(), 0, nullptr,
                                    nullptr, clamp(lower), clamp(upper)));
    for (const auto& t : terms)
      check(SCIPaddCoefLinear(m_scip, cons, m_vars.at(t.column),
                              t.coefficient));
    check(SCIPaddCons(m_scip, cons));
    check(SCIPreleaseCons(m_scip, &cons));
    return m_rows++;
  }
  void setObjective(Sense sense, double offset) override {
    edit();
    check(SCIPsetObjsense(m_scip, sense == Sense::minimize
                                      ? SCIP_OBJSENSE_MINIMIZE
                                      : SCIP_OBJSENSE_MAXIMIZE));
    check(SCIPaddOrigObjoffset(m_scip, offset - SCIPgetOrigObjoffset(m_scip)));
  }
  Status solve() override {
    edit();
    SCIPsetMessagehdlrQuiet(m_scip, TRUE);
    check(SCIPsolve(m_scip));
    switch (SCIPgetStatus(m_scip)) {
      case SCIP_STATUS_OPTIMAL:
        return Status::optimal;
      case SCIP_STATUS_INFEASIBLE:
        return Status::infeasible;
      case SCIP_STATUS_UNBOUNDED:
        return Status::unbounded;
      default:
        return Status::other;
    }
  }
  double objectiveValue() const override {
    return SCIPgetSolOrigObj(m_scip, best());
  }
  double solution(std::size_t column) const override {
    return SCIPgetSolVal(m_scip, best(), m_vars.at(column));
  }
  double rowDual(std::size_t) const override {
    throw std::logic_error("The SCIP backend does not provide duals");
  }

  [[nodiscard]] SCIP* scip() noexcept { return m_scip; }
  [[nodiscard]] SCIP_VAR* var(std::size_t column) { return m_vars.at(column); }

 private:
  static void check(SCIP_RETCODE code) {
    if (code != SCIP_OKAY) throw std::runtime_error("SCIP call failed");
  }
  // A solved problem must drop its transformed copy before it can change.
  void edit() {
    if (SCIPgetStage(m_scip) != SCIP_STAGE_PROBLEM)
      check(SCIPfreeTransform(m_scip));
  }
  double clamp(double v) const {
    return std::clamp(v, -SCIPinfinity(m_scip), SCIPinfinity(m_scip));
  }
  SCIP_SOL* best() const {
    SCIP_SOL* sol = SCIPgetBestSol(m_scip);
    if (!sol) throw std::logic_error("No solution");
    return sol;
  }

  SCIP* m_scip = nullptr;
  std::vector<SCIP_VAR*> m_vars;  // handles; the values live in SCIP
  std::size_t m_rows = 0;
};

}  // namespace SafeArray26
