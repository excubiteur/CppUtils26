// Builds an element using every property kind, then exercises it through the
// GObject API.

#include <gst/gst.h>

import std;
import GstUtils26;
import MetaUtils26;

using namespace GstUtils26;
using MetaUtils26::ExpectedTuple;

namespace {

enum class Mode { off, fast, high_quality };

enum class[[= flagsEnum]] Channels : unsigned { red = 1, green = 2, blue = 4 };

using Ints = std::vector<int>;
using Weights = std::array<double, 3>;
using Names = std::vector<std::string>;
using Modes = std::vector<Mode>;
using Switches = std::vector<bool>;

std::atomic<int> destroyed = 0, buffers = 0;

class Probe
    : public TransformBase<Probe, "probe",
                           TransformDesc{LongName{"Probe"},
                                         Classification{"Generic/Filter"},
                                         Description{"test"}, Author{"test"}}> {
  [[= GetterSetter<"level", NumericPropDesc{Nick{"Level"}, Blurb{"l"}, 0, 100,
                                            7}>]] int level_;
  [[= GetterSetter<"flag", PropDesc{Nick{"Flag"}, Blurb{"f"}, true}>]] bool
      flag_;
  [[= GetterSetter<"big",
                   NumericPropDesc{Nick{"Big"}, Blurb{"b"}, std::int64_t{-5},
                                   std::int64_t{1} << 40,
                                   std::int64_t{3}}>]] std::int64_t big_;
  [[= GetterSetter<"small", NumericPropDesc{Nick{"Small"}, Blurb{"s"},
                                            std::uint8_t{0}, std::uint8_t{9},
                                            std::uint8_t{4}}>]] std::uint8_t
      small_;
  [[= GetterSetter<"gain", NumericPropDesc{Nick{"Gain"}, Blurb{"g"}, 0.f, 2.f,
                                           1.f}>]] float gain_;
  [[= GetterSetter<"label", PropDesc{Nick{"Label"}, Blurb{"l"},
                                     "hello"}>]] std::string label_;
  [[= GetterSetter<"mode",
                   PropDesc{Nick{"Mode"}, Blurb{"m"}, Mode::fast}>]] Mode mode_;
  [[= GetterSetter<"channels",
                   PropDesc{Nick{"Channels"}, Blurb{"c"},
                            Channels::red | Channels::blue}>]] Channels
      channels_;
  [[= GetterSetter<"bare">]] unsigned bare_;
  [[= GetterSetter<"ids", NumericPropDesc{Nick{"Ids"}, Blurb{"i"}, 0, 100,
                                          std::array{1, 2, 3}}>]] Ints ids_;
  [[= GetterSetter<"weights",
                   NumericPropDesc{Nick{"Weights"}, Blurb{"w"}, 0.0, 1.0,
                                   std::array{0.25, 0.5, 0.25}}>]] Weights
      weights_;
  [[= GetterSetter<"names", PropDesc{Nick{"Names"}, Blurb{"n"},
                                     strings("a", "bc")}>]] Names names_;
  [[= GetterSetter<"modes", PropDesc{Nick{"Modes"}, Blurb{"m"},
                                     std::array{Mode::off, Mode::fast}}>]] Modes
      modes_;
  [[= GetterSetter<"switches">]] Switches switches_;
  [[= Getter<"frames">]] std::uint64_t frames_;
  int scale_;
  std::string secret_;
  std::string canary_ = std::string(64, 'x');

 public:
  [[= Getter<"scale", NumericPropDesc{Nick{"Scale"}, Blurb{"s"}, 1, 10,
                                      2}>]] int scale() const {
    return scale_;
  }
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

class Empty
    : public TransformBase<Empty, "empty",
                           TransformDesc{LongName{"Empty"},
                                         Classification{"Generic/Filter"},
                                         Description{"test"}, Author{"test"}}> {
};

// ------------------------------------------------------------
// Test support
// ------------------------------------------------------------

struct Error {
  std::string what;
  std::source_location where;
};

template <typename T = void>
using Result = std::expected<T, Error>;

std::unexpected<Error> fail(std::string what, std::source_location where) {
  return std::unexpected(Error{std::move(what), where});
}

Result<> expect(bool ok,
                std::source_location where = std::source_location::current()) {
  if (!ok) return fail("expectation not met", where);
  return {};
}

template <auto Free>
struct Deleter {
  void operator()(auto* p) const { Free(p); }
};

template <typename T, auto Free = gst_object_unref>
using Handle = std::unique_ptr<T, Deleter<Free>>;

// An early return must not drop a pipeline that is still running
void stopAndUnref(GstElement* pipeline) {
  gst_element_set_state(pipeline, GST_STATE_NULL);
  gst_object_unref(pipeline);
}

using Pipeline = Handle<GstElement, stopAndUnref>;

// A GValue initialised to the given type
class PropertyValue {
  GValue value_ = G_VALUE_INIT;

 public:
  explicit PropertyValue(GType type) { g_value_init(&value_, type); }
  ~PropertyValue() { g_value_unset(&value_); }
  PropertyValue(const PropertyValue&) = delete;
  PropertyValue& operator=(const PropertyValue&) = delete;

  GValue* get() { return &value_; }
};

Result<GType> propertyType(GObject* object, const char* name,
                           std::source_location where) {
  GParamSpec* spec =
      g_object_class_find_property(G_OBJECT_GET_CLASS(object), name);
  if (!spec) return fail(std::format("no property '{}'", name), where);
  return G_PARAM_SPEC_VALUE_TYPE(spec);
}

template <typename T>
Result<> set(GstElement* element, const char* name, const T& v,
             std::source_location where = std::source_location::current()) {
  return propertyType(G_OBJECT(element), name, where)
      .transform([&](GType type) {
        PropertyValue value(type);
        GAny{value.get()} = v;
        g_object_set_property(G_OBJECT(element), name, value.get());
      });
}

auto printable(const auto& v) {
  using V = std::remove_cvref_t<decltype(v)>;
  if constexpr (std::is_enum_v<V>)
    return std::to_underlying(v);
  else if constexpr (ArrayProperty<V>)
    return v |
           std::views::transform([](const auto& x) { return printable(x); });
  else
    return v;
}

// Counts warnings instead of printing them, while in scope
class WarningCounter {
  int count_ = 0;
  GLogFunc previous_;

  static void handle(const gchar*, GLogLevelFlags, const gchar*,
                     gpointer self) {
    ++static_cast<WarningCounter*>(self)->count_;
  }

 public:
  WarningCounter() : previous_(g_log_set_default_handler(handle, this)) {}
  ~WarningCounter() { g_log_set_default_handler(previous_, nullptr); }
  WarningCounter(const WarningCounter&) = delete;
  WarningCounter& operator=(const WarningCounter&) = delete;

  int count() const { return count_; }
};

template <typename T>
Result<> expectProperty(
    GstElement* element, const char* name, const std::type_identity_t<T>& want,
    std::source_location where = std::source_location::current()) {
  return propertyType(G_OBJECT(element), name, where)
      .and_then([&](GType type) -> Result<> {
        PropertyValue value(type);
        g_object_get_property(G_OBJECT(element), name, value.get());
        const T got = getValue<T>(value.get());
        if (got != want)
          return fail(std::format("'{}' is {}, expected {}", name,
                                  printable(got), printable(want)),
                      where);
        return {};
      });
}

// Deferred forms of set and expectProperty, to be run by ExpectedTuple
auto put(GstElement* e, const char* name, auto v,
         std::source_location where = std::source_location::current()) {
  return [=] { return set(e, name, v, where); };
}

template <typename T>
auto has(GstElement* e, const char* name, std::type_identity_t<T> want,
         std::source_location where = std::source_location::current()) {
  return [=] { return expectProperty<T>(e, name, want, where); };
}

// Every property tag on T's members must have produced a GObject property
template <typename T>
Result<> expectAllInstalled(GstElement* element) {
  static constexpr auto members = std::define_static_array(
      std::meta::members_of(^^T, std::meta::access_context::unchecked()));
  GObjectClass* klass = G_OBJECT_GET_CLASS(element);

  template for (constexpr auto member : members) {
    if constexpr (std::meta::is_nonstatic_data_member(member) ||
                  std::meta::is_function(member)) {
      template for (constexpr auto annotation : std::define_static_array(
                        std::meta::annotations_of(member))) {
        using Tag = [:std::meta::remove_cvref(std::meta::type_of(annotation)):];
        if (auto found = expect(g_object_class_find_property(
                                    klass, Tag::type::Name) != nullptr);
            !found)
          return found;
      }
    }
  }
  return {};
}

Result<Handle<GstElement>> make(
    const char* factory,
    std::source_location where = std::source_location::current()) {
  GstElement* element = gst_element_factory_make(factory, nullptr);
  if (!element) return fail(std::format("cannot make '{}'", factory), where);
  // Sink the floating reference so the handle owns it
  return Handle<GstElement>{GST_ELEMENT(gst_object_ref_sink(element))};
}

Result<Pipeline> parsePipeline(
    const char* description,
    std::source_location where = std::source_location::current()) {
  GError* raw = nullptr;
  Pipeline pipeline{gst_parse_launch(description, &raw)};
  Handle<GError, g_error_free> error{raw};
  if (error) return fail(error->message, where);
  if (!pipeline) return fail("gst_parse_launch returned null", where);
  return pipeline;
}

Result<Handle<GstBus>> busOf(
    GstElement* element,
    std::source_location where = std::source_location::current()) {
  Handle<GstBus> bus{gst_element_get_bus(element)};
  if (!bus) return fail("element has no bus", where);
  return bus;
}

Result<Handle<GstElement>> childOf(
    GstElement* bin, const char* name,
    std::source_location where = std::source_location::current()) {
  Handle<GstElement> child{gst_bin_get_by_name(GST_BIN(bin), name)};
  if (!child) return fail(std::format("no element '{}'", name), where);
  return child;
}

template <typename T>
Result<> registerElement(
    std::source_location where = std::source_location::current()) {
  if (!gst_element_register(nullptr, TransformWrapper<T>::Name, GST_RANK_NONE,
                            TransformWrapper<T>::getType()))
    return fail(
        std::format("cannot register '{}'",
                    static_cast<const char*>(TransformWrapper<T>::Name)),
        where);
  return {};
}

// Stops at the first element that fails to register
template <typename... Ts>
Result<> registerElements() {
  Result<> result;
  ((result = result.and_then([] { return registerElement<Ts>(); })), ...);
  return result;
}

// ------------------------------------------------------------
// Tests
// ------------------------------------------------------------

Result<> testArrayProperties(GstElement* e) {
  auto checked =
      ExpectedTuple(has<Ints>(e, "ids", {1, 2, 3}))
          .Append(has<Weights>(e, "weights", {0.25, 0.5, 0.25}))
          .Append(has<Names>(e, "names", {"a", "bc"}))
          .Append(has<Modes>(e, "modes", {Mode::off, Mode::fast}))
          .Append(has<Switches>(e, "switches", {}))
          // A vector may change length, including to empty
          .Append(put(e, "ids", Ints{4, 5, 6, 7}))
          .Append(has<Ints>(e, "ids", {4, 5, 6, 7}))
          .Append(put(e, "ids", Ints{}))
          .Append(has<Ints>(e, "ids", {}))
          .Append(put(e, "weights", Weights{0.0, 0.0, 1.0}))
          .Append(put(e, "names", Names{"x", "", "z"}))
          .Append(put(e, "modes", Modes{Mode::high_quality}))
          .Append(put(e, "switches", Switches{true, false, true}))
          .Append(has<Weights>(e, "weights", {0.0, 0.0, 1.0}))
          .Append(has<Names>(e, "names", {"x", "", "z"}))
          .Append(has<Modes>(e, "modes", {Mode::high_quality}))
          .Append(has<Switches>(e, "switches", {true, false, true}))
          // The gst-launch syntax
          .Append([e] -> Result<> {
            gst_util_set_object_arg(G_OBJECT(e), "ids", "<8, 9>");
            gst_util_set_object_arg(G_OBJECT(e), "modes", "<fast, off>");
            return {};
          })
          .Append(has<Ints>(e, "ids", {8, 9}))
          .Append(has<Modes>(e, "modes", {Mode::fast, Mode::off}));
  if (!checked) return std::unexpected(std::move(checked).error());

  // Rejected writes warn and leave the value alone
  WarningCounter warnings;
  auto rejected =
      ExpectedTuple(put(e, "weights", std::vector{0.5, 0.5}))  // too short
          .Append(put(e, "ids", Ints{1, 101}))  // element out of range
          .Append(has<Weights>(e, "weights", {0.0, 0.0, 1.0}))
          .Append(has<Ints>(e, "ids", {8, 9}));
  if (!rejected) return std::unexpected(std::move(rejected).error());
  return expect(warnings.count() == 2);
}

Result<> testProperties() {
  auto element = make("probe");
  if (!element) return std::unexpected(std::move(element).error());
  GstElement* e = element->get();
  auto checked =
      ExpectedTuple([e] { return expectAllInstalled<Probe>(e); })
          .Append(has<int>(e, "level", 7))
          .Append(has<bool>(e, "flag", true))
          .Append(has<std::int64_t>(e, "big", 3))
          .Append(has<std::uint8_t>(e, "small", 4))
          .Append(has<float>(e, "gain", 1.f))
          .Append(has<std::string>(e, "label", "hello"))
          .Append(has<Mode>(e, "mode", Mode::fast))
          .Append(has<Channels>(e, "channels", Channels::red | Channels::blue))
          .Append(has<unsigned>(e, "bare", 0))
          .Append(has<int>(e, "scale", 2))
          .Append(put(e, "level", 50))
          .Append(put(e, "flag", false))
          .Append(put(e, "big", std::int64_t{1} << 35))
          .Append(put(e, "small", std::uint8_t{9}))
          .Append(put(e, "gain", 1.5f))
          .Append(put(e, "label", "bye"))
          .Append(put(e, "channels", Channels::green))
          .Append(has<Channels>(e, "channels", Channels::green))
          .Append([e] -> Result<> {
            gst_util_set_object_arg(G_OBJECT(e), "channels", "red+green");
            return {};
          })
          .Append(put(e, "bare", 12u))
          .Append(put(e, "scale", 5))
          .Append(put(e, "secret", "s3"))
          .Append([e] -> Result<> {
            gst_util_set_object_arg(G_OBJECT(e), "mode", "high-quality");
            return {};
          })
          .Append(has<int>(e, "level", 50))
          .Append(has<bool>(e, "flag", false))
          .Append(has<std::int64_t>(e, "big", std::int64_t{1} << 35))
          .Append(has<std::uint8_t>(e, "small", 9))
          .Append(has<float>(e, "gain", 1.5f))
          .Append(has<std::string>(e, "label", "bye"))
          .Append(has<Mode>(e, "mode", Mode::high_quality))
          .Append(has<Channels>(e, "channels", Channels::red | Channels::green))
          .Append(has<unsigned>(e, "bare", 12))
          .Append(has<int>(e, "scale", 5))
          .Append(has<std::string>(e, "echo", "s3"));
  if (!checked) return std::unexpected(std::move(checked).error());

  if (auto ok = testArrayProperties(e); !ok) return ok;

  element->reset();
  return expect(destroyed == 1);
}

Result<> testPipeline() {
  using namespace std::chrono;
  auto pipeline = parsePipeline(
      "videotestsrc num-buffers=3 ! probe name=p ! empty ! fakesink");
  if (!pipeline) return std::unexpected(std::move(pipeline).error());
  GstElement* p = pipeline->get();

  auto parts = ExpectedTuple([p] { return busOf(p); }).Append([p] {
    return childOf(p, "p");
  });
  if (!parts) return std::unexpected(std::move(parts).error());
  auto& [bus, probe] = *parts;

  if (auto ok = expect(gst_element_set_state(p, GST_STATE_PLAYING) !=
                       GST_STATE_CHANGE_FAILURE);
      !ok)
    return ok;

  Handle<GstMessage, gst_message_unref> message{gst_bus_timed_pop_filtered(
      bus.get(), nanoseconds{10s}.count(),
      static_cast<GstMessageType>(GST_MESSAGE_EOS | GST_MESSAGE_ERROR))};
  if (auto ok =
          expect(message && GST_MESSAGE_TYPE(message.get()) == GST_MESSAGE_EOS);
      !ok)
    return ok;

  if (auto ok = expectProperty<std::uint64_t>(probe.get(), "frames", 3); !ok)
    return ok;
  if (auto ok = expect(buffers == 3); !ok) return ok;

  probe.reset();
  message.reset();    // holds a reference to the pipeline
  pipeline->reset();  // sets the state to NULL first
  return expect(destroyed == 2);
}

}  // namespace

int main(int argc, char** argv) {
  gst_init(&argc, &argv);

  const auto result = registerElements<Probe, Empty>()
                          .and_then(testProperties)
                          .and_then(testPipeline);
  if (!result) {
    const auto& [what, where] = result.error();
    std::println(std::cerr, "FAIL {}:{}: {}", where.file_name(), where.line(),
                 what);
    return EXIT_FAILURE;
  }
  std::println("ALL PASSED");
}
