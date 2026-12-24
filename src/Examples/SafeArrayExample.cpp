/*
  IndexedLinearVar example
  ========================

  IndexedLinearVar models an indexed decision variable over one or more
  Abstract.h index sets. Subscript access creates a symbolic variable term;
  it does not immediately read or write a numeric value.

  Scalar multiplication changes the term coefficient, and addition builds a
  sparse linear expression. Assigning that expression to the IndexedLinearVar
  accumulates coefficients at the corresponding indexed positions in its
  zero-initialized dense storage.

  The example uses a one-dimensional Products set. The implementation also
  accepts multiple index sets, with C++23-and-later multi-argument subscript
  syntax such as x[i, j].
*/
#include <SafeArray26/Abstract.h>
#include <SafeArray26/LinearVar.h>

#include <cassert>
#include <concepts>
#include <iostream>

using namespace SafeArray26;

// A tiny concrete set for this example. Production models can use their own
// populated AbstractIndexBaseSet-derived types.
struct Products : AbstractIndexBaseSet<"Products"> {
  explicit Products(std::size_t count) { setCardinality(count); }
};

int main() {
  Products products{4};

  using Model = LinearModel<"ThisModel">;

  using ProductionPlan =
      IndexedLinearVar<Model, "production", double, Products>;
  ProductionPlan production{products};

  auto index_it = products.begin();
  const auto apple = *index_it;
  ++index_it;
  const auto pear = *index_it;
  ++index_it;
  const auto plum = *index_it;
  ++index_it;
  const auto lime = *index_it;

  // Symbolic references can be combined into linear expressions.
  auto expression = 2.0 * production[apple] + 3.5 * production[pear] +
                    (-1.0 * production[plum]) + production[lime];

  // Assignment writes the expression's coefficients into the indexed
  // variable's dense, zero-initialized coefficient storage.
  production = expression;

  static_assert(std::same_as<decltype(production)::coefficient_type, double>);
  assert(production.value(apple) == 2.0);
  assert(production.value(pear) == 3.5);
  assert(production.value(plum) == -1.0);
  assert(production.value(lime) == 1.0);

  std::cout << "Production coefficients:\n";
  for (const auto coefficient : production.coefficients())
    std::cout << "  " << coefficient << '\n';
}
