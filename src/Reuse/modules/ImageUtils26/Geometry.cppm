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

export module ImageUtils26:Geometry;

import std;
import :TypedValues;

export namespace ImageUtils26 {

// Exclusive far edges
struct Right { std::uint32_t value; auto operator<=>(const Right&) const = default; };
struct Bottom { std::uint32_t value; auto operator<=>(const Bottom&) const = default; };
struct PixelAlignment { std::uint32_t value; };
inline constexpr PixelAlignment EvenPixels{2};

struct Region {
  Left left{};
  Top top{};
  Width width{};
  Height height{};
};

// Sub-pixel coordinates, as detectors report them
struct BoxLeft { float value; };
struct BoxTop { float value; };
struct BoxWidth { float value; };
struct BoxHeight { float value; };
struct Box { BoxLeft left; BoxTop top; BoxWidth width; BoxHeight height; };

constexpr Right operator+(Left l, Width w) { return {l.value + w.value}; }
constexpr Bottom operator+(Top t, Height h) { return {t.value + h.value}; }
constexpr Width operator-(Right r, Left l) { return {static_cast<std::uint16_t>(r.value - l.value)}; }
constexpr Height operator-(Bottom b, Top t) { return {static_cast<std::uint16_t>(b.value - t.value)}; }

template <typename Edge>
constexpr Edge alignUp(Edge e, PixelAlignment a) { return {(e.value + a.value - 1) / a.value * a.value}; }
template <typename Edge>
constexpr Edge alignDown(Edge e, PixelAlignment a) { return {e.value / a.value * a.value}; }

// An exact ratio, so no floating point truncation
struct Scale {
  std::uint64_t to, from;
  constexpr auto operator<=>(const Scale& o) const { return to * o.from <=> o.to * from; }
};
constexpr Scale scaleBetween(Width from, Width to) { return {to.value, from.value}; }
constexpr Scale scaleBetween(Height from, Height to) { return {to.value, from.value}; }
constexpr Width operator*(Width w, Scale s) { return {static_cast<std::uint16_t>(w.value * s.to / s.from)}; }
constexpr Height operator*(Height h, Scale s) { return {static_cast<std::uint16_t>(h.value * s.to / s.from)}; }

template <typename T>
concept BoxQuantity = std::same_as<T, BoxLeft> || std::same_as<T, BoxTop> ||
                      std::same_as<T, BoxWidth> || std::same_as<T, BoxHeight>;
template <BoxQuantity T>
constexpr T operator/(T v, Scale s) {
  return {static_cast<float>(static_cast<double>(v.value) * s.from / s.to)};
}
constexpr BoxLeft operator+(BoxLeft b, Left l) { return {b.value + static_cast<float>(l.value)}; }
constexpr BoxTop operator+(BoxTop b, Top t) { return {b.value + static_cast<float>(t.value)}; }

// Detection in the resized crop -> coordinates in the source frame
constexpr Box toSource(const Box& b, Scale s, const Region& crop) {
  return {b.left / s + crop.left, b.top / s + crop.top, b.width / s, b.height / s};
}

// Clip to the frame, then snap inward
inline std::optional<Region> clip(const Box& b, Size frame, PixelAlignment a = EvenPixels) {
  if (!std::isfinite(b.left.value + b.top.value + b.width.value + b.height.value))
    return std::nullopt;
  const Right maxX = Left{} + frame.width;
  const Bottom maxY = Top{} + frame.height;
  auto within = [](float v, auto max) {
    return std::clamp(v, 0.f, static_cast<float>(max.value));
  };
  auto first = [&]<typename Edge>(float v, auto max) {
    return alignUp(Edge{static_cast<std::uint32_t>(std::ceil(within(v, max)))}, a);
  };
  auto last = [&]<typename Edge>(float v, auto max) {
    return alignDown(Edge{static_cast<std::uint32_t>(std::floor(within(v, max)))}, a);
  };
  const Left left = first.template operator()<Left>(b.left.value, maxX);
  const Top top = first.template operator()<Top>(b.top.value, maxY);
  const Right right = last.template operator()<Right>(b.left.value + b.width.value, maxX);
  const Bottom bottom = last.template operator()<Bottom>(b.top.value + b.height.value, maxY);
  if (right.value <= left.value || bottom.value <= top.value) return std::nullopt;
  return Region{left, top, right - left, bottom - top};
}

struct Fit { Size size; Scale scale; };
constexpr std::optional<Fit> fitKeepAspect(Size from, Size into) {
  if (from.width == Width{} || from.height == Height{}) return std::nullopt;
  const Scale s = std::min(scaleBetween(from.width, into.width),
                           scaleBetween(from.height, into.height));
  const Size out{from.width * s, from.height * s};
  if (out.width == Width{} || out.height == Height{}) return std::nullopt;
  return Fit{out, s};
}

// Pixel addressing
struct Row { std::uint16_t value; auto operator<=>(const Row&) const = default;
             constexpr Row& operator++() { ++value; return *this; } };
struct Column { std::uint16_t value; auto operator<=>(const Column&) const = default;
                constexpr Column& operator++() { ++value; return *this; } };
struct ByteOffset { std::size_t value; };
constexpr bool operator<(Row r, Height h) { return r.value < h.value; }
constexpr bool operator<(Column c, Width w) { return c.value < w.value; }
constexpr ByteOffset operator*(Row r, StrideInBytes s) { return {std::size_t{r.value} * s.value}; }
constexpr ByteOffset operator*(Column c, PixelSizeInBytes p) { return {std::size_t{c.value} * p.value}; }
constexpr ByteOffset operator+(ByteOffset a, ByteOffset b) { return {a.value + b.value}; }
template <typename T>
constexpr T* operator+(T* p, ByteOffset o) requires(sizeof(T) == 1) { return p + o.value; }

struct PitchedRgba { const std::uint8_t* data; Size size; StrideInBytes stride; };
struct PackedBgr { std::uint8_t* data; Size size; StrideInBytes stride; };

struct Rgba8 { std::uint8_t r, g, b, a; };
struct Bgr8 { std::uint8_t b, g, r; };
inline constexpr auto RgbaPixel = SizeOfPixelChannel<std::uint8_t> * Channels::C4;
inline constexpr auto BgrPixel = SizeOfPixelChannel<std::uint8_t> * Channels::C3;

// Returns false rather than reading or writing out of bounds
inline bool rgbaToBgr(const PitchedRgba& src, const PackedBgr& dst) {
  if (dst.size.width > src.size.width || dst.size.height > src.size.height) return false;
  for (Row y{}; y < dst.size.height; ++y)
    for (Column x{}; x < dst.size.width; ++x) {
      const std::uint8_t* in = src.data + (y * src.stride + x * RgbaPixel);
      std::uint8_t* out = dst.data + (y * dst.stride + x * BgrPixel);
      const auto rgba = *reinterpret_cast<const Rgba8*>(in);
      *reinterpret_cast<Bgr8*>(out) = {rgba.b, rgba.g, rgba.r};
    }
  return true;
}

}  // namespace ImageUtils26
