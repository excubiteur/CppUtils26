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
#include <MetaUtils26/GetterSetter.h>
#include <MetaUtils26/TypeList.h>
#include "MetaUtils26/MiscTraits.h"

#include <algorithm>
#include <array>
#include <meta>
#include <string_view>
#include <type_traits>
#include <vector>

namespace MetaUtils26 {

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
static constexpr auto GetterSetter = GetterSetterTag<name, PropertyInfo>{};

template <FixedString name, auto PropertyInfo = NullPropertyInfo{}>
static constexpr auto Getter = GetterTag<name, PropertyInfo>{};

template <FixedString name>
static constexpr auto Setter = SetterTag<name>{};

template <FixedString name, auto PropertyInfo = NullPropertyInfo{}>
static constexpr auto SetterOnly = SetterOnlyTag<name, PropertyInfo>{};

template <auto DataMember, auto Annotation>
  requires std::is_member_object_pointer_v<decltype(DataMember)>
struct PointerToAnnotatedDataMember {
  static constexpr auto value = DataMember;
  static constexpr auto annotation = Annotation;
};

template <typename T>
consteval auto ExtractPointersToAnnotatedDataMembersImpl() {
  using namespace std::meta;

  // Obtain all non-static data members.
  static constexpr auto members = std::define_static_array(
      std::meta::nonstatic_data_members_of(^^T, access_context::unchecked()));

  // Count all annotations.
  constexpr std::size_t count = []() consteval {
    std::size_t n = 0;

    template for (constexpr auto member : members) { n += annotations_of(member).size(); }

    return n;
  }();

  // Generate template arguments.
  static constexpr auto args = []() consteval {
    std::array<info, count> result{};
    std::size_t i = 0;

    template for (constexpr auto member : members) {
      template for (constexpr auto annotation : define_static_array(annotations_of(member))) {
        constexpr auto pointer = &[:member:];

        result[i++] = substitute(^^PointerToAnnotatedDataMember,
                                 {
                                     reflect_constant(pointer), constant_of(annotation)});
      }
    }

    return result;
  }();

  constexpr auto result = substitute(^^MetaUtils26::TypeList, args);

  return typename[:result:]{};
}

template <typename T>
using ExtractPointersToAnnotatedDataMembers =
    decltype(ExtractPointersToAnnotatedDataMembersImpl<T>());

template <typename T>
concept IsPointerToAnnotatedDataMember = requires {
  T::value;
  T::annotation;
  typename PointerToAnnotatedDataMember<T::value, T::annotation>;
  { PointerToAnnotatedDataMember<T::value, T::annotation>{} } -> std::same_as<T>;
};

template <IsPointerToAnnotatedDataMember T>
using MemberPointerValue = MetaUtils26::MetaValue<T::value>;

template <IsPointerToAnnotatedDataMember T>
auto GetPropValue(const auto* obj) {
  return obj->*T::value;
}

template <IsPointerToAnnotatedDataMember T, typename U>
void SetPropValue(auto* obj, U&& value) {
  obj->*T::value = std::forward<U>(value);
}

template <typename T>
using PredPointerToAnnotatedDataMember = boost::mp11::mp_bool<IsPointerToAnnotatedDataMember<T>>;

template <typename T>
concept IsListOfPointerToAnnotatedDataMember = requires {
  typename T::template AllOf<PredPointerToAnnotatedDataMember>;
  requires T::template AllOf<PredPointerToAnnotatedDataMember>::value;
};

template <IsListOfPointerToAnnotatedDataMember PropList>
auto GetPropValue(const auto* p, size_t i) {
  return PropList::WithRuntimeIndex(
      i, [&]<typename PropTypeInfo>(PropTypeInfo) { return GetPropValue<PropTypeInfo>(p); });
}

template <IsListOfPointerToAnnotatedDataMember PropList, typename T>
void SetPropValue(auto* p, size_t i, T&& val) {
  PropList::WithRuntimeIndex(i, [&]<typename PropTypeInfo>(PropTypeInfo) {
    SetPropValue<PropTypeInfo>(p, std::forward<T>(val));
  });
}

template <IsPointerToAnnotatedDataMember T>
using PropertyDataType =
    MetaUtils26::DataMemberType<std::decay_t<decltype(MemberPointerValue<T>::value)>>;

template <IsPointerToAnnotatedDataMember T>
static constexpr auto PropertyName = static_cast<const char*>(decltype(T::annotation)::type::Name);

template <IsPointerToAnnotatedDataMember T>
static constexpr auto PropertyInfo = decltype(T::annotation)::propertyInfo;

template <IsPointerToAnnotatedDataMember T>
static constexpr auto IsGettable = decltype(T::annotation)::gettable;

template <IsPointerToAnnotatedDataMember T>
static constexpr auto IsSettable = decltype(T::annotation)::settable;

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

template <typename T>
using Properties = typename[:Private::ReflectProperties<T>():];

}  // namespace MetaUtils26