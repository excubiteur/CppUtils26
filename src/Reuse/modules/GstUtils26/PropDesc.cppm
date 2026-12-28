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

export module GstUtils26:PropDesc;

import std;
import :EnumType;
export import MetaUtils26;

export namespace GstUtils26 {

template <typename T, std::size_t N1, std::size_t N2>
struct PropDesc {
  MetaUtils26::FixedString<N1> nick;
  MetaUtils26::FixedString<N2> blurb;
  T defaultValue;
  guint flags{};  // e.g. GST_PARAM_MUTABLE_READY
};

template <typename T, std::size_t N1, std::size_t N2>
PropDesc(const char (&)[N1], const char (&)[N2], T, guint = 0)
    -> PropDesc<T, N1, N2>;

// String properties: the default is stored as a FixedString so that the
// descriptor stays usable as a template argument.
template <std::size_t N1, std::size_t N2, std::size_t N3>
PropDesc(const char (&)[N1], const char (&)[N2], const char (&)[N3],
         guint = 0)
    -> PropDesc<MetaUtils26::FixedString<N3>, N1, N2>;

// Initialiser order: nick, blurb, min, max, default, flags
template <typename T, std::size_t N1, std::size_t N2>
struct NumericPropDesc {
  MetaUtils26::FixedString<N1> nick;
  MetaUtils26::FixedString<N2> blurb;
  T min;
  T max;
  T defaultValue;
  guint flags{};
};

template <typename T, std::size_t N1, std::size_t N2>
NumericPropDesc(const char (&)[N1], const char (&)[N2], T, T, T,
                guint = 0)
    -> NumericPropDesc<T, N1, N2>;

// Convert a descriptor's default to the property's type
template <typename T, typename D>
T defaultAs(const D& value) {
  if constexpr (std::is_same_v<T, std::string>)
    return std::string(static_cast<const char*>(value));
  else
    return static_cast<T>(value);
}

}  // namespace GstUtils26

// Not exported: invisible to importers.
namespace GstUtils26 {

namespace Private {
template <typename T, typename Make, typename Desc>
GParamSpec* numeric(Make make, const gchar* name, const gchar* nick,
                    const gchar* blurb, const Desc& desc, GParamFlags flags) {
  if constexpr (requires { desc.min; }) {
    return make(name, nick, blurb, desc.min, desc.max, desc.defaultValue,
                flags);
  } else {  // unannotated or plain PropDesc: full range of T
    T fallback{};
    if constexpr (requires { desc.defaultValue; })
      fallback = desc.defaultValue;
    return make(name, nick, blurb, std::numeric_limits<T>::lowest(),
                std::numeric_limits<T>::max(), fallback, flags);
  }
}
}  // namespace Private

}  // namespace GstUtils26

