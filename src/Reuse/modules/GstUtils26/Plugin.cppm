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

#include <gst/gstplugin.h>
#include <glib-object.h>

export module GstUtils26:Plugin;

import std;
import :TransformWrapper;
export import MetaUtils26;

export namespace GstUtils26 {

template <std::size_t N1, std::size_t N2, std::size_t N3, std::size_t N4,
          std::size_t N5, std::size_t N6, std::size_t N7>
struct PluginDesc {
  gint major_version;
  gint minor_version;
  MetaUtils26::FixedString<N1> description;
  MetaUtils26::FixedString<N2> version;
  MetaUtils26::FixedString<N3> license;
  MetaUtils26::FixedString<N4> source;
  MetaUtils26::FixedString<N5> package;
  MetaUtils26::FixedString<N6> origin;
  MetaUtils26::FixedString<N7> release_datetime;
};

template <std::size_t N1, std::size_t N2, std::size_t N3, std::size_t N4,
          std::size_t N5, std::size_t N6, std::size_t N7>
PluginDesc(gint, gint, const char (&)[N1], const char (&)[N2],
           const char (&)[N3], const char (&)[N4], const char (&)[N5],
           const char (&)[N6], const char (&)[N7])
    -> PluginDesc<N1, N2, N3, N4, N5, N6, N7>;

template <MetaUtils26::FixedString name, PluginDesc desc, typename... Elements>
class Plugin {
  static gboolean registerElements(GstPlugin* plugin) {
    return (gst_element_register(plugin, TransformWrapper<Elements>::Name,
                                 TransformWrapper<Elements>::Rank,
                                 TransformWrapper<Elements>::getType()) &&
            ...);
  }

  static constexpr bool hasNoReleaseDate() {
    return desc.release_datetime.data[0] == '\0';
  }

  inline static GstPluginDesc s_desc{
      desc.major_version, desc.minor_version, name,         desc.description,
      registerElements,   desc.version,       desc.license, desc.source,
      desc.package,       desc.origin,
      // NULL, not "", when there is no release date
      hasNoReleaseDate() ? nullptr : static_cast<const char*>(desc.release_datetime),
      {}};

 public:
  static GstPluginDesc* getDesc() { return &s_desc; }

  static void registerPlugin() {
    gst_plugin_register_static(desc.major_version, desc.minor_version,
                               name, desc.description, registerElements,
                               desc.version, desc.license, desc.source,
                               desc.package, desc.origin);
  }
};

}  // namespace GstUtils26
