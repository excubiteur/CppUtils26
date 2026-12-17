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

namespace MetaUtils26 {

template <typename T>
struct MemberPointerTraits;

template <typename C, typename T>
struct MemberPointerTraits<T C::*> {
  using member_type = T;
  using class_type = C;
};

template <typename T>
using DataMemberType = typename MemberPointerTraits<T>::member_type;

}  // namespace MetaUtils26