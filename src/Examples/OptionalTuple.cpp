// Say you need to init a, b, and c.
// If any of them fail, you want to return early.
// If they are created by functions returning std::optional,
// then use OptionalTuple.
// Not an applicative functor, but inspired by it.

#include <MetaUtils26/OptionalTuple.h>

#include <string>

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