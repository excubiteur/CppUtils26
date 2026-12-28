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

#include <string>
#include <cstddef>
#include <nppdefs.h>

export module NvUtils26:Reflect;

export import ImageUtils26;
import :DataType;

export namespace NvUtils26 {

template <NppData T>
constexpr const char* ComponentName = "";

template <>
constexpr const char* ComponentName<Npp8u> = "8u";
template <>
constexpr const char* ComponentName<Npp8s> = "8s";
template <>
constexpr const char* ComponentName<Npp16u> = "16u";
template <>
constexpr const char* ComponentName<Npp16s> = "16s";
template <>
constexpr const char* ComponentName<Npp32u> = "32u";
template <>
constexpr const char* ComponentName<Npp32s> = "32s";
template <>
constexpr const char* ComponentName<Npp64u> = "64u";
template <>
constexpr const char* ComponentName<Npp64s> = "64s";
template <>
constexpr const char* ComponentName<Npp16f> = "16f";
template <>
constexpr const char* ComponentName<Npp32f> = "32f";
template <>
constexpr const char* ComponentName<Npp64f> = "64f";

consteval const char* GetComponentName(ImageUtils26::Channels channels) {
  switch (channels) {
    case ImageUtils26::Channels::C1:
      return "C1";
    case ImageUtils26::Channels::C2:
      return "C2";
    case ImageUtils26::Channels::C3:
      return "C3";
    case ImageUtils26::Channels::C4:
      return "C4";
  }
}

template <NppData T, NppData U, ImageUtils26::Channels channels, std::size_t N>
consteval std::string GetFunctionName(const char (&OpName)[N]) {
  return std::string("nppi") + OpName + "_" + ComponentName<T> +
         ComponentName<U> + "_" + GetComponentName(channels) + "R_Ctx";
}

}  // namespace NvUtils26
