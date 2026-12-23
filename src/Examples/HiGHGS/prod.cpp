// https://dev.ampl.com/ampl/books/ampl/examples/prod.mod.html

#include <SafeArray26/Abstract.h>
#include <SafeArray26/Initialize.h>

namespace Model {
using namespace SafeArray26;

using P = AbstractIndexBaseSet<"P">;

using a = AbstractSafeArray<"a", double, P>;
using c = AbstractSafeArray<"c", double, P>;
using u = AbstractSafeArray<"d", double, P>;
}  // namespace Model

void model(const auto& data) {
  const auto& P = data.template get<Model::P>();

  const auto& a = data.template get<Model::a>();
  const auto& c = data.template get<Model::c>();
  const auto& u = data.template get<Model::u>();

  auto index = P.begin();
  assert(a[*index] == 200);
  ++index;
  assert(a[*index] == 140);
  ++index;
  assert(index == P.end());

  static_assert(!requires { a[1]; });
}

int main() {
  using namespace Model;

  auto data = Data<>{}.init<P, a, c, u>(
      {{"bands", 200, 25, 6000}, {"coils", 140, 30, 4000}});

  model(data);
}