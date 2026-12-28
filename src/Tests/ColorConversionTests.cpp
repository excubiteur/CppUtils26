// Compares the platform's implementation with the portable loop
import std;
import ImageUtils26;
#ifdef __aarch64__
import ArmUtils26;
namespace Platform = ArmUtils26;
#else
import IppUtils26;
namespace Platform = IppUtils26;
#endif

using namespace ImageUtils26;

int main() {
  std::mt19937 random{1};
  // Widths around the vector length, with padded source rows
  for (std::uint16_t w : {1, 15, 16, 17, 31, 33, 640, 641}) {
    const Size size{Width{w}, Height{5}};
    const StrideInBytes in{(size.width * RgbaPixel).value + 12u};
    const StrideInBytes out{(size.width * BgrPixel).value + 5u};
    std::vector<std::uint8_t> src((in * size.height).value);
    for (auto& byte : src) byte = static_cast<std::uint8_t>(random());
    std::vector<std::uint8_t> expected((out * size.height).value, 7);
    auto actual = expected;
    for (Row y{}; y < size.height; ++y) {
      for (Column x{}; x < size.width; ++x) {
        const auto* p = src.data() + y * in + x * RgbaPixel;
        auto* q = expected.data() + y * out + x * BgrPixel;
        q[0] = p[2];
        q[1] = p[1];
        q[2] = p[0];
      }
    }
    const PitchedRgba rgba{src, Channels::C4, size.width, size.height, in};
    if (!Platform::rgbaToBgr(
            rgba, {actual, Channels::C3, size.width, size.height, out}) ||
        actual != expected) {
      std::println("colour conversion: FAIL at width {}", w);
      return 1;
    }
  }
  std::println("colour conversion: PASS");
}
