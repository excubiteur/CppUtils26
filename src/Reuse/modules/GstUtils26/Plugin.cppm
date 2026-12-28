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

#include <glib-object.h>
#include <gst/gst.h>
#include <gst/gstplugin.h>

export module GstUtils26:Plugin;

import std;
import :TransformWrapper;
export import :Text;
export import MetaUtils26;

export namespace GstUtils26 {

// The licenses GStreamer recognises
enum class License {
  LGPL,
  GPL,
  QPL,
  GPL_or_QPL,
  MPL,
  BSD,
  MIT_X11,
  Proprietary,
  Unknown
};

constexpr const char* licenseName(License license) {
  switch (license) {
    case License::LGPL:
      return "LGPL";
    case License::GPL:
      return "GPL";
    case License::QPL:
      return "QPL";
    case License::GPL_or_QPL:
      return "GPL/QPL";
    case License::MPL:
      return "MPL";
    case License::BSD:
      return "BSD";
    case License::MIT_X11:
      return "MIT/X11";
    case License::Proprietary:
      return "Proprietary";
    case License::Unknown:
      return "unknown";
  }
  std::unreachable();
}

template <std::size_t N1, std::size_t N2, std::size_t N3, std::size_t N4,
          std::size_t N5, std::size_t N6>
struct PluginDesc {
  gint major_version;
  gint minor_version;
  Description<N1> description;
  PluginVersion<N2> version;
  License license;
  SourceModule<N3> source;
  PackageName<N4> package;
  Origin<N5> origin;
  ReleaseDate<N6> release_datetime{""};
};

template <std::size_t N1, std::size_t N2, std::size_t N3, std::size_t N4,
          std::size_t N5>
PluginDesc(gint, gint, Description<N1>, PluginVersion<N2>, License,
           SourceModule<N3>, PackageName<N4>, Origin<N5>)
    -> PluginDesc<N1, N2, N3, N4, N5, 1>;

template <std::size_t N1, std::size_t N2, std::size_t N3, std::size_t N4,
          std::size_t N5, std::size_t N6>
PluginDesc(gint, gint, Description<N1>, PluginVersion<N2>, License,
           SourceModule<N3>, PackageName<N4>, Origin<N5>, ReleaseDate<N6>)
    -> PluginDesc<N1, N2, N3, N4, N5, N6>;

template <MetaUtils26::FixedString name, PluginDesc desc, typename... Elements>
class Plugin {
  static gboolean registerElements(GstPlugin* plugin) {
    return (gst_element_register(plugin, TransformWrapper<Elements>::Name,
                                 TransformWrapper<Elements>::Rank,
                                 TransformWrapper<Elements>::getType()) &&
            ...);
  }

  static constexpr bool hasNoReleaseDate() {
    return desc.release_datetime.text.data[0] == '\0';
  }

  inline static GstPluginDesc s_desc{
      desc.major_version,
      desc.minor_version,
      name,
      desc.description,
      registerElements,
      desc.version,
      licenseName(desc.license),
      desc.source,
      desc.package,
      desc.origin,
      // NULL, not "", when there is no release date
      hasNoReleaseDate() ? nullptr
                         : static_cast<const char*>(desc.release_datetime),
      {}};

 public:
  static GstPluginDesc* getDesc() { return &s_desc; }

  static void registerPlugin() {
    gst_plugin_register_static(desc.major_version, desc.minor_version, name,
                               desc.description, registerElements, desc.version,
                               licenseName(desc.license), desc.source,
                               desc.package, desc.origin);
  }
};

}  // namespace GstUtils26
