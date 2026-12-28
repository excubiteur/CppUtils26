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

// Modules cannot export macros, hence this header.
#pragma once

#include <gst/gst.h>

#ifndef GSTUTILS26_PLUGIN_NAME
#error "GSTUTILS26_PLUGIN_NAME is undefined: use add_gstutils26_plugin()"
#endif

// Export the entry point GStreamer looks up when it loads a plugin.
// 'info' is a constexpr GstUtils26::PluginDesc, followed by the element types.
#define GSTUTILS26_PLUGIN_EXPORT(info, ...) \
  GSTUTILS26_EXPAND_EXPORT(GSTUTILS26_PLUGIN_NAME, info, __VA_ARGS__)

// Expands GSTUTILS26_PLUGIN_NAME before # and ## are applied to it
#define GSTUTILS26_EXPAND_EXPORT(name, info, ...) \
  GSTUTILS26_DEFINE_EXPORT(name, info, __VA_ARGS__)

#define GSTUTILS26_DEFINE_EXPORT(name, info, ...)                        \
  extern "C" GST_PLUGIN_EXPORT const GstPluginDesc*                      \
      gst_plugin_##name##_get_desc() {                                   \
    return GstUtils26::Plugin<#name, info, __VA_ARGS__>::getDesc();      \
  }
