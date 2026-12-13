#pragma once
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

#include <ImageUtils26/ImageTraits.h>
#include <ImageUtils26/TypedValues.h>

#include "NvUtils26/ImageTraits.h"

namespace ImageUtils26 {

namespace Abbreviated {

using W = Width;
using H = Height;

template<typename T>
static constexpr auto D = DataElementSize<T>{};

static constexpr auto C1 = Channels::C1;
static constexpr auto C2 = Channels::C2;
static constexpr auto C3 = Channels::C3;
static constexpr auto C4 = Channels::C4;

// For CTAD deduction guides
// Properties fixed at compile time
struct Fixed {
  template <std::uint16_t Value>
  static constexpr auto W = FixedWidth<Value>;

  template <std::uint16_t Value>
  static constexpr auto H = FixedHeight<Value>;
  
  template <auto V>
    requires(std::convertible_to<decltype(V), std::size_t> ||
           IsStrideInBytes<decltype(V)>)
  static constexpr auto S = FixedStrideInBytes<V>;

  template <typename T>
  static constexpr auto D = FixedDataType<T>;

  template <typename U>
  static constexpr auto T = FixedPixelChannelType<U>;

  static constexpr auto C1 = FixedChannels<Channels::C1>;
  static constexpr auto C2 = FixedChannels<Channels::C2>;
  static constexpr auto C3 = FixedChannels<Channels::C3>;
  static constexpr auto C4 = FixedChannels<Channels::C4>;
};

using ImageUtils26::SizeOfDataElement;
using ImageUtils26::SizeOfPixelChannel;

}  // namespace Abbreviated

}  // namespace ImageUtils26