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

#include <gst/gst.h>

#include <glib-object.h>

export module GstUtils26:EnumType;

import std;

// Not exported: invisible to importers.
namespace GstUtils26 {

namespace Private {

consteval const char* gtypeName(std::meta::info type) {
  std::string name = "GstUtils26-";
  for (char c : std::meta::display_string_of(type)) {
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '_';
    name += ok ? c : '-';
  }
  return std::define_static_string(name);
}

consteval const char* nickName(std::meta::info enumerator) {
  std::string name(std::meta::identifier_of(enumerator));
  for (char& c : name)
    if (c == '_') c = '-';
  return std::define_static_string(name);
}

}  // namespace Private

}  // namespace GstUtils26

export namespace GstUtils26 {

// Annotate an enum with [[= flagsEnum]] to make its properties GFlags
struct FlagsTag {};
inline constexpr FlagsTag flagsEnum{};

template <typename E>
concept FlagsEnum =
    std::is_enum_v<E> &&
    !std::meta::annotations_of_with_type(^^E, ^^FlagsTag).empty();

template <FlagsEnum E>
constexpr E operator|(E a, E b) {
  return static_cast<E>(std::to_underlying(a) | std::to_underlying(b));
}

template <FlagsEnum E>
constexpr E operator&(E a, E b) {
  return static_cast<E>(std::to_underlying(a) & std::to_underlying(b));
}

// True if every bit of 'flag' is set in 'value'
template <FlagsEnum E>
constexpr bool hasFlag(E value, E flag) {
  return (value & flag) == flag;
}

template <typename E>
  requires std::is_enum_v<E>
consteval E firstEnumerator() {
  return std::meta::extract<E>(std::meta::enumerators_of(^^E)[0]);
}

// Register a C++ enum as a GEnum, once, from its reflection
template <typename E>
  requires std::is_enum_v<E>
GType enumType() {
  static const GType type = [] {
    static std::vector<GEnumValue> values;
    template for (constexpr auto e : std::define_static_array(
                      std::meta::enumerators_of(^^E))) {
      static constexpr const char* name = std::define_static_string(
          std::meta::identifier_of(e));
      static constexpr const char* nick = Private::nickName(e);
      values.push_back({static_cast<gint>([:e:]), name, nick});
    }
    values.push_back({0, nullptr, nullptr});
    static constexpr const char* typeName = Private::gtypeName(^^E);
    return g_enum_register_static(typeName, values.data());
  }();
  return type;
}

// Register a C++ enum as GFlags, once, from its reflection
template <FlagsEnum E>
GType flagsType() {
  static const GType type = [] {
    static std::vector<GFlagsValue> values;
    template for (constexpr auto e : std::define_static_array(
                      std::meta::enumerators_of(^^E))) {
      static constexpr const char* name = std::define_static_string(
          std::meta::identifier_of(e));
      static constexpr const char* nick = Private::nickName(e);
      values.push_back({static_cast<guint>([:e:]), name, nick});
    }
    values.push_back({0, nullptr, nullptr});
    static constexpr const char* typeName = Private::gtypeName(^^E);
    return g_flags_register_static(typeName, values.data());
  }();
  return type;
}

}  // namespace GstUtils26
