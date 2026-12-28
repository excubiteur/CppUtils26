#undef NDEBUG
#include <cassert>
#include <gst/gst.h>

import std;
import GstUtils26;

int main(int argc, char** argv) {
  gst_init(&argc, &argv);
  GstElement* element = gst_element_factory_make("identity", nullptr);
  assert(element);
  using GstUtils26::guarded;
  assert(guarded(element, GST_FLOW_ERROR, [] { return GST_FLOW_OK; }) == GST_FLOW_OK);
  assert(guarded(element, GST_FLOW_ERROR, [] -> GstFlowReturn {
           throw std::runtime_error{"boom"};
         }) == GST_FLOW_ERROR);
  gst_object_unref(element);
  std::println("guard: PASS");
}
