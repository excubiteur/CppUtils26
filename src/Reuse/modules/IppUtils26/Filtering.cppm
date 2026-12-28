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

#include <ipp/ippcv.h>
#include <ipp/ippi.h>
#include <boost/array.hpp>
#include <format>
#include <cstddef>
#include <string>
#include <expected>
#include <meta>
#include <ipp/ippdefs.h>

export module IppUtils26:Filtering;

export import MetaUtils26;
export import ImageUtils26;
import :IppError;
import :Reflect;

export namespace IppUtils26 {

// Scratch memory. IPP only reports the required size at runtime, so the array
// has a compile time capacity which is checked against it by state().
template <ImageUtils26::IsWidth auto width, ImageUtils26::IsHeight auto height,
          std::size_t BytesPerPixel = 16>
class DistanceTransformBuffer {
 public:
  static constexpr std::size_t capacity =
      std::size_t{width.value} * height.value * BytesPerPixel;

  std::expected<void, std::string> state() const {
    int required{};
    return checkStatus(ippiTrueDistanceTransformGetBufferSize_8u32f_C1R(
                           IppiSize{width.value, height.value}, &required))
        .and_then([&](auto&&) -> std::expected<void, std::string> {
          if (static_cast<std::size_t>(required) <= capacity) return {};
          return std::unexpected{std::format(
              "Scratch buffer too small: {} bytes needed, {} available",
              required, capacity)};
        });
  }

  Ipp8u* ptr() { return m_memory.data(); }

 private:
  boost::array<Ipp8u, capacity> m_memory;
};

// Euclidean distance from each non zero pixel to the closest zero pixel
template <ImageUtils26::Channels C, IppData InputDataType,
          IppData OutputDataType, auto Width, auto Height>
std::expected<IppResult, std::string> DistanceTransform(
    const ImageUtils26::ImageBufferAdaptor<InputDataType, C, Width, Height>& src,
    ImageUtils26::ImageBufferAdaptor<OutputDataType, C, Width, Height>& transform,
    DistanceTransformBuffer<Width, Height>& scratch) {
  static constexpr auto func = MetaUtils26::FindGlobalFunction(
      GetFunctionName<InputDataType, OutputDataType, C>(
          "TrueDistanceTransform"));
  static_assert(std::meta::is_function(func),
                "Input/Output format combo not found!");

  if (auto state = scratch.state(); !state)
    return std::unexpected{state.error()};

  return checkStatus([:func:](src.ptr(), src.step(), transform.ptr(),
                              transform.step(),
                              IppiSize{Width.value, Height.value},
                              scratch.ptr()));
}

// NPP writes the truncated transform directly. With IPP it is a conversion.
template <auto Width, auto Height>
std::expected<IppResult, std::string> Truncate(
    const ImageUtils26::ImageBufferAdaptor<Ipp32f, ImageUtils26::Channels::C1, Width, Height>&
        src,
    ImageUtils26::ImageBufferAdaptor<Ipp16u, ImageUtils26::Channels::C1, Width, Height>& dst) {
  return checkStatus(ippiConvert_32f16u_C1R(
      src.ptr(), src.step(), dst.ptr(), dst.step(),
      IppiSize{Width.value, Height.value}, ippRndZero));
}

}  // namespace IppUtils26
