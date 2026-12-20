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
#include <gobject/gparamspecs.h>

#include <cstddef>

namespace GstUtils26 {

template <typename T, std::size_t N1, std::size_t N2>
struct PropDesc {
  MetaUtils26::FixedString<N1> nick;
  MetaUtils26::FixedString<N2> blurb;
  T defaultValue;
};

template <typename T, std::size_t N1, std::size_t N2>
PropDesc(const char (&)[N1], const char (&)[N2], T) -> PropDesc<T, N1, N2>;

template <typename T, std::size_t N1, std::size_t N2>
struct NumericPropDesc : PropDesc<T, N1, N2> {
  T min;
  T max;
};

template <typename T, std::size_t N1, std::size_t N2>
NumericPropDesc(const char (&)[N1], const char (&)[N2], T, T, T)
    -> NumericPropDesc<T, N1, N2>;

template <typename T, auto desc>
GParamSpec* paramSpec(const gchar* name, GParamFlags flags) {
  if constexpr (std::is_same_v<T, bool>)
    return g_param_spec_boolean(name, desc.nick, desc.blurb, desc.defaultValue,
                                flags);
  else if constexpr (std::is_same_v<T, gint8>)
    return g_param_spec_char(name, desc.nick, desc.blurb, desc.min, desc.max,
                             desc.defaultValue, flags);
  else if constexpr (std::is_same_v<T, guint8>)
    return g_param_spec_uchar(name, desc.nick, desc.blurb, desc.min, desc.max,
                              desc.defaultValue, flags);
  else if constexpr (std::is_same_v<T, gint>)
    return g_param_spec_int(name, desc.nick, desc.blurb, desc.min, desc.max,
                            desc.defaultValue, flags);
  else if constexpr (std::is_same_v<T, guint>)
    return g_param_spec_uint(name, desc.nick, desc.blurb, desc.min, desc.max,
                             desc.defaultValue, flags);
  else if constexpr (std::is_same_v<T, glong>)
    return g_param_spec_long(name, desc.nick, desc.blurb, desc.min, desc.max,
                             desc.defaultValue, flags);
  else if constexpr (std::is_same_v<T, gulong>)
    return g_param_spec_ulong(name, desc.nick, desc.blurb, desc.min, desc.max,
                              desc.defaultValue, flags);
  else if constexpr (std::is_same_v<T, gint64>)
    return g_param_spec_int64(name, desc.nick, desc.blurb, desc.min, desc.max,
                              desc.defaultValue, flags);
  else if constexpr (std::is_same_v<T, guint64>)
    return g_param_spec_uint64(name, desc.nick, desc.blurb, desc.min, desc.max,
                               desc.defaultValue, flags);
  else if constexpr (std::is_same_v<T, gunichar>)
    return g_param_spec_unichar(name, desc.nick, desc.blurb, desc.defaultValue,
                                flags);
  else if constexpr (std::is_same_v<T, gfloat>)
    return g_param_spec_float(name, desc.nick, desc.blurb, desc.min, desc.max,
                              desc.defaultValue, flags);
  else if constexpr (std::is_same_v<T, gdouble>)
    return g_param_spec_double(name, desc.nick, desc.blurb, desc.min, desc.max,
                               desc.defaultValue, flags);
  else if constexpr (std::is_same_v<T, std::string>)
    return g_param_spec_string(name, desc.nick, desc.blurb, desc.defaultValue,
                               flags);
  else
    static_assert(false, "WIP!");
  ;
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
GParamSpec*	g_param_spec_float	 (const gchar	 *name,
                                          const gchar	 *nick,
                                          const gchar	 *blurb,
                                          gfloat	  minimum,
                                          gfloat	  maximum,
                                          gfloat	  default_value,
                                          GParamFlags	  flags);
GOBJECT_AVAILABLE_IN_ALL
GParamSpec*	g_param_spec_double	 (const gchar	 *name,
                                          const gchar	 *nick,
                                          const gchar	 *blurb,
                                          gdouble	  minimum,
                                          gdouble	  maximum,
                                          gdouble	  default_value,
                                          GParamFlags	  flags);
GOBJECT_AVAILABLE_IN_ALL
GParamSpec*	g_param_spec_string	 (const gchar	 *name,
                                          const gchar	 *nick,
                                          const gchar	 *blurb,
                                          const gchar	 *default_value,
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