export namespace GstUtils26 {

template <typename T, auto desc>
GParamSpec* paramSpec(const gchar* name, GParamFlags flags) {
  using Private::numeric;
  const gchar* nick = name;
  const gchar* blurb = name;
  if constexpr (requires { desc.nick; }) {
    nick = desc.nick;
    blurb = desc.blurb;
  }

  if constexpr (std::is_same_v<T, bool>) {
    gboolean fallback = FALSE;
    if constexpr (requires { desc.defaultValue; }) fallback = desc.defaultValue;
    return g_param_spec_boolean(name, nick, blurb, fallback, flags);
  }
  else if constexpr (std::is_same_v<T, gint8>)
    return numeric<T>(g_param_spec_char, name, nick, blurb, desc, flags);
  else if constexpr (std::is_same_v<T, guint8>)
    return numeric<T>(g_param_spec_uchar, name, nick, blurb, desc, flags);
  else if constexpr (std::is_same_v<T, gint>)
    return numeric<T>(g_param_spec_int, name, nick, blurb, desc, flags);
  else if constexpr (std::is_same_v<T, guint>)
    return numeric<T>(g_param_spec_uint, name, nick, blurb, desc, flags);
  else if constexpr (std::is_same_v<T, gint64>)
    return numeric<T>(g_param_spec_int64, name, nick, blurb, desc, flags);
  else if constexpr (std::is_same_v<T, guint64>)
    return numeric<T>(g_param_spec_uint64, name, nick, blurb, desc, flags);
  else if constexpr (std::is_same_v<T, glong>)
    return numeric<T>(g_param_spec_long, name, nick, blurb, desc, flags);
  else if constexpr (std::is_same_v<T, gulong>)
    return numeric<T>(g_param_spec_ulong, name, nick, blurb, desc, flags);
  else if constexpr (std::is_same_v<T, gfloat>)
    return numeric<T>(g_param_spec_float, name, nick, blurb, desc, flags);
  else if constexpr (std::is_same_v<T, gdouble>)
    return numeric<T>(g_param_spec_double, name, nick, blurb, desc, flags);
  else if constexpr (FlagsEnum<T>) {
    guint fallback = 0;  // no bits set
    if constexpr (requires { desc.defaultValue; })
      fallback = static_cast<guint>(desc.defaultValue);
    return g_param_spec_flags(name, nick, blurb, flagsType<T>(), fallback,
                              flags);
  } else if constexpr (std::is_enum_v<T>) {
    gint fallback = static_cast<gint>(firstEnumerator<T>());
    if constexpr (requires { desc.defaultValue; })
      fallback = static_cast<gint>(desc.defaultValue);
    return g_param_spec_enum(name, nick, blurb, enumType<T>(), fallback, flags);
  } else if constexpr (std::is_same_v<T, std::string>) {
    const gchar* fallback = "";
    if constexpr (requires { desc.defaultValue; }) fallback = desc.defaultValue;
    return g_param_spec_string(name, nick, blurb, fallback, flags);
  } else
    static_assert(false, "unsupported property type");
}

/*
GParamSpec*	g_param_spec_enum	 (const gchar	 *name,
                                          const gchar	 *nick,
                                          const gchar	 *blurb,
                                          GType		  enum_type,
                                          gint		  default_value,
                                          GParamFlags	  flags);
GParamSpec*	g_param_spec_flags	 (const gchar	 *name,
                                          const gchar	 *nick,
                                          const gchar	 *blurb,
                                          GType		  flags_type,
                                          guint		  default_value,
                                          GParamFlags	  flags);
GOBJECT_AVAILABLE_IN_ALL
GParamSpec*	g_param_spec_param	 (const gchar	 *name,
                                          const gchar	 *nick,
                                          const gchar	 *blurb,
                                          GType		  param_type,
                                          GParamFlags	  flags);
GOBJECT_AVAILABLE_IN_ALL
GParamSpec*	g_param_spec_boxed	 (const gchar	 *name,
                                          const gchar	 *nick,
                                          const gchar	 *blurb,
                                          GType		  boxed_type,
                                          GParamFlags	  flags);
GOBJECT_AVAILABLE_IN_ALL
GParamSpec*	g_param_spec_pointer	 (const gchar	 *name,
                                          const gchar	 *nick,
                                          const gchar	 *blurb,
                                          GParamFlags	  flags);
GOBJECT_AVAILABLE_IN_ALL
GParamSpec*	g_param_spec_value_array (const gchar	 *name,
                                          const gchar	 *nick,
                                          const gchar	 *blurb,
                                          GParamSpec	 *element_spec,
                                          GParamFlags	  flags);
GOBJECT_AVAILABLE_IN_ALL
GParamSpec*	g_param_spec_object	 (const gchar	 *name,
                                          const gchar	 *nick,
                                          const gchar	 *blurb,
                                          GType		  object_type,
                                          GParamFlags	  flags);
GOBJECT_AVAILABLE_IN_ALL
GParamSpec*	g_param_spec_override    (const gchar    *name,
                                          GParamSpec     *overridden);
GOBJECT_AVAILABLE_IN_ALL
GParamSpec*	g_param_spec_gtype	 (const gchar	 *name,
                                          const gchar	 *nick,
                                          const gchar	 *blurb,
                                          GType           is_a_type,
                                          GParamFlags	  flags);
GOBJECT_AVAILABLE_IN_ALL
GParamSpec*	g_param_spec_variant	 (const gchar        *name,
                                          const gchar        *nick,
                                          const gchar	     *blurb,
                                          const GVariantType *type,
                                          GVariant           *default_value,
                                          GParamFlags         flags);

*/

}  // namespace GstUtils26
