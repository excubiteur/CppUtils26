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

export module GstUtils26:Value;

import std;
import :EnumType;
import MetaUtils26;

export namespace GstUtils26 {

// Array properties are std::vector (any length) or std::array (fixed length),
// carried as GST_TYPE_ARRAY.
template <typename T>
concept StdArray = MetaUtils26::Specializes(^^T, ^^std::array);

template <typename T>
concept StdVector = MetaUtils26::Specializes(^^T, ^^std::vector);

template <typename T>
concept ArrayProperty = StdArray<T> || StdVector<T>;

// The GType of a value of type T, matching what paramSpec<T> registers
template <typename T>
GType valueType() {
  if constexpr (std::is_same_v<T, bool>)
    return G_TYPE_BOOLEAN;
  else if constexpr (std::is_same_v<T, gint8>)
    return G_TYPE_CHAR;
  else if constexpr (std::is_same_v<T, guint8>)
    return G_TYPE_UCHAR;
  else if constexpr (std::is_same_v<T, gint>)
    return G_TYPE_INT;
  else if constexpr (std::is_same_v<T, guint>)
    return G_TYPE_UINT;
  else if constexpr (std::is_same_v<T, gint64>)
    return G_TYPE_INT64;
  else if constexpr (std::is_same_v<T, guint64>)
    return G_TYPE_UINT64;
  else if constexpr (std::is_same_v<T, glong>)
    return G_TYPE_LONG;
  else if constexpr (std::is_same_v<T, gulong>)
    return G_TYPE_ULONG;
  else if constexpr (std::is_same_v<T, gfloat>)
    return G_TYPE_FLOAT;
  else if constexpr (std::is_same_v<T, gdouble>)
    return G_TYPE_DOUBLE;
  else if constexpr (FlagsEnum<T>)
    return flagsType<T>();
  else if constexpr (std::is_enum_v<T>)
    return enumType<T>();
  else if constexpr (std::is_same_v<T, std::string>)
    return G_TYPE_STRING;
  else if constexpr (ArrayProperty<T>)
    return GST_TYPE_ARRAY;
  else
    static_assert(false, "unsupported property type");
}

// Read a GValue holding the GType that paramSpec<T> registers.
template <typename T>
T getValue(const GValue* v) {
  if constexpr (std::is_same_v<T, bool>)
    return g_value_get_boolean(v);
  else if constexpr (std::is_same_v<T, gint8>)
    return g_value_get_schar(v);
  else if constexpr (std::is_same_v<T, guint8>)
    return g_value_get_uchar(v);
  else if constexpr (std::is_same_v<T, gint>)
    return g_value_get_int(v);
  else if constexpr (std::is_same_v<T, guint>)
    return g_value_get_uint(v);
  else if constexpr (std::is_same_v<T, gint64>)
    return g_value_get_int64(v);
  else if constexpr (std::is_same_v<T, guint64>)
    return g_value_get_uint64(v);
  else if constexpr (std::is_same_v<T, glong>)
    return g_value_get_long(v);
  else if constexpr (std::is_same_v<T, gulong>)
    return g_value_get_ulong(v);
  else if constexpr (std::is_same_v<T, gfloat>)
    return g_value_get_float(v);
  else if constexpr (std::is_same_v<T, gdouble>)
    return g_value_get_double(v);
  else if constexpr (FlagsEnum<T>)
    return static_cast<T>(g_value_get_flags(v));
  else if constexpr (std::is_enum_v<T>)
    return static_cast<T>(g_value_get_enum(v));
  else if constexpr (std::is_same_v<T, std::string>) {
    const char* s = g_value_get_string(v);
    return s ? s : "";
  } else if constexpr (ArrayProperty<T>) {
    auto elements =
        std::views::iota(0u, gst_value_array_get_size(v)) |
        std::views::transform([v](guint i) {
          return getValue<typename T::value_type>(
              gst_value_array_get_value(v, i));
        });
    if constexpr (StdVector<T>)
      return elements | std::ranges::to<T>();
    else {
      T result{};
      std::ranges::copy(elements | std::views::take(result.size()),
                        result.begin());
      return result;
    }
  } else
    static_assert(false, "unsupported property type");
}

class GAny {
  GValue* ptr_;

 public:
  explicit GAny(GValue* ptr) noexcept : ptr_(ptr) {}

  GAny& operator=(gint8 v) {
    g_value_set_schar(ptr_, v);
    return *this;
  }

  GAny& operator=(guint8 v) {
    g_value_set_uchar(ptr_, v);
    return *this;
  }

  template <typename E>
    requires std::is_enum_v<E>
  GAny& operator=(E v) {
    if constexpr (FlagsEnum<E>)
      g_value_set_flags(ptr_, static_cast<guint>(v));
    else
      g_value_set_enum(ptr_, static_cast<gint>(v));
    return *this;
  }

#if GLIB_SIZEOF_LONG != 8
  GAny& operator=(glong v) {
    g_value_set_long(ptr_, v);
    return *this;
  }

  GAny& operator=(gulong v) {
    g_value_set_ulong(ptr_, v);
    return *this;
  }
#endif

  GAny& operator=(int v) {
    g_value_set_int(ptr_, v);
    return *this;
  }

  GAny& operator=(unsigned v) {
    g_value_set_uint(ptr_, v);
    return *this;
  }

  GAny& operator=(gint64 v) {
    g_value_set_int64(ptr_, v);
    return *this;
  }

  GAny& operator=(guint64 v) {
    g_value_set_uint64(ptr_, v);
    return *this;
  }

  GAny& operator=(bool v) {
    g_value_set_boolean(ptr_, v);
    return *this;
  }

  GAny& operator=(float v) {
    g_value_set_float(ptr_, v);
    return *this;
  }

  GAny& operator=(double v) {
    g_value_set_double(ptr_, v);
    return *this;
  }

  GAny& operator=(const char* v) {
    g_value_set_string(ptr_, v);
    return *this;
  }

  GAny& operator=(const std::string& v) {
    g_value_set_string(ptr_, v.c_str());
    return *this;
  }

  // Replaces the contents of a GST_TYPE_ARRAY value
  template <ArrayProperty A>
  GAny& operator=(const A& items) {
    using E = typename A::value_type;
    g_value_reset(ptr_);
    for (const auto& item : items) {
      GValue element = G_VALUE_INIT;
      g_value_init(&element, valueType<E>());
      GAny{&element} = item;
      gst_value_array_append_and_take_value(ptr_, &element);
    }
    return *this;
  }

  template <typename T>
  T get() const {
    return getValue<T>(ptr_);
  }

  operator int() const { return g_value_get_int(ptr_); }

  operator double() const { return g_value_get_double(ptr_); }

  operator bool() const { return g_value_get_boolean(ptr_); }

  operator std::string() const {
    const char* s = g_value_get_string(ptr_);
    return s ? s : "";
  }

  GValue* get() noexcept { return ptr_; }

  const GValue* get() const noexcept { return ptr_; }

  GType type() const noexcept { return G_VALUE_TYPE(ptr_); }
};

class GAnyConst {
  const GValue* ptr_;

 public:
  explicit GAnyConst(const GValue* ptr) noexcept : ptr_(ptr) {}

  template <typename T>
  T get() const {
    return getValue<T>(ptr_);
  }

  operator int() const { return g_value_get_int(ptr_); }

  operator double() const { return g_value_get_double(ptr_); }

  operator bool() const { return g_value_get_boolean(ptr_); }

  operator std::string() const {
    const char* s = g_value_get_string(ptr_);
    return s ? s : "";
  }

  const GValue* get() const noexcept { return ptr_; }

  GType type() const noexcept { return G_VALUE_TYPE(ptr_); }
};

}  // namespace GstUtils26
