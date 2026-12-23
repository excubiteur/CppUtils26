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

#include <meta>

namespace MetaUtils26 {

// boost::mp11::mp_similar only works on templates with only type arguments
// C++ 26 reflection works around this
template <typename T, typename U>
static constexpr auto InstancesOfSameTemplate =
    std::meta::has_template_arguments(^^T) &&
    std::meta::has_template_arguments(^^U) &&
    std::meta::template_of(^^T) == std::meta::template_of(^^U);

}  // namespace MetaUtils26
