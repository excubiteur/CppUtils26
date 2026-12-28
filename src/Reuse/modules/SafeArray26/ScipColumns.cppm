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
#include <stdexcept>
#include <string>
#include <vector>
#include <cstddef>

export module SafeArray26.Scip;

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
    for (auto*& var : m_vars) (void)SCIPreleaseVar(m_scip, &var);
    (void)SCIPfree(&m_scip);
  }
  ScipColumns(const ScipColumns&) = delete;
  ScipColumns& operator=(const ScipColumns&) = delete;

  std::size_t addColumns(std::size_t n) override {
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
    check(SCIPchgVarObj(m_scip, m_vars.at(column), value));
  }

  [[nodiscard]] SCIP* scip() noexcept { return m_scip; }
  [[nodiscard]] SCIP_VAR* var(std::size_t column) { return m_vars.at(column); }

 private:
  static void check(SCIP_RETCODE code) {
    if (code != SCIP_OKAY) throw std::runtime_error("SCIP call failed");
  }

  SCIP* m_scip = nullptr;
  std::vector<SCIP_VAR*> m_vars;  // handles; the values live in SCIP
};

}  // namespace SafeArray26
