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

#include <MetaUtils26/FixedString.h>
#include <MetaUtils26/GetterSetter.h>

#include <concepts>

namespace MetaUtils26 {

template <FixedString name>
struct PropName {};

template <FixedString name, FixedString description>
struct PropInfo {
  using Name = PropName<name>;
  static constexpr auto Description = description;
};

template <FixedString name>
struct Prop {
  using type = Prop<name>;
};

}  // namespace MetaUtils26