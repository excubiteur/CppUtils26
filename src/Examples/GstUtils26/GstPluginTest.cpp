// Builds an element using every property kind, then exercises it through the
// GObject API.
#include <GstUtils26/Plugin.h>
#include <GstUtils26/PropDesc.h>
#include <GstUtils26/TransformBase.h>

#include <atomic>
#include <print>
#include <iostream>
#include <memory>
#include <chrono>

using namespace GstUtils26;

namespace {

enum class Mode { off, fast, high_quality };

std::atomic<int> destroyed = 0, buffers = 0;

class Probe : public TransformBase<Probe, "probe",
                                   TransformDesc{"Probe", "Generic/Filter",
                                                 "test", "test"}> {
  [[= GetterSetter<"level", NumericPropDesc{"Level", "l", 0, 100, 7}>]]
  int level_;
  [[= GetterSetter<"flag", PropDesc{"Flag", "f", true}>]] bool flag_;
  [[= GetterSetter<"big", NumericPropDesc{"Big", "b", std::int64_t{-5},
                                          std::int64_t{1} << 40,
                                          std::int64_t{3}}>]]
  std::int64_t big_;
  [[= GetterSetter<"small",
                   NumericPropDesc{"Small", "s", std::uint8_t{0},
                                   std::uint8_t{9}, std::uint8_t{4}}>]]
  std::uint8_t small_;
  [[= GetterSetter<"gain", NumericPropDesc{"Gain", "g", 0.f, 2.f, 1.f}>]]
  float gain_;
  [[= GetterSetter<"label", PropDesc{"Label", "l", "hello"}>]]
  std::string label_;
  [[= GetterSetter<"mode", PropDesc{"Mode", "m", Mode::fast}>]] Mode mode_;
  [[= GetterSetter<"bare">]] unsigned bare_;
  [[= Getter<"frames">]] std::uint64_t frames_;
  int scale_;
  std::string secret_;
  std::string canary_ = std::string(64, 'x');

 public:
  [[= Getter<"scale", NumericPropDesc{"Scale", "s", 1, 10, 2}>]]
  int scale() const { return scale_; }
  [[= Setter<"scale">]] void setScale(int v) { scale_ = v; }
  [[= SetterOnly<"secret">]] void setSecret(const std::string& v) {
    secret_ = v;
  }
  [[= Getter<"echo">]] std::string echo() const noexcept { return secret_; }

  GstFlowReturn transform_ip(GstBuffer*) {
    ++buffers;
    ++frames_;
    return is_passthrough() ? GST_FLOW_ERROR : GST_FLOW_OK;
  }
  ~Probe() { ++destroyed; }
};

class Empty : public TransformBase<Empty, "empty",
                                   TransformDesc{"Empty", "Generic/Filter",
                                                 "test", "test"}> {};

// ------------------------------------------------------------
// Test support
// ------------------------------------------------------------

[[noreturn]] void fail(std::string_view what, std::source_location where) {
  std::println(std::cerr, "FAIL {}:{}: {}", where.file_name(), where.line(),
               what);
  std::exit(EXIT_FAILURE);
}

void expect(bool ok,
            std::source_location where = std::source_location::current()) {
  if (!ok) fail("expectation not met", where);
}

template <auto Free>
struct Deleter {
  void operator()(auto* p) const { Free(p); }
};

template <typename T, auto Free = gst_object_unref>
using Handle = std::unique_ptr<T, Deleter<Free>>;

// A GValue initialised to a property's registered type
class PropertyValue {
  GValue value_ = G_VALUE_INIT;

 public:
  PropertyValue(GObject* object, const char* name,
                std::source_location where) {
    GParamSpec* spec =
        g_object_class_find_property(G_OBJECT_GET_CLASS(object), name);
    if (!spec) fail(std::format("no property '{}'", name), where);
    g_value_init(&value_, G_PARAM_SPEC_VALUE_TYPE(spec));
  }
  ~PropertyValue() { g_value_unset(&value_); }
  PropertyValue(const PropertyValue&) = delete;
  PropertyValue& operator=(const PropertyValue&) = delete;

