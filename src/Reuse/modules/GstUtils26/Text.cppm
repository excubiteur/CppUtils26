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

export module GstUtils26:Text;

import std;
export import MetaUtils26;

export namespace GstUtils26 {

// Strongly typed strings - descriptor fields cannot be swapped by accident
template <std::size_t N>
struct Text {
  MetaUtils26::FixedString<N> text;

  constexpr Text(const char (&str)[N]) : text(str) {}

  constexpr operator const char*() const noexcept { return text.data; }
};

template <std::size_t N>
struct LongName : Text<N> {
  using Text<N>::Text;
};
template <std::size_t N>
struct Classification : Text<N> {
  using Text<N>::Text;
};
template <std::size_t N>
struct Description : Text<N> {
  using Text<N>::Text;
};
template <std::size_t N>
struct Author : Text<N> {
  using Text<N>::Text;
};
template <std::size_t N>
struct Nick : Text<N> {
  using Text<N>::Text;
};
template <std::size_t N>
struct Blurb : Text<N> {
  using Text<N>::Text;
};
template <std::size_t N>
struct PluginVersion : Text<N> {
  using Text<N>::Text;
};
template <std::size_t N>
struct PackageName : Text<N> {
  using Text<N>::Text;
};
template <std::size_t N>
struct Origin : Text<N> {
  using Text<N>::Text;
};
template <std::size_t N>
struct SourceModule : Text<N> {
  using Text<N>::Text;
};
template <std::size_t N>
struct ReleaseDate : Text<N> {
  using Text<N>::Text;
};
template <std::size_t N>
LongName(const char (&)[N]) -> LongName<N>;
template <std::size_t N>
Classification(const char (&)[N]) -> Classification<N>;
template <std::size_t N>
Description(const char (&)[N]) -> Description<N>;
template <std::size_t N>
Author(const char (&)[N]) -> Author<N>;
template <std::size_t N>
Nick(const char (&)[N]) -> Nick<N>;
template <std::size_t N>
Blurb(const char (&)[N]) -> Blurb<N>;
template <std::size_t N>
PluginVersion(const char (&)[N]) -> PluginVersion<N>;
template <std::size_t N>
PackageName(const char (&)[N]) -> PackageName<N>;
template <std::size_t N>
Origin(const char (&)[N]) -> Origin<N>;
template <std::size_t N>
SourceModule(const char (&)[N]) -> SourceModule<N>;
template <std::size_t N>
ReleaseDate(const char (&)[N]) -> ReleaseDate<N>;

}  // namespace GstUtils26
