// Using template metaprogramming and C++26 reflection
// to allow gstreamer plugin elements to be written as
// C++ classes with annotations.

// The name of the plugin is defined externally with
// add_gstutils26_plugin in cmake because gstreamer has a plugin
// naming convention. Element names are defined here. You can
// have more than one element (GSTUTILS26_PLUGIN_EXPORT is variadic)

#include <GstUtils26/PluginExport.h>
#include <glib-object.h>
#include <gst/gst.h>
#include <gst/gstenumtypes.h>
#include <gst/gstpad.h>

import std;
import GstUtils26;

using namespace GstUtils26;

// A GFlags property: any combination of bits. In gst-launch-1.0 write
// effects=invert+high-contrast
enum class[[= flagsEnum]] Effects : unsigned {
  invert = 1 << 0,
  high_contrast = 1 << 1,
};

class ExampleTransformElement
    : public TransformBase<
          ExampleTransformElement, "plugin_template",
          TransformDesc{LongName{"Plugin"}, Classification{"Generic/Filter"},
                        Description{"FIXME:Generic Template Filter"},
                        Author{"AUTHOR_NAME AUTHOR_EMAIL"}},
          "video/x-raw", "video/x-raw"> {
  // Property getter and setter will pick this up.
  [[= GetterSetter<"something",
                   NumericPropDesc{Nick{"SomeNick"}, Blurb{"SomeBlurb"}, 0, 100,
                                   0}>]] int m_something;

  [[= GetterSetter<"effects", PropDesc{Nick{"Effects"},
                                       Blurb{"Operations applied to bytes"},
                                       Effects{}}>]] Effects m_effects;

 public:
  // Override by duck typing
  GstFlowReturn transform_ip(GstBuffer* buffer) {
    const Effects effects = m_effects;  // one value for the whole frame
    if (effects == Effects{}) return GST_FLOW_OK;

    GstMapInfo map;
    if (!gst_buffer_map(buffer, &map, GST_MAP_READWRITE)) return GST_FLOW_ERROR;

    for (guint8& byte : std::span(map.data, map.size)) {
      if (hasFlag(effects, Effects::invert))
        byte = static_cast<guint8>(255 - byte);
      if (hasFlag(effects, Effects::high_contrast)) byte = byte < 128 ? 0 : 255;
    }

    gst_buffer_unmap(buffer, &map);
    return GST_FLOW_OK;
  }
};

constexpr PluginDesc pluginInfo{GST_VERSION_MAJOR,
                                GST_VERSION_MINOR,
                                Description{"plugin_template"},
                                PluginVersion{PACKAGE_VERSION},
                                License::LGPL,
                                SourceModule{"https://example.com"},
                                PackageName{GST_PACKAGE_NAME},
                                Origin{GST_PACKAGE_ORIGIN}};

GSTUTILS26_PLUGIN_EXPORT(pluginInfo, ExampleTransformElement)
