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

export module ImageUtils26:TypedValues;

import std;
export import MetaUtils26;

export namespace ImageUtils26 {

// Strongly Typed Values - always clear what a number or value is
// Parameters channels, width and height can be either compile time or runtime

template <typename T>
struct DataElementSize {  // For 2 dimensional data that are not pixels
  static constexpr auto value = sizeof(T);
};

template <typename T>
struct PixelChannelSize {
  static constexpr auto value = sizeof(T);
};

template <typename T>
inline constexpr auto SizeOfDataElement = DataElementSize<T>{};

template <typename T>
inline constexpr auto SizeOfPixelChannel = PixelChannelSize<T>{};

struct Width {
  std::uint16_t value;
  auto operator<=>(const Width&) const = default;
};

struct Height {
  std::uint16_t value;
  auto operator<=>(const Height&) const = default;
};

// Offsets of a region from the top left corner, in pixels
struct Left {
  std::uint32_t value;
  auto operator<=>(const Left&) const = default;
};

struct Top {
  std::uint32_t value;
  auto operator<=>(const Top&) const = default;
};

struct Size {
  Width width;
  Height height;
};

enum class Channels { C1, C2, C3, C4 };

struct PixelSizeInBytes {
  std::uint16_t value;

  constexpr auto operator<=>(const PixelSizeInBytes&) const = default;
};

struct StrideInBytes {
  std::uint32_t value;

  constexpr auto operator<=>(const StrideInBytes&) const = default;
};

struct BufferSizeInBytes {
  std::size_t value;

  constexpr auto operator<=>(const BufferSizeInBytes&) const = default;
};

////////////////////////////////////////////////////
// For template parameters when parameter is runtime
struct RuntimeChannels {};
struct RuntimeWidth {};
struct RuntimeHeight {};
struct RuntimeStrideInBytes {};
struct RuntimeBufferSizeInBytes {};

/////////////////////////////////////////////////////////////////
// Strongly Typed Values - compile time only versions
// To pass as arguments to template functions

template <std::uint16_t Value>
struct ConstExprWidth {
  static constexpr auto value = Value;
  auto operator<=>(const ConstExprWidth&) const = default;
};

template <std::uint16_t Value>
struct ConstExprHeight {
  static constexpr auto value = Value;
  auto operator<=>(const ConstExprHeight&) const = default;
};

template <std::size_t Value>
struct ConstExprStrideInBytes {
  static constexpr auto value = Value;
  auto operator<=>(const ConstExprStrideInBytes&) const = default;
};

template <Channels Value>
struct ConstExprChannels {
  static constexpr auto value = Value;
};

template <typename T>
struct ConstExprDataType {
  using type = T;
};

template <typename T>
struct ConstExprPixelChannelType {
  using type = T;
};

/////////////////////////////////////////////////////////////////
// Strongly Typed Values - concepts

template <typename T>
concept IsFixedWidth =
    MetaUtils26::Specializes(^^T, ^^ConstExprWidth);

template <typename T>
concept IsWidth = IsFixedWidth<T> || std::same_as<Width, T>;

template <typename T>
concept IsFixedHeight =
    MetaUtils26::Specializes(^^T, ^^ConstExprHeight);

template <typename T>
concept IsHeight = IsFixedHeight<T> || std::same_as<Height, T>;

template <typename T>
concept IsFixedStrideInBytes =
    MetaUtils26::Specializes(^^T, ^^ConstExprStrideInBytes);

template <typename T>
concept IsStrideInBytes =
    IsFixedStrideInBytes<T> || std::same_as<StrideInBytes, T>;

template <typename T>
concept IsFixedChannels =
    MetaUtils26::Specializes(^^T, ^^ConstExprChannels);

template <typename T>
concept IsChannels = IsFixedChannels<T> || std::same_as<Channels, T>;

/////////////////////////////////////////////////////////////////
// Strongly Typed Values - for convenience in client code

}  // namespace ImageUtils26

// Not exported: invisible to importers.
namespace ImageUtils26 {

namespace TypedValuesPrivate {

template <std::size_t V>
constexpr auto GetStrideInBytesValue(ConstExprStrideInBytes<V>) {
  return V;
}

constexpr auto GetStrideInBytesValue(const StrideInBytes& stride) {
  return stride.value;
}

constexpr auto GetStrideInBytesValue(std::convertible_to<std::size_t> auto v) {
  return static_cast<std::size_t>(v);
}

template <std::uint16_t V>
constexpr auto GetWidthValue(ConstExprWidth<V>) {
  return V;
}

constexpr auto GetWidthValue(const Width& width) { return width.value; }

constexpr auto GetWidthValue(std::convertible_to<std::uint16_t> auto v) {
  return static_cast<std::uint16_t>(v);
}

template <std::uint16_t V>
constexpr auto GetHeightValue(ConstExprHeight<V>) {
  return V;
}

constexpr auto GetHeightValue(const Height& height) { return height.value; }

constexpr auto GetHeightValue(std::convertible_to<std::uint16_t> auto v) {
  return static_cast<std::uint16_t>(v);
}

}  // namespace TypedValuesPrivate

}  // namespace ImageUtils26

