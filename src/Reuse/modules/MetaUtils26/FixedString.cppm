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

#include <cstddef>
#include <string_view>

export module MetaUtils26:FixedString;

export namespace MetaUtils26 {

template <std::size_t N>
struct FixedString {
  char data[N];

  constexpr FixedString(const char (&str)[N]) {
    for (std::size_t i = 0; i < N; ++i) data[i] = str[i];
  }

  constexpr operator std::string_view() const noexcept { return {data, N - 1}; }

  constexpr operator const char*() const noexcept { return data; }
};

}  // namespace MetaUtils26
