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

export module MetaUtils26:TemplateTraits;

import std;

export namespace MetaUtils26 {

// True if type is a specialization of the class template primary.
// Unlike boost::mp11::mp_similar, this also works with non-type arguments.
consteval bool Specializes(std::meta::info type, std::meta::info primary) {
  type = std::meta::dealias(type);
  return std::meta::has_template_arguments(type) &&
         std::meta::template_of(type) == primary;
}

}  // namespace MetaUtils26
