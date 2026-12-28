// Say you need to init a, b, and c.
// If any of them fail, you want to return early.
// If they are created by functions returning std::optional,
// then use OptionalTuple.
//
// This is the applicative functor associated with std::optional,
// expressed in its monoidal form, with deferred evaluation.
//
// Let T(A) = std::optional<A>.
// Append implements the lax monoidal product map:
//
//     phi : T(A) x T(B) -> T(A x B)
//
// Append adds one factor at a time and keeps the tuple flat.
// Evaluation is left to right. At the first empty result,
// the remaining computations are not evaluated.

#include <string>
#include <utility>
#include <optional>

import MetaUtils26;

std::optional<int> init_a() { return 10; }

std::optional<double> init_b() { return 20.5; }

std::optional<std::string> init_c() { return std::nullopt; }

int main() {
  using namespace MetaUtils26;

  int a;
  double b;
  std::string c;

  // result is std<optional<std::tuple<...>>
  auto result = OptionalTuple(init_a).Append(init_b).Append(init_c);

  if (result) {
    std::tie(a, b, c) = std::move(result).value();
  }
}