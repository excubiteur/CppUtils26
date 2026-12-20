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

#include <boost/mp11.hpp>
#include <boost/mp11/algorithm.hpp>
#include <string_view>

#include "MetaUtils26/FixedString.h"

namespace MetaUtils26 {

template <typename... Ts>
struct TypeList {
  using type = boost::mp11::mp_list<Ts...>;

  template <template <typename> class P>
  using AllOf = boost::mp11::mp_all_of<type, P>;

  template <template <typename> class F>
  using Transform =
      boost::mp11::mp_rename<boost::mp11::mp_transform<F, type>, TypeList>;

  using Join = boost::mp11::mp_rename<boost::mp11::mp_flatten<type, TypeList<>>,
                                      TypeList>;

  template <template <typename> class F>
  using TransformMany = Transform<F>::Join;

  template <typename F>
  using Filter =
      boost::mp11::mp_rename<boost::mp11::mp_filter<F::template fn, type>,
                             TypeList>;

  template <typename L>
  using Append =
      boost::mp11::mp_rename<boost::mp11::mp_append<type, L>, TypeList>;

  template <template <typename...> class L>
  using CopyParamsTo = boost::mp11::mp_rename<type, L>;

  using Unique = boost::mp11::mp_rename<boost::mp11::mp_unique<type>, TypeList>;

  template <auto Index>
  using GetItem = boost::mp11::mp_at_c<type, Index>;

  using First = boost::mp11::mp_front<type>;

  using Last = boost::mp11::mp_back<type>;

  using Size = boost::mp11::mp_size<type>;

  constexpr static auto size = Size::value;

  using Empty = boost::mp11::mp_empty<type>;

  constexpr static auto empty = Empty::value;

  template <class F>
  static auto WithRuntimeIndex(std::size_t i, F&& f) {
    return boost::mp11::mp_with_index<sizeof...(Ts)>(
        i, [&f](auto I) { return f(GetItem<I>{}); });
  }
};

template <typename T>
using AsTypeList = boost::mp11::mp_rename<T, TypeList>;

template <typename... Ts>
struct GetValuesFromTypes {
  template <typename T>
  constexpr static T cast[]{static_cast<T>(Ts::value)...};
};

template <auto Lambda>
struct Callable {
  template <typename T>
  using GetReturnType = decltype(Lambda(std::declval<T>()));
};

template <auto V>
struct MetaValue {
  static constexpr auto value = V;
};

template <FixedString Value>
struct MetaString {
  static constexpr auto value = std::string_view(Value);
};

}  // namespace MetaUtils26
