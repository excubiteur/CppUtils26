/*
Work in progress

SafeArray26 – A Type-Safe Optimization Modeling API

Overview

SafeArray26 is a C++ optimization modeling library inspired by AMPL. Its goal is
to provide a modern, expressive, and strongly typed modeling API for
mathematical optimization, with HiGHGS and SCIP as the intended solver backends.

The central idea is to bring the clarity and mathematical expressiveness of
algebraic modeling languages such as AMPL into C++, while taking advantage of
C++'s compile-time type system, templates, concepts, and ranges.

Rather than describing an optimization problem through strings, dynamically
named objects, or untyped indices, SafeArray26 represents the mathematical
structure of a model through C++ types.

Type safety is the most important design principle of SafeArray26.

We want to avoid indexing errors and inconsistencies
between variables, parameters, and index sets being detected only when a
model is interpreted or executed.

SafeArray26 moves as many of these checks as possible to compile time.

Index sets have distinct C++ types. Arrays are associated with specific
index-set types, and their indexing operators accept only indices belonging to
those sets.

For example:

    using Products = AbstractIndexBaseSet<"Products">;

    using Demand = AbstractSafeArray<"Demand", double, Products>;
    using Price  = AbstractSafeArray<"Price", double, Products>;

An index belonging to Products can be used to access either array. An integer or
an index belonging to another index set cannot.

This eliminates an entire category of indexing errors before the program
executes.

The same principle extends to multidimensional arrays and decision variables.

Typed Index Sets and Subsets

Index sets are first-class modeling objects. They define the domains over which
parameters, variables, and constraints are indexed.

SafeArray26 distinguishes between base index sets and subsets. Subsets retain
their relationship to a superset and support membership operations.

Each index carries information about its originating index set. Consequently,
runtime checks can also detect indices belonging to a different instance of the
same index-set type.

This combines compile-time type checking with runtime validation of index
ownership.

Parameters and Data Initialization

Model parameters are represented by AbstractSafeArray.

An array is associated with one or more index sets and a value type. It supports
both typed indexing and standard C++ range operations.

The Data abstraction provides an AMPL-inspired initialization mechanism.

For example:

    using namespace SafeArray26;

    using P = AbstractIndexBaseSet<"P">;

    using a = AbstractSafeArray<"a", double, P>;
    using c = AbstractSafeArray<"c", double, P>;
    using u = AbstractSafeArray<"u", double, P>;

    auto data = Data<>{}.init<P, a, c, u>(
        {
            {"bands",  200, 25, 6000},
            {"coils",  140, 30, 4000}
        });

Each row defines an external identifier followed by the values of the associated
arrays.

The resulting Data object provides type-based access to index sets and arrays:

    const auto& P = data.get<P>();
    const auto& a = data.get<a>();
    const auto& c = data.get<c>();

External identifiers can also be resolved into typed indices.

The initialization API checks that arrays belong to the declared index set, that
array types are unique within an initialization block, and that each index-set
type identifies only one block in a Data object.

Data initialization is persistent: adding a block produces a new Data object
while preserving existing blocks.

C++ Ranges Integration

SafeArray26 embraces the C++ ranges library.

Index sets and parameter arrays expose standard range interfaces and can be used
with range-based algorithms and views.

The library also provides modeling-oriented range adaptors, including Transform
and Sum.

For example:

    auto sum1 = P | Sum([&](const auto& i) {
        return c[i];
    });

This expresses a summation over an index set without explicitly constructing an
intermediate transformed range.

The projection determines the value being accumulated, and the accumulation type
is deduced automatically.

This approach makes mathematical expressions concise while retaining ordinary
C++ type checking.

Decision Variables and Linear Expressions

IndexedLinearVar represents indexed decision-variable storage and symbolic
references to its entries.

A decision variable is associated with a coefficient type and one or more index
sets.

Individual variable entries are accessed using typed indices:

    x[i]
    x[i, j]

A variable reference represents a symbolic linear term rather than its numerical
solution value.

Linear terms support scalar multiplication and addition. Adding terms produces
linear expressions, which can subsequently be assigned to indexed variable
storage.

Expression assignment accumulates coefficients belonging to the corresponding
variable indices.

The implementation also verifies that an expression does not contain terms
belonging to a different decision-variable object.

This ownership check is important because two decision-variable objects may have
identical C++ types but represent different model entities.

The resulting representation provides a foundation for constructing linear
objectives and constraints without sacrificing type safety.

Solver Integration

The ultimate objective is to provide a common C++ modeling interface for HiGHGS
and SCIP.

The modeling layer should describe the mathematical problem independently of the
solver implementation.

Solver-specific components will translate the typed model representation into
the corresponding solver data structures.

This separation is intended to provide several benefits:

- The same mathematical model can target different solver backends.
- Solver-specific implementation details remain outside the modeling API.
- Model construction remains expressed in ordinary, strongly typed C++.
- Compile-time validation is independent of the selected solver.

Long-Term Vision

SafeArray26 aims to combine three ideas:

1. AMPL-inspired algebraic modeling: Mathematical models should be readable and
should closely resemble their mathematical formulation.

2. Modern C++: Templates, concepts, compile-time type information, and ranges
should be used to express modeling abstractions naturally.

3. Solver independence: The mathematical model should be separated from the
optimization engine, allowing different solver backends to be used.

The ambition is not simply to wrap an existing optimization solver. It is to
develop a type-safe modeling language embedded in C++, where the compiler
becomes an active participant in validating the mathematical structure of an
optimization model.

In particular, SafeArray26 seeks to make invalid index combinations,
incompatible model objects, and structurally inconsistent expressions difficult
or impossible to represent.

The result should be an optimization modeling experience that combines the
expressiveness of AMPL with the safety, flexibility, and performance potential
of modern C++.

We are going through the models in the AMPL book starting with
https://dev.ampl.com/ampl/books/ampl/examples/prod.mod.html

This is a WIP.

Watch this space

*/
#include <SafeArray26/Abstract.h>
#include <SafeArray26/HighsColumns.h>
#include <SafeArray26/Initialize.h>
#include <SafeArray26/LinearVar.h>

namespace Model {
using namespace SafeArray26;

using P = AbstractIndexBaseSet<"P">;

using a = AbstractSafeArray<"a", double, P>;
using c = AbstractSafeArray<"c", double, P>;
using u = AbstractSafeArray<"u", double, P>;

using prod = LinearModel<"prod">;
using X = IndexedLinearVar<prod, "X", double, P>;

}  // namespace Model

void model(auto& data) {
  using namespace SafeArray26;

  const auto& P = GetModelData<Model::P>(data);

  const auto& a = GetModelData<Model::a>(data);
  const auto& c = GetModelData<Model::c>(data);
  const auto& u = GetModelData<Model::u>(data);

  auto& X = data.template get<Model::X>();

  auto index = P.begin();
  assert(a[*index] == 200);
  ++index;
  assert(a[*index] == 140);
  ++index;
  assert(index == P.end());

  static_assert(!requires { a[1]; });

  auto sum1 = P | Sum([&](const auto& i) { return c[i]; });

  auto values = a | Transform([](double x) { return x * 2.0; });

  // maximize Total_Profit: sum {j in P} c[j] * X[j]
  auto first = P.begin();
  const auto bands = *first;
  const auto coils = *++first;
  X = c[bands] * X[bands] + c[coils] * X[coils];
  assert(X.value(bands) == 25);
  assert(X.value(coils) == 30);
}

int main() {
  using namespace Model;

  HighsColumns solver;
  auto data = Data<>{}
                  .init<P, a, c, u>(
                      {{"bands", 200, 25, 6000}, {"coils", 140, 30, 4000}})
                  .declare<X>(solver);

  model(data);
}