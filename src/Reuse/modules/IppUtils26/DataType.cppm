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

#include <ipp/ippdefs.h>
#include <concepts>

export module IppUtils26:DataType;

export namespace IppUtils26 {

template <typename T>
concept IppData = std::same_as<T, Ipp8u> || std::same_as<T, Ipp16u> ||
                  std::same_as<T, Ipp16s> || std::same_as<T, Ipp32f>;

}  // namespace IppUtils26
