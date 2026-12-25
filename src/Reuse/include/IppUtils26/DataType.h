#pragma once

#include <ipp/ippbase.h>

#include <concepts>

namespace IppUtils26 {

template <typename T>
concept IppData = std::same_as<T, Ipp8u> || std::same_as<T, Ipp16u> ||
                  std::same_as<T, Ipp16s> || std::same_as<T, Ipp32f>;

}  // namespace IppUtils26
