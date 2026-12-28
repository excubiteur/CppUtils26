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

// Calls an ippcv function by name
// A module of its own, not a partition, so that the only functions in its
// global module fragment are the ones being searched.
module;

#include <ipp/ippcv.h>

export module IppUtils26.Ippcv;

import std;

// Not exported, but reachable from the template below
namespace IppUtils26::IppcvPrivate {

consteval std::vector<std::meta::info> collect(std::string_view prefix) {
  std::vector<std::meta::info> found;
  for (auto member : std::meta::members_of(
           ^^::, std::meta::access_context::current()))
    if (std::meta::is_function(member) &&
        std::meta::has_identifier(member) &&
        std::meta::identifier_of(member).starts_with(prefix))
      found.push_back(member);
  return found;
}

// Built here, where the header's declarations are visible. An importer
// instantiating the template below cannot see them.
inline constexpr auto functions =
    std::define_static_array(collect("ippiTrueDistanceTransform_"));

consteval std::meta::info find(std::string_view name) {
  for (auto function : functions)
    if (std::meta::identifier_of(function) == name) return function;
  return {};
}

}  // namespace IppUtils26::IppcvPrivate

export namespace IppUtils26 {

// Name is a string from std::define_static_string
template <const char* Name>
IppStatus callIppcv(auto... args) {
  static constexpr auto func = IppcvPrivate::find(Name);
  static_assert(std::meta::is_function(func), "Function not found!");
  return [:func:](args...);
}

}  // namespace IppUtils26
