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

#include <concepts>
#include <functional>
#include <meta>
#include <type_traits>
#include <utility>

export module MetaUtils26:GetterSetter;

import :MiscTraits;

export namespace MetaUtils26 {

template <typename T>
concept IsMemberObjectPointer = std::is_member_object_pointer_v<T>;

template <typename T>
concept IsMemberFunctionPointer = std::is_member_function_pointer_v<T>;

template <typename T>
concept IsMemberPointer = IsMemberObjectPointer<T> || IsMemberFunctionPointer<T>;

struct NullGetter {};
struct NullSetter {};

template <typename P>
inline constexpr std::meta::info reflectedMemberType =
    ^^typename MemberPointerTraits<P>::member_type;

// The value type a property holds: the member's type, a getter's return type,
// or a setter's sole parameter type.
consteval std::meta::info PropertyValueType(std::meta::info pointerType,
                                            bool isGetter) {
  using namespace std::meta;
  const info memberType = extract<info>(
      substitute(^^reflectedMemberType, {pointerType}));
  if (!is_function_type(memberType)) return remove_cvref(memberType);
  if (isGetter) return remove_cvref(return_type_of(memberType));
  return remove_cvref(parameters_of(memberType)[0]);
}

template <auto Getter, auto Setter>
class PropDef {
 private:
  static constexpr auto getter = Getter;
  static constexpr auto setter = Setter;

 public:
  static constexpr bool readable = !std::same_as<decltype(Getter), NullGetter>;

  static constexpr bool writable = !std::same_as<decltype(Setter), NullSetter>;

  static_assert(!readable || IsMemberPointer<decltype(Getter)>);

  static_assert(!writable || IsMemberPointer<decltype(Setter)>);

  static_assert(readable || writable);

  using type = typename[:PropertyValueType(
      readable ? ^^decltype(Getter) : ^^decltype(Setter), readable):];

  template <typename Self>
    requires IsMemberObjectPointer<decltype(Getter)>
  static constexpr decltype(auto) get(Self&& self) {
    return std::forward<Self>(self).*getter;
  }

  template <typename Self>
    requires IsMemberFunctionPointer<decltype(Getter)> &&
             std::invocable<decltype(Getter), Self>
  static constexpr decltype(auto) get(Self&& self) {
    return std::invoke(getter, std::forward<Self>(self));
  }

  template <typename Self, typename Value>
    requires IsMemberObjectPointer<decltype(Setter)> &&
             requires(Self&& self, Value&& value) {
               std::forward<Self>(self).*setter = std::forward<Value>(value);
             }
  static constexpr void set(Self&& self, Value&& value) {
    std::forward<Self>(self).*setter = std::forward<Value>(value);
  }

  template <typename Self, typename Value>
    requires IsMemberFunctionPointer<decltype(Setter)> &&
             std::invocable<decltype(Setter), Self, Value>
  static constexpr decltype(auto) set(Self&& self, Value&& value) {
    return std::invoke(setter, std::forward<Self>(self),
                       std::forward<Value>(value));
  }
};

}  // namespace MetaUtils26
