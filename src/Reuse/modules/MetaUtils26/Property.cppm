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

#include <algorithm>
#include <meta>
#include <string_view>
#include <vector>
#include <ranges>

export module MetaUtils26:Property;

import :FixedString;
import :GetterSetter;
import :TypeList;

export namespace MetaUtils26 {

template <FixedString name>
struct Property {
  static constexpr auto Name = name;
};

struct NullPropertyInfo {};

template <FixedString name, auto PropertyInfo = NullPropertyInfo{}>
struct TagBase {
  using type = Property<name>;
  static constexpr auto propertyInfo = PropertyInfo;
};

// Data members only
template <FixedString name, auto PropertyInfo = NullPropertyInfo{}>
struct GetterSetterTag : TagBase<name, PropertyInfo> {
  static constexpr bool gettable = true;
  static constexpr bool settable = true;
};

// Data members and getters
template <FixedString name, auto PropertyInfo = NullPropertyInfo{}>
struct GetterTag : TagBase<name, PropertyInfo> {
  static constexpr bool gettable = true;
  static constexpr bool settable = false;
};

// Setters (paired with getter which holds the PropertyInfd)
template <FixedString name>
struct SetterTag {
  using type = Property<name>;
  static constexpr bool gettable = false;
  static constexpr bool settable = true;
};

template <FixedString name, auto PropertyInfo = NullPropertyInfo{}>
struct SetterOnlyTag : TagBase<name, PropertyInfo> {
  static constexpr bool gettable = false;
  static constexpr bool settable = true;
};

template <FixedString name, auto PropertyInfo = NullPropertyInfo{}>
inline constexpr auto GetterSetter = GetterSetterTag<name, PropertyInfo>{};

template <FixedString name, auto PropertyInfo = NullPropertyInfo{}>
inline constexpr auto Getter = GetterTag<name, PropertyInfo>{};

template <FixedString name>
inline constexpr auto Setter = SetterTag<name>{};

template <FixedString name, auto PropertyInfo = NullPropertyInfo{}>
inline constexpr auto SetterOnly = SetterOnlyTag<name, PropertyInfo>{};

// ------------------------------------------------------------
// Properties: annotated data members and member functions,
// with getters and setters paired by name
// ------------------------------------------------------------

template <FixedString name, auto Info, typename DefT>
struct PropertyEntry {
  static constexpr const char* Name = name.data;
  static constexpr auto info = Info;
  using Def = DefT;
};

}  // namespace MetaUtils26

// Not exported: invisible to importers.
namespace MetaUtils26 {

namespace Private {

template <auto Tag>
inline constexpr const char* tagName =
    std::define_static_string(std::string_view(decltype(Tag)::type::Name));
template <auto Tag>
inline constexpr bool tagGettable = decltype(Tag)::gettable;
template <auto Tag>
inline constexpr bool tagSettable = decltype(Tag)::settable;
template <std::meta::info Member>
inline constexpr auto pointerTo = &[:Member:];
template <auto Tag>
inline constexpr auto nameOf = decltype(Tag)::type::Name;
template <auto Tag>
inline constexpr auto infoOf = decltype(Tag)::propertyInfo;

consteval bool isPropertyTag(std::meta::info type) {
  using namespace std::meta;
  if (!has_template_arguments(type)) return false;
  const info t = template_of(type);
  return t == ^^GetterSetterTag || t == ^^GetterTag || t == ^^SetterTag ||
         t == ^^SetterOnlyTag;
}

struct Accessor {
  std::meta::info member, tag;
  std::string_view name;
  bool gets, sets;
};

template <typename T>
consteval std::meta::info ReflectProperties() {
  using namespace std::meta;

  std::vector<Accessor> found;
  for (info member : members_of(^^T, access_context::unchecked())) {
    const bool data = is_nonstatic_data_member(member);
    const bool method = is_function(member) && !is_static_member(member);
    if (!data && !method) continue;

    for (info annotation : annotations_of(member)) {
      if (!isPropertyTag(remove_cvref(type_of(annotation)))) continue;
      const info tag = constant_of(annotation);
      found.push_back(
          {member, tag,
           std::string_view(extract<const char*>(substitute(^^tagName, {tag}))),
           extract<bool>(substitute(^^tagGettable, {tag})),
           extract<bool>(substitute(^^tagSettable, {tag}))});
    }
  }

  std::vector<info> entries;
  std::vector<std::string_view> done;
  for (const Accessor& first : found) {
    if (std::ranges::contains(done, first.name)) continue;
    done.push_back(first.name);

    info getter = reflect_constant(NullGetter{});
    info setter = reflect_constant(NullSetter{});
    info primary{};
    bool hasGetter = false, hasSetter = false;

    for (const Accessor& a : found) {
      if (a.name != first.name) continue;
      const info pointer = constant_of(
          substitute(^^pointerTo, {reflect_constant(a.member)}));
      const bool data = is_nonstatic_data_member(a.member);

      // A data member can serve both roles, a function only one.
      const bool asGetter = a.gets;
      const bool asSetter = a.sets && (data || !a.gets);

      if (asGetter) {
        if (hasGetter) throw "two getters share a property name";
        getter = pointer;
        hasGetter = true;
        primary = a.tag;
      }
      if (asSetter) {
        if (hasSetter) throw "two setters share a property name";
        setter = pointer;
        hasSetter = true;
      }
    }

    if (primary == info{}) {
      // No getter: only SetterOnly carries the information we need.
      if (template_of(remove_cvref(type_of(first.tag))) != ^^SetterOnlyTag)
        throw "a Setter has no matching Getter; use SetterOnly";
      primary = first.tag;
    }

    const info def = substitute(^^PropDef, {getter, setter});
    entries.push_back(substitute(
        ^^PropertyEntry, {constant_of(substitute(^^nameOf, {primary})),
                          constant_of(substitute(^^infoOf, {primary})), def}));
  }

  return substitute(^^TypeList, entries);
}

}  // namespace Private

}  // namespace MetaUtils26

export namespace MetaUtils26 {

template <typename T>
using Properties = typename[:Private::ReflectProperties<T>():];

}  // namespace MetaUtils26
