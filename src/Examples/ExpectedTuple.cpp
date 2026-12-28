// Say you need to init a, b, c, d and e.
// If any of them fail, you want to return early.
// If they are created by functions returning std::expected,
// just tack on transform_error so they all have the same error type.
// Then use ExpectedTuple.
//
// This is the applicative functor associated with std::expected,
// expressed in its monoidal form.
//
// For a fixed error type E, let T(A) = std::expected<A, E>.
// Append implements the lax monoidal product map:
//
//     phi : T(A) x T(B) -> T(A x B)
//
// Append adds one factor at a time and keeps the tuple flat.
// Evaluation is left to right. The first error is propagated,
// and the remaining computations are not evaluated.

#include <string>
#include <utility>
#include <expected>

import MetaUtils26;

std::expected<int, std::string> init_a() { return 10; }

std::expected<double, std::string> init_b() { return 20.5; }

std::expected<std::string, std::string> init_c() { return "hello"; }

std::expected<bool, std::string> init_d() { return true; }

std::expected<char, std::string> init_e() { return 'X'; }

int main() {
  using namespace MetaUtils26;

  int a;
  double b;
  std::string c;
  bool d;
  char e;

  // result is std<expected<std::tuple<...>, std::string>
  auto result =
      ExpectedTuple(init_a).Append(init_b).Append(init_c).Append(init_d).Append(
          init_e);

  if (result) {
    std::tie(a, b, c, d, e) = std::move(result).value();
  }
}