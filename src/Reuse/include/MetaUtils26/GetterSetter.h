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

#include <MetaUtils26/MiscTraits.h>

#include <concepts>
#include <functional>
#include <type_traits>
#include <utility>

namespace MetaUtils26 {

template <typename T>
concept MemberObjectPointer = std::is_member_object_pointer_v<T>;

template <typename T>
concept MemberFunctionPointer = std::is_member_function_pointer_v<T>;

template <typename T>
concept MemberPointer = MemberObjectPointer<T> || MemberFunctionPointer<T>;

struct NullGetter {};
struct NullSetter {};

template <auto Getter, auto Setter>
class PropDef {
 private:
  static constexpr auto getter = Getter;
  static constexpr auto setter = Setter;

 public:
  static constexpr bool readable = !std::same_as<decltype(Getter), NullGetter>;

  static constexpr bool writable = !std::same_as<decltype(Setter), NullSetter>;

  static_assert(!readable || MemberPointer<decltype(Getter)>);

  static_assert(!writable || MemberPointer<decltype(Setter)>);

  using type = std::decay_t<
      typename std::conditional<readable, return_type<decltype(Getter)>,
                                return_type<decltype(Setter)>>::type>;

  template <typename Self>
    requires MemberObjectPointer<decltype(Getter)>
  static constexpr decltype(auto) get(Self&& self) {
    return std::forward<Self>(self).*getter;
  }

  template <typename Self>
    requires MemberFunctionPointer<decltype(Getter)> &&
             std::invocable<decltype(Getter), Self>
  static constexpr decltype(auto) get(Self&& self) {
    return std::invoke(getter, std::forward<Self>(self));
  }

  template <typename Self, typename Value>
    requires MemberObjectPointer<decltype(Setter)> &&
             requires(Self&& self, Value&& value) {
               std::forward<Self>(self).*setter = std::forward<Value>(value);
             }
  static constexpr void set(Self&& self, Value&& value) {
    std::forward<Self>(self).*setter = std::forward<Value>(value);
  }

  template <typename Self, typename Value>
    requires MemberFunctionPointer<decltype(Setter)> &&
             std::invocable<decltype(Setter), Self, Value>
  static constexpr decltype(auto) set(Self&& self, Value&& value) {
    return std::invoke(setter, std::forward<Self>(self),
                       std::forward<Value>(value));
  }
};

}  // namespace MetaUtils26
