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

export module GstUtils26:Caps;

import std;
export import MetaUtils26;

export namespace GstUtils26 {

enum class MemoryFeature { SystemMemory, NVMM };

// Enumerator names are the GStreamer format names
enum class VideoFormat { I420, NV12, RGBA, BGRA, RGBx, BGRx, RGB, BGR, GRAY8 };

}  // namespace GstUtils26

// Not exported: invisible to importers.
namespace GstUtils26 {

namespace Private {

template <typename E>
consteval std::string_view enumeratorName(E value) {
  for (auto e : std::meta::enumerators_of(^^E))
    if (std::meta::extract<E>(e) == value) return std::meta::identifier_of(e);
  throw "not an enumerator";
}

consteval std::string rawVideoText(MemoryFeature memory,
                                   std::initializer_list<VideoFormat> formats) {
  std::string caps = "video/x-raw";
  if (memory != MemoryFeature::SystemMemory)
    caps += std::string("(memory:") + std::string(enumeratorName(memory)) + ")";
  caps += ", format=(string){ ";
  std::string_view separator = "";
  for (VideoFormat format : formats) {
    caps += separator;
    caps += enumeratorName(format);
    separator = ", ";
  }
  caps +=
      " }, width=(int)[ 1, 2147483647 ], height=(int)[ 1, 2147483647 ], "
      "framerate=(fraction)[ 0/1, 2147483647/1 ]";
  return caps;
}

}  // namespace Private

}  // namespace GstUtils26

export namespace GstUtils26 {

// Raw video in any size and frame rate, as pad template caps
template <MemoryFeature memory, VideoFormat... formats>
  requires(sizeof...(formats) > 0)
inline constexpr auto RawVideoCaps = [] {
  static constexpr std::size_t size =
      Private::rawVideoText(memory, {formats...}).size();
  char text[size + 1]{};
  std::ranges::copy(Private::rawVideoText(memory, {formats...}), text);
  return MetaUtils26::FixedString{text};
}();

}  // namespace GstUtils26
