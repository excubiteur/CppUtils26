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

#include <arm_neon.h>

export module ArmUtils26;

import std;
export import ImageUtils26;

// Not exported: invisible to importers.
namespace ArmUtils26 {

struct PixelCount {
  std::uint16_t value;
};
// Pixels in one 128 bit register of 8 bit channels
constexpr PixelCount Lanes{16};

constexpr bool fits(ImageUtils26::Column x, PixelCount n,
                    ImageUtils26::Width width) {
  return x.value + n.value <= width.value;
}
constexpr ImageUtils26::Column operator+(ImageUtils26::Column x, PixelCount n) {
  return {static_cast<std::uint16_t>(x.value + n.value)};
}

}  // namespace ArmUtils26

export namespace ArmUtils26 {

inline std::expected<void, std::string> rgbaToBgr(
    const ImageUtils26::PitchedRgba& src, const ImageUtils26::PackedBgr& dst) {
  using namespace ImageUtils26;
  if (dst.size.width > src.size.width || dst.size.height > src.size.height)
    return std::unexpected{"rgbaToBgr: destination exceeds the source"};

  for (Row y{}; y < dst.size.height; ++y) {
    const std::uint8_t* in = src.data + y * src.stride;
    std::uint8_t* out = dst.data + y * dst.stride;
    Column x{};
    for (; fits(x, Lanes, dst.size.width); x = x + Lanes) {
      // De-interleaves into one register each of R, G, B and A
      const uint8x16x4_t rgba = vld4q_u8(in + x * RgbaPixel);
      const uint8x16x3_t bgr{{rgba.val[2], rgba.val[1], rgba.val[0]}};
      vst3q_u8(out + x * BgrPixel, bgr);
    }
    for (; x < dst.size.width; ++x) {
      const auto p = *reinterpret_cast<const Rgba8*>(in + x * RgbaPixel);
      *reinterpret_cast<Bgr8*>(out + x * BgrPixel) = {p.b, p.g, p.r};
    }
  }
  return {};
}

}  // namespace ArmUtils26
