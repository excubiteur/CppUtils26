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

#include <cstddef>

#include "GstUtils26/Plugin.h"
#include "MetaUtils26/FixedString.h"
namespace GstUtils26 {

template <typename T, std::size_t N1, std::size_t N2>
struct PropDesc {
  MetaUtils26::FixedString<N1> nick;
  MetaUtils26::FixedString<N2> blurb;
  T defaultValue;
};

template <typename T, std::size_t N1, std::size_t N2>
PropDesc(const char (&)[N1], const char (&)[N2], T) -> PropDesc<T, N1, N2>;

template <typename T, std::size_t N1, std::size_t N2>
struct NumericPropDesc : PropDesc<T, N1, N2> {
  T min;
  T max;
};

template <typename T, std::size_t N1, std::size_t N2>
NumericPropDesc(const char (&)[N1], const char (&)[N2], T, T, T)
    -> NumericPropDesc<T, N1, N2>;

}  // namespace GstUtils26