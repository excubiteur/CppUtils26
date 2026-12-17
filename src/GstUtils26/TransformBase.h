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
#include <MetaUtils26/Property.h>

namespace GstUtils26 {

using MetaUtils26::Getter;
using MetaUtils26::GetterSetter;
using MetaUtils26::Setter;
using MetaUtils26::SetterOnly;

template <MetaUtils26::FixedString name>
class TransformBase {
 public:
  static constexpr auto Name = name;
};

}  // namespace GstUtils26