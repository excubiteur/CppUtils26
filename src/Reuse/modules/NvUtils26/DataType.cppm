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

#include <nppdefs.h>
#include <concepts>

export module NvUtils26:DataType;

export namespace NvUtils26 {

template <typename T>
concept NppData = std::same_as<T, Npp8u> || std::same_as<T, Npp8s> ||
                  std::same_as<T, Npp16u> || std::same_as<T, Npp16s> ||
                  std::same_as<T, Npp32u> || std::same_as<T, Npp32s> ||
                  std::same_as<T, Npp64u> || std::same_as<T, Npp64s> ||
                  std::same_as<T, Npp16f> || std::same_as<T, Npp32f> ||
                  std::same_as<T, Npp64f>;

}
