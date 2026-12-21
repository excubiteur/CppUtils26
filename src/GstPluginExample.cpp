// Using template metaprogramming and C++26 reflection
// to allow gstreamer plugin elements to be written as
// C++ classes with annotations. WIP

#include <GstUtils26/Plugin.h>
#include <GstUtils26/PropDesc.h>
#include <GstUtils26/TransformBase.h>
#include <glib-object.h>
#include <gst/gstenumtypes.h>
#include <gst/gstpad.h>

using namespace GstUtils26;

class ExampleTransformElement
    : public TransformBase<ExampleTransformElement, "plugin_template",
                           TransformDesc{"Plugin", "Generic/Filter",
                                         "FIXME:Generic Template Filter",
                                         "AUTHOR_NAME AUTHOR_EMAIL"},
                           "video/x-raw", "video/x-raw"> {
  // Property getter and setter will pick this up.
  [[= GetterSetter<"something", NumericPropDesc{"SomeNick", "SomeBlurb", 0, 100,
                                                0}>]] int m_something;

 public:
  // Override by duck typing
  GstFlowReturn transform_ip(GstBuffer* buffer) { return {}; }
};

using PluginType =
    Plugin<{GST_VERSION_MAJOR, GST_VERSION_MINOR, "plugin", "plugin_template",
            PACKAGE_VERSION, GST_LICENSE, "https://example.com",
            GST_PACKAGE_NAME, GST_PACKAGE_ORIGIN, ""},
           ExampleTransformElement>;

extern "C" {
void gst_plugin_plugin_register(void) { PluginType::registerPlugin(); }

const GstPluginDesc* gst_plugin_plugin_get_desc(void) {
  return PluginType::getDesc();
}
}
