#pragma once

#include <ImageUtils26/TypedValues.h>
#include <IppUtils26/DataType.h>

#include <string>

namespace IppUtils26 {

template <IppData T>
constexpr const char* ComponentName = "";

template <>
constexpr const char* ComponentName<Ipp8u> = "8u";
template <>
constexpr const char* ComponentName<Ipp16u> = "16u";
template <>
constexpr const char* ComponentName<Ipp16s> = "16s";
template <>
constexpr const char* ComponentName<Ipp32f> = "32f";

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

template <IppData T, IppData U, ImageUtils26::Channels channels, std::size_t N>
consteval std::string GetFunctionName(const char (&OpName)[N]) {
  return std::string("ippi") + OpName + "_" + ComponentName<T> +
         ComponentName<U> + "_" + GetComponentName(channels) + "R";
}

}  // namespace IppUtils26
