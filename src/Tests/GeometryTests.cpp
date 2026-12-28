#undef NDEBUG
#include <cassert>

import std;
import ImageUtils26;

using namespace ImageUtils26;

// Evaluated at compile time
static_assert(fitKeepAspect({Width{1920}, Height{1080}},
                            {Width{640}, Height{480}})
                  ->size.height == Height{360});
static_assert(!fitKeepAspect({Width{2}, Height{2000}},
                             {Width{640}, Height{480}}));
static_assert(Left{2} + Width{4} == Right{6});

int main() {
  const Size frame{Width{1920}, Height{1080}};
  auto box = [](float l, float t, float w, float h) {
    return Box{BoxLeft{l}, BoxTop{t}, BoxWidth{w}, BoxHeight{h}};
  };

  const auto odd = clip(box(1, 1, 1919, 1079), frame);
  assert(odd && odd->left == Left{2} && odd->width == Width{1918});
  const auto negative = clip(box(-10, -10, 50, 50), frame);
  assert(negative && negative->left == Left{0} && negative->width == Width{40});
  assert(!clip(box(2000, 0, 50, 50), frame));
  assert(!clip(box(0, 0, 1, 50), frame));
  assert(!clip(box(std::numeric_limits<float>::quiet_NaN(), 0, 5, 5), frame));

  const auto fit = fitKeepAspect(frame, {Width{640}, Height{480}});
  const Box source = toSource(box(64, 36, 64, 36), fit->scale,
                              {Left{100}, Top{200}, frame.width, frame.height});
  assert(source.left.value == 292 && source.top.value == 308);
  std::println("geometry: PASS");
}
