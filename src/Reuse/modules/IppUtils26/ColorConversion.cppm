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

#include <ipp/ippcore.h>

export module IppUtils26:ColorConversion;

import std;
export import ImageUtils26;
import IppUtils26.Ippi;
import :Reflect;

// Not exported: invisible to importers.
namespace IppUtils26 {

// ippiSwapChannels_<type>_C<n>C<m>R: one data type, two channel counts
template <typename T, ImageUtils26::Channels From, ImageUtils26::Channels To>
consteval const char* SwapChannelsName() {
  return std::define_static_string(
      std::string("ippiSwapChannels_") + ComponentName<T> + "_" +
      GetComponentName(From) + GetComponentName(To) + "R");
}

}  // namespace IppUtils26

export namespace IppUtils26 {

// Source channel to take for each destination channel
enum class SourceChannel : int { R, G, B, A };

inline std::expected<void, std::string> rgbaToBgr(
    const ImageUtils26::PitchedRgba& src, const ImageUtils26::PitchedBgr& dst) {
  if (dst.width() > src.width() || dst.height() > src.height())
    return std::unexpected{"rgbaToBgr: destination exceeds the source"};

  const int order[]{std::to_underlying(SourceChannel::B),
                    std::to_underlying(SourceChannel::G),
                    std::to_underlying(SourceChannel::R)};
  const auto status =
      callIppi<SwapChannelsName<Ipp8u, ImageUtils26::Channels::C4,
                                ImageUtils26::Channels::C3>()>(
          src.ptr(), static_cast<int>(src.strideInBytes().value), dst.ptr(),
               static_cast<int>(dst.strideInBytes().value),
               IppiSize{dst.width().value, dst.height().value}, order);
  if (status != ippStsNoErr)
    return std::unexpected{std::string{ippGetStatusString(status)}};
  return {};
}

}  // namespace IppUtils26
