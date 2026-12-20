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
#include <MetaUtils26/TypeList.h>
#include "MetaUtils26/MiscTraits.h"

#include <meta>
#include <string_view>
#include <type_traits>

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
using MemberObjectPointer = MetaUtils26::MetaValue<T::value>;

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
    MetaUtils26::DataMemberType<std::decay_t<decltype(MemberObjectPointer<T>::value)>>;

template <IsPointerToAnnotatedDataMember T>
static constexpr auto PropertyName = static_cast<const char*>(decltype(T::annotation)::type::Name);

template <IsPointerToAnnotatedDataMember T>
static constexpr auto PropertyInfo = decltype(T::annotation)::propertyInfo;

template <IsPointerToAnnotatedDataMember T>
static constexpr auto IsGettable = decltype(T::annotation)::gettable;

template <IsPointerToAnnotatedDataMember T>
static constexpr auto IsSettable = decltype(T::annotation)::settable;

}  // namespace MetaUtils26