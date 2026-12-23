// https://dev.ampl.com/ampl/books/ampl/examples/prod.mod.html

#include <SafeArray26/Abstract.h>
#include <SafeArray26/Initialize.h>

using namespace SafeArray26;

using P = AbstractIndexBaseSet<"P">;

using a = AbstractSafeArray<"a", double, P>;
using c = AbstractSafeArray<"c", double, P>;
using u = AbstractSafeArray<"d", double, P>;

void model(const auto& data) {
  const auto& a_arr = data.template get<a>();
  const auto& c_arr = data.template get<c>();
  const auto& u_arr = data.template get<u>();
}

int main() {
  auto data = Data<>{}.init<P, a, c, u>(
      {{"bands", 200, 25, 6000}, {"coils", 140, 30, 4000}});

  model(data);
}