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

#include <glib-object.h>

#include <string>

namespace GstUtils26 {

class GAny {
  GValue* ptr_;

 public:
  explicit GAny(GValue* ptr) noexcept : ptr_(ptr) {}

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

  template <typename T>
  T get() const;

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
  T get() const;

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
