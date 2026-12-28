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

#include <boost/mp11.hpp>
#include <boost/mp11/algorithm.hpp>
#include <boost/mp11/integral.hpp>
#include <string_view>
#include <utility>
#include <concepts>
#include <cstddef>

export module MetaUtils26:TypeList;

import :FixedString;

// Make boost::mp11 code sequential and left to right
// rather than nested and right to left. Plus some conveniences



// Not exported: invisible to importers.
namespace MetaUtils26 {

namespace Private
{

template <typename... Ts>
struct TypeListBase;

template <>
struct TypeListBase<>{};

template <typename T, typename... Ts>
struct TypeListBase<T, Ts...>
{
  using First = boost::mp11::mp_front<boost::mp11::mp_list<T, Ts...>>;

  using Last = boost::mp11::mp_back<boost::mp11::mp_list<T, Ts...>>;
};

}

}  // namespace MetaUtils26

export namespace MetaUtils26 {

template <typename... Ts>
class TypeList : public Private::TypeListBase<Ts...> {
  template <auto Lambda>
  struct CallableReturnType {
    template <typename T>
    using fn = decltype(Lambda(std::declval<T>()));
  };

 public:
  using type = boost::mp11::mp_list<Ts...>;

  template <template <typename> class P>
  using AllOf = boost::mp11::mp_all_of<type, P>;

  template <auto P>
  using AllOfUsingPredicateReturningMetaBool =
      boost::mp11::mp_all_of_q<type, CallableReturnType<P>>;

  template <template <typename> class P>
  using AnyOf = boost::mp11::mp_any_of<type, P>;

  template <auto P>
  using AnyOfUsingPredicateReturningMetaBool =
      boost::mp11::mp_any_of_q<type, CallableReturnType<P>>;

  template <template <typename> class F>
  using Transform =
      boost::mp11::mp_rename<boost::mp11::mp_transform<F, type>, TypeList>;

  using Join = boost::mp11::mp_rename<boost::mp11::mp_flatten<type, TypeList<>>,
                                      TypeList>;

  template <template <typename> class F>
  using TransformMany = Transform<F>::Join;

  // Use a lambda instead of a mp11 "metafunction"
  template <auto F>
  using TransformToCallableReturnType = boost::mp11::mp_rename<
      boost::mp11::mp_transform_q<CallableReturnType<F>, type>, TypeList>;

  template <auto F>
  using TransformManyToCallableReturnType =
      TransformToCallableReturnType<F>::Join;

  template <template <typename> class P>
  using Filter =
      boost::mp11::mp_rename<boost::mp11::mp_filter<P, type>, TypeList>;

  template <auto P>
  using FilterWithCallableReturningMetaBool = boost::mp11::mp_rename<
      boost::mp11::mp_filter_q<CallableReturnType<P>, type>, TypeList>;

  template <typename F>
  static void DoForEach(F&& f) {
    boost::mp11::mp_for_each<type>(std::forward<F>(f));
  }

  template <typename F>
  static void DoForEachWithIndex(F&& f) {
    using namespace boost::mp11;
    mp_for_each<mp_iota_c<mp_size<type>::value>>([&f](auto i) {
      using T = mp_at_c<type, decltype(i)::value>;
      f(i, mp_identity<T>{});
    });
  }

  template <typename L>
  using Append =
      boost::mp11::mp_rename<boost::mp11::mp_append<type, L>, TypeList>;

  template <template <typename...> class L>
  using CopyParamsTo = boost::mp11::mp_rename<type, L>;

  using Unique = boost::mp11::mp_rename<boost::mp11::mp_unique<type>, TypeList>;

  template <auto Index>
  using GetItem = boost::mp11::mp_at_c<type, Index>;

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

// boost::mp11::mp_list is only for types
// Lift values into types to work with values in mp_list

template <std::convertible_to<bool> auto B>
using MetaBool = boost::mp11::mp_bool<B>;
using MetaTrue = boost::mp11::mp_true;
using MetaFalse = boost::mp11::mp_false;

template <typename... Ts>
struct GetValuesFromTypes {
  template <typename T>
  constexpr static T cast[]{static_cast<T>(Ts::value)...};
};

template <auto V>
struct MetaValue {
  static constexpr auto value = V;
};

template <FixedString Value>
struct MetaString {
  static constexpr auto value = std::string_view(Value);
};

// Return these in your predicates for FilterWithCallableReturningMetaBool,
// AllOfUsingPredicateReturningMetaBool, AnyOfUsingPredicateReturningMetaBool
inline constexpr auto True = MetaTrue{};
inline constexpr auto False = MetaFalse{};

}  // namespace MetaUtils26