export namespace ImageUtils26 {

template <auto V>
  requires(std::convertible_to<decltype(V), std::uint16_t> ||
           IsWidth<decltype(V)>)
inline constexpr auto FixedWidth =
    ConstExprWidth<TypedValuesPrivate::GetWidthValue(V)>{};

template <auto V>
  requires(std::convertible_to<decltype(V), std::uint16_t> ||
           IsHeight<decltype(V)>)
inline constexpr auto FixedHeight =
    ConstExprHeight<TypedValuesPrivate::GetHeightValue(V)>{};

template <auto V>
  requires(std::convertible_to<decltype(V), std::size_t> ||
           IsStrideInBytes<decltype(V)>)
inline constexpr auto FixedStrideInBytes =
    ConstExprStrideInBytes<TypedValuesPrivate::GetStrideInBytesValue(V)>{};

template <Channels V>
inline constexpr auto FixedChannels = ConstExprChannels<V>{};

template <typename T>
inline constexpr auto FixedDataType = ConstExprDataType<T>{};

template <typename T>
inline constexpr auto FixedPixelChannelType = ConstExprPixelChannelType<T>{};

// Concepts

template <typename T>
concept IsGeneralWidth = IsWidth<T> || std::same_as<T, RuntimeWidth>;

template <typename T>
concept IsGeneralHeight = IsHeight<T> || std::same_as<T, RuntimeHeight>;

template <typename T>
concept IsGeneralChannels = IsChannels<T> || std::same_as<T, RuntimeChannels>;

template <typename T>
concept IsGeneralStrideInBytes =
    IsStrideInBytes<T> || std::same_as<T, RuntimeStrideInBytes>;

template <auto W1, auto W2>
concept SameWidth =
    std::same_as<decltype(W1), RuntimeWidth> ||
    std::same_as<decltype(W2), RuntimeWidth> || W1.value == W2.value;

////////////////////////////////////////////////////
// Type checked arithmetic

template <IsGeneralWidth W>
constexpr auto operator*(const W& width, const PixelSizeInBytes& pixel) {
  if constexpr (IsWidth<W>)
    return StrideInBytes{static_cast<std::uint32_t>(width.value * pixel.value)};
  else
    return RuntimeStrideInBytes{};
}

template <IsGeneralWidth W>
constexpr auto operator*(const PixelSizeInBytes& pixel, const W& width) {
  return width * pixel;
}

template <IsGeneralWidth W, typename T>
constexpr auto operator*(const W& width, const DataElementSize<T>&) {
  if constexpr (IsWidth<W>)
    return StrideInBytes{static_cast<std::uint32_t>(width.value * sizeof(T))};
  else
    return RuntimeStrideInBytes{};
}

template <IsGeneralWidth W, typename T>
constexpr auto operator*(const DataElementSize<T>& data, const W& width) {
  return width * data;
}

template <IsGeneralStrideInBytes S>
constexpr auto operator*(const S& stride, std::integral auto n) {
  if constexpr (IsStrideInBytes<S>)
    return StrideInBytes{static_cast<std::uint32_t>(stride.value * n)};
  else
    return RuntimeStrideInBytes{};
}

template <IsGeneralStrideInBytes S>
constexpr auto operator*(std::integral auto n, const S& stride) {
  return stride * n;
}

template <typename T>
constexpr PixelSizeInBytes operator*(const PixelChannelSize<T>&,
                                     Channels channels) {
  switch (channels) {
    case Channels::C1:
      return PixelSizeInBytes{sizeof(T)};
    case Channels::C2:
      return PixelSizeInBytes{static_cast<std::uint16_t>(sizeof(T) * 2)};
    case Channels::C3:
      return PixelSizeInBytes{static_cast<std::uint16_t>(sizeof(T) * 3)};
    case Channels::C4:
      return PixelSizeInBytes{static_cast<std::uint16_t>(sizeof(T) * 4)};
  };
  std::unreachable();
}

template <typename T>
constexpr PixelSizeInBytes operator*(
    Channels channels, const PixelChannelSize<T>& pixelChannelSize) {
  return pixelChannelSize * channels;
}

template <IsGeneralStrideInBytes S, IsGeneralHeight H>
constexpr BufferSizeInBytes operator*(const S& stride, const H& height) {
  return BufferSizeInBytes{
      static_cast<std::size_t>(stride.value * height.value)};
}

template <IsGeneralStrideInBytes S, IsGeneralHeight H>
constexpr BufferSizeInBytes operator*(const H& height, const S& stride) {
  return stride * height;
}

}  // namespace ImageUtils26
