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

#include <boost/callable_traits.hpp>
#include <boost/pfr.hpp>

namespace MetaUtils26 {

template <typename T>
concept IsFunctionPointer =
    requires { typename boost::callable_traits::return_type_t<T>; };

template <IsFunctionPointer T>
using GetReturnType = boost::callable_traits::return_type_t<T>;

template <IsFunctionPointer T>
static constexpr auto GetArgCount =
    boost::callable_traits::args<T>::tuple_size_v;

template <IsFunctionPointer T, size_t I>
using GetArgType = boost::callable_traits::args<T>::template tuple_element_t<I>;

namespace StructReflect {

template <typename T>
static constexpr auto Size = boost::pfr::tuple_size_v<T>;

template <typename T, size_t I>
using GetNenberType = boost::pfr::tuple_element_t<I, T>;

template <typename T, size_t I>
static constexpr auto GetMemberName = boost::pfr::get_name<I, T>;

}  // namespace StructReflect
}  // namespace MetaUtils26