  GValue* get() { return &value_; }
};

template <typename T>
void set(GstElement* element, const char* name, const T& v,
         std::source_location where = std::source_location::current()) {
  PropertyValue value(G_OBJECT(element), name, where);
  GAny{value.get()} = v;
  g_object_set_property(G_OBJECT(element), name, value.get());
}

auto printable(const auto& v) {
  if constexpr (std::is_enum_v<std::remove_cvref_t<decltype(v)>>)
    return std::to_underlying(v);
  else
    return v;
}

template <typename T>
void expectProperty(
    GstElement* element, const char* name, const std::type_identity_t<T>& want,
    std::source_location where = std::source_location::current()) {
  PropertyValue value(G_OBJECT(element), name, where);
  g_object_get_property(G_OBJECT(element), name, value.get());
  const T got = getValue<T>(value.get());
  if (got != want)
    fail(std::format("'{}' is {}, expected {}", name, printable(got),
                     printable(want)),
         where);
}

// Every property tag on T's members must have produced a GObject property
template <typename T>
void expectAllInstalled(GstElement* element) {
  static constexpr auto members = std::define_static_array(
      std::meta::members_of(^^T, std::meta::access_context::unchecked()));
  GObjectClass* klass = G_OBJECT_GET_CLASS(element);

  template for (constexpr auto member : members) {
    if constexpr (std::meta::is_nonstatic_data_member(member) ||
                  std::meta::is_function(member)) {
      template for (constexpr auto annotation : std::define_static_array(
                        std::meta::annotations_of(member))) {
        using Tag = [:std::meta::remove_cvref(
                          std::meta::type_of(annotation)):];
        expect(g_object_class_find_property(klass, Tag::type::Name) != nullptr);
      }
    }
  }
}

Handle<GstElement> make(const char* factory) {
  GstElement* element = gst_element_factory_make(factory, nullptr);
  expect(element != nullptr);
  // Sink the floating reference so the handle owns it
  return Handle<GstElement>{GST_ELEMENT(gst_object_ref_sink(element))};
}

template <typename... Ts>
void registerElements() {
  (expect(gst_element_register(nullptr, TransformWrapper<Ts>::Name,
                               GST_RANK_NONE, TransformWrapper<Ts>::getType())),
   ...);
}

// ------------------------------------------------------------
// Tests
// ------------------------------------------------------------

void testProperties() {
  auto element = make("probe");
  GstElement* e = element.get();
  expectAllInstalled<Probe>(e);

  // Defaults
  expectProperty<int>(e, "level", 7);
  expectProperty<bool>(e, "flag", true);
  expectProperty<std::int64_t>(e, "big", 3);
  expectProperty<std::uint8_t>(e, "small", 4);
  expectProperty<float>(e, "gain", 1.f);
  expectProperty<std::string>(e, "label", "hello");
  expectProperty<Mode>(e, "mode", Mode::fast);
  expectProperty<unsigned>(e, "bare", 0);
  expectProperty<int>(e, "scale", 2);

  // Round trips
  set(e, "level", 50);
  set(e, "flag", false);
  set(e, "big", std::int64_t{1} << 35);
  set(e, "small", std::uint8_t{9});
  set(e, "gain", 1.5f);
  set(e, "label", "bye");
  set(e, "bare", 12u);
  set(e, "scale", 5);
  set(e, "secret", "s3");
  gst_util_set_object_arg(G_OBJECT(e), "mode", "high-quality");

  expectProperty<int>(e, "level", 50);
  expectProperty<bool>(e, "flag", false);
  expectProperty<std::int64_t>(e, "big", std::int64_t{1} << 35);
  expectProperty<std::uint8_t>(e, "small", 9);
  expectProperty<float>(e, "gain", 1.5f);
  expectProperty<std::string>(e, "label", "bye");
  expectProperty<Mode>(e, "mode", Mode::high_quality);
  expectProperty<unsigned>(e, "bare", 12);
  expectProperty<int>(e, "scale", 5);
  expectProperty<std::string>(e, "echo", "s3");

  element.reset();
  expect(destroyed == 1);
}

void testPipeline() {
  using namespace std::chrono;

  GError* raw = nullptr;
  Handle<GstElement> pipeline{gst_parse_launch(
      "videotestsrc num-buffers=3 ! probe name=p ! empty ! fakesink", &raw)};
  Handle<GError, g_error_free> error{raw};
  expect(pipeline && !error);
  gst_element_set_state(pipeline.get(), GST_STATE_PLAYING);

  Handle<GstBus> bus{gst_element_get_bus(pipeline.get())};
  Handle<GstMessage, gst_message_unref> message{gst_bus_timed_pop_filtered(
      bus.get(), nanoseconds{10s}.count(),
      static_cast<GstMessageType>(GST_MESSAGE_EOS | GST_MESSAGE_ERROR))};
  expect(message && GST_MESSAGE_TYPE(message.get()) == GST_MESSAGE_EOS);

  Handle<GstElement> probe{gst_bin_get_by_name(GST_BIN(pipeline.get()), "p")};
  expectProperty<std::uint64_t>(probe.get(), "frames", 3);
  expect(buffers == 3);

  probe.reset();
  message.reset();  // holds a reference to the pipeline
  gst_element_set_state(pipeline.get(), GST_STATE_NULL);
  pipeline.reset();
  expect(destroyed == 2);
}

}  // namespace

int main(int argc, char** argv) {
  gst_init(&argc, &argv);
  registerElements<Probe, Empty>();
  testProperties();
  testPipeline();
  std::println("ALL PASSED");
}
