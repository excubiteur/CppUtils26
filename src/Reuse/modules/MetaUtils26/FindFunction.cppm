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

#include <meta>
#include <string_view>

export module MetaUtils26:FindFunction;

export namespace MetaUtils26 {

consteval std::meta::info FindGlobalFunction(std::string_view name) {
  int i = 0;
  for (auto member :
       std::meta::members_of(^^::, std::meta::access_context::current())) {
    if (std::meta::is_function(member) &&
        std::meta::display_string_of(member).contains(name)) {
      return member;
    }
  }

  return {};
}
}  // namespace MetaUtils26
