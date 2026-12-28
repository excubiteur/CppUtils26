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
#include <boost/mp11.hpp>
#include <gst/base/gstbasetransform.h>

export module GstUtils26:TransformWrapper;

import std;
import :Guard;
import :PropDesc;
import :TransformCommon;
import :TransformConcepts;
import :Value;
export import MetaUtils26;

// Not exported: invisible to importers.
namespace GstUtils26 {

namespace Private {
consteval bool declaresFunction(std::meta::info type, std::string_view name) {
  using namespace std::meta;
  for (info m : members_of(type, access_context::unchecked()))
    if ((is_function(m) || is_function_template(m)) && has_identifier(m) &&
        identifier_of(m) == name)
      return true;
  return false;
}
}  // namespace Private

}  // namespace GstUtils26

export namespace GstUtils26 {

// A function with a vfunc's name but the wrong signature (or access) would
// otherwise be silently ignored.
#define GSTUTILS26_CHECK(fn, Concept)                                  \
  static_assert(!Private::declaresFunction(^^T, #fn) || Concept<T>,     \
                #fn " is declared but is private or has the wrong signature")

template <typename T>
class TransformWrapper {
  using PropList = MetaUtils26::Properties<T>;

  static_assert(alignof(T) <= 2 * sizeof(void*),
                "GObject instances cannot hold over-aligned types");

  GSTUTILS26_CHECK(transform_caps, ImplementsTransformCaps);
  GSTUTILS26_CHECK(fixate_caps, ImplementsFixateCaps);
  GSTUTILS26_CHECK(accept_caps, ImplementsAcceptCaps);
  GSTUTILS26_CHECK(set_caps, ImplementsSetCaps);
  GSTUTILS26_CHECK(query, ImplementsQuery);
  GSTUTILS26_CHECK(decide_allocation, ImplementsDecideAllocation);
  GSTUTILS26_CHECK(filter_meta, ImplementsFilterMeta);
  GSTUTILS26_CHECK(propose_allocation, ImplementsProposeAllocation);
  GSTUTILS26_CHECK(transform_size, ImplementsTransformSize);
  GSTUTILS26_CHECK(get_unit_size, ImplementsGetUnitSize);
  GSTUTILS26_CHECK(start, ImplementsStart);
  GSTUTILS26_CHECK(stop, ImplementsStop);
  GSTUTILS26_CHECK(sink_event, ImplementsSinkEvent);
  GSTUTILS26_CHECK(src_event, ImplementsSrcEvent);
  GSTUTILS26_CHECK(prepare_output_buffer, ImplementsPrepareOutputBuffer);
  GSTUTILS26_CHECK(copy_metadata, ImplementsCopyMetadata);
  GSTUTILS26_CHECK(transform_meta, ImplementsTransformMeta);
  GSTUTILS26_CHECK(before_transform, ImplementsBeforeTransform);
  GSTUTILS26_CHECK(transform, ImplementsTransform);
  GSTUTILS26_CHECK(transform_ip, ImplementsTransformIp);
  GSTUTILS26_CHECK(submit_input_buffer, ImplementsSubmitInputBuffer);
  GSTUTILS26_CHECK(generate_output, ImplementsGenerateOutput);

  struct TransformClass {
    GstBaseTransformClass parent;
  };

  static void classInit(GstBaseTransformClass* klass) {
    overrideBaseTransformFunctions(klass);

    GstElementClass* element_class = GST_ELEMENT_CLASS(klass);

    GstCaps* sink_caps = gst_caps_from_string(T::SinkCaps);
    GstCaps* src_caps = gst_caps_from_string(T::SrcCaps);

    GstPadTemplate* sink_template =
        gst_pad_template_new("sink", GST_PAD_SINK, GST_PAD_ALWAYS, sink_caps);

    GstPadTemplate* src_template =
        gst_pad_template_new("src", GST_PAD_SRC, GST_PAD_ALWAYS, src_caps);

    gst_element_class_add_pad_template(element_class, sink_template);
    gst_element_class_add_pad_template(element_class, src_template);

    gst_caps_unref(sink_caps);
    gst_caps_unref(src_caps);
  }

  static void init(TransformContainer<T>* transforParent) {
    void* transform = &transforParent->transform;
    // Apply default constructor using placement new
    applyDefaults(*new (transform) T());
  }

  inline static void (*parentFinalize)(GObject* object) = nullptr;
  static void deinit(GObject* object) {
    // Destroy T first: the parent's finalize chain frees the instance memory.
    getTransformPtr(object)->~T();
    parentFinalize(object);
  }

  static void applyDefaults(T& self) {
    PropList::DoForEach([&]<typename P>(P) {
      if constexpr (requires { P::info.defaultValue; }) {
        using Def = typename P::Def;
        const auto value =
            defaultAs<typename Def::type>(P::info.defaultValue);
        // Assign read-only data members too, not only settable properties.
        if constexpr (requires { Def::get(self) = value; })
          Def::get(self) = value;
        else if constexpr (Def::writable)
          Def::set(self, value);
      }
    });
  }

 public:
  using TransformType = T;

  static constexpr auto Name = TransformType::Name;
  static constexpr auto Desc = TransformType::Desc;
  static constexpr guint Rank = TransformType::Rank;

  static GType getType() {
    // C++11 guarantees thread safety
    static GType g_define_type_id = g_type_register_static_simple(
        (gst_base_transform_get_type()),
        g_intern_static_string(TransformType::TypeName), sizeof(TransformClass),
        (GClassInitFunc)(void (*)(void))&classInit,
        sizeof(TransformContainer<T>), (GInstanceInitFunc)(void (*)(void))init,
        (GTypeFlags)0);
    return g_define_type_id;
  }

  static T* getTransformPtr(GstBaseTransform* base) {
    return &reinterpret_cast<TransformContainer<T>*>(base)->transform;
  }

  static T* getTransformPtr(GObject* base) {
    return &reinterpret_cast<TransformContainer<T>*>(base)->transform;
  }

  static void getProperty(GObject* object, guint prop_id, GValue* value,
                          GParamSpec* pspec) {
    PropList::WithRuntimeIndex(prop_id - 1, [&]<typename P>(P) {
      if constexpr (P::Def::readable)
        GAny{value} = P::Def::get(*getTransformPtr(object));
    });
  }

  static void setProperty(GObject* object, guint prop_id, const GValue* value,
                          GParamSpec* pspec) {
    PropList::WithRuntimeIndex(prop_id - 1, [&]<typename P>(P) {
      using Def = typename P::Def;
      if constexpr (Def::writable) {
        if constexpr (StdArray<typename Def::type>) {
          constexpr std::size_t size = std::tuple_size_v<typename Def::type>;
          if (gst_value_array_get_size(value) != size) {
            g_warning("%s", std::format("property '{}' needs exactly {} "
                                        "elements, got {}",
                                        P::Name, size,
                                        gst_value_array_get_size(value))
                                .c_str());
            return;
          }
        }
        Def::set(*getTransformPtr(object),
                 GAnyConst{value}.template get<typename Def::type>());
      }
    });
  }

  static void installProperties(GObjectClass* klass) {
    if constexpr (!PropList::empty) {
      klass->get_property = getProperty;
      klass->set_property = setProperty;

      PropList::DoForEachWithIndex([&]<typename I, typename Id>(I, Id) {
        using P = typename Id::type;
        using Def = typename P::Def;

        static constexpr GParamFlags flags = [] {
          guint bits = (Def::readable ? G_PARAM_READABLE : 0) |
                       (Def::writable ? G_PARAM_WRITABLE : 0);
          // Anything else is opted into through the property's descriptor
          if constexpr (requires { P::info.flags; }) bits |= P::info.flags;
          return static_cast<GParamFlags>(bits);
        }();

        // CONSTRUCT would overwrite the default with an empty array
        static_assert(!ArrayProperty<typename Def::type> ||
                          !(flags & G_PARAM_CONSTRUCT),
                      "array properties cannot be G_PARAM_CONSTRUCT");

        g_object_class_install_property(
            klass, I::value + 1,
            paramSpec<typename Def::type, P::info>(P::Name, flags));
      });
    }
  }

  // transform_caps
  static GstCaps* wrap_transform_caps(GstBaseTransform* base,
                                      GstPadDirection direction, GstCaps* caps,
                                      GstCaps* filter)
    requires ImplementsTransformCaps<TransformType>
  {
    return guarded<GstCaps*>(GST_ELEMENT(base), gst_caps_new_empty(), [&] {
      return getTransformPtr(base)->transform_caps(direction, caps, filter);
    });
  }

  // fixate_caps
  static GstCaps* wrap_fixate_caps(GstBaseTransform* base,
                                   GstPadDirection direction, GstCaps* caps,
                                   GstCaps* othercaps)
    requires ImplementsFixateCaps<TransformType>
  {
    return guarded<GstCaps*>(GST_ELEMENT(base), nullptr, [&] {
      return getTransformPtr(base)->fixate_caps(direction, caps, othercaps);
    });
  }

  // accept_caps
  static gboolean wrap_accept_caps(GstBaseTransform* base,
                                   GstPadDirection direction, GstCaps* caps)
    requires ImplementsAcceptCaps<TransformType>
  {
    return guarded<gboolean>(GST_ELEMENT(base), FALSE, [&] {
      return getTransformPtr(base)->accept_caps(direction, caps);
    });
  }

  // set_caps
  static gboolean wrap_set_caps(GstBaseTransform* base, GstCaps* incaps,
                                GstCaps* outcaps)
    requires ImplementsSetCaps<TransformType>
  {
    return guarded<gboolean>(GST_ELEMENT(base), FALSE, [&] {
      return getTransformPtr(base)->set_caps(incaps, outcaps);
    });
  }

  // query
  static gboolean wrap_query(GstBaseTransform* base, GstPadDirection direction,
                             GstQuery* query)
    requires ImplementsQuery<TransformType>
  {
    return guarded<gboolean>(GST_ELEMENT(base), FALSE, [&] {
      return getTransformPtr(base)->query(direction, query);
    });
  }

  // decide_allocation
  static gboolean wrap_decide_allocation(GstBaseTransform* base,
                                         GstQuery* query)
    requires ImplementsDecideAllocation<TransformType>
  {
    return guarded<gboolean>(GST_ELEMENT(base), FALSE, [&] {
      return getTransformPtr(base)->decide_allocation(query);
    });
  }

  // filter_meta
  static gboolean wrap_filter_meta(GstBaseTransform* base, GstQuery* query,
                                   GType api, const GstStructure* params)
    requires ImplementsFilterMeta<TransformType>
  {
    return guarded<gboolean>(GST_ELEMENT(base), FALSE, [&] {
      return getTransformPtr(base)->filter_meta(query, api, params);
    });
  }

  // propose_allocation
  static gboolean wrap_propose_allocation(GstBaseTransform* base,
                                          GstQuery* decide_query,
                                          GstQuery* query)
    requires ImplementsProposeAllocation<TransformType>
  {
    return guarded<gboolean>(GST_ELEMENT(base), FALSE, [&] {
      return getTransformPtr(base)->propose_allocation(decide_query, query);
    });
  }

  // transform_size
  static gboolean wrap_transform_size(GstBaseTransform* base,
                                      GstPadDirection direction, GstCaps* caps,
                                      gsize size, GstCaps* othercaps,
                                      gsize* othersize)
    requires ImplementsTransformSize<TransformType>
  {
    return guarded<gboolean>(GST_ELEMENT(base), FALSE, [&] {
      return getTransformPtr(base)->transform_size(direction, caps, size,
                                                 othercaps, othersize);
    });
  }

  // get_unit_size
  static gboolean wrap_get_unit_size(GstBaseTransform* base, GstCaps* caps,
                                     gsize* size)
    requires ImplementsGetUnitSize<TransformType>
  {
    return guarded<gboolean>(GST_ELEMENT(base), FALSE, [&] {
      return getTransformPtr(base)->get_unit_size(caps, size);
    });
  }

  // start
  static gboolean wrap_start(GstBaseTransform* base)
    requires ImplementsStart<TransformType>
  {
    return guarded<gboolean>(GST_ELEMENT(base), FALSE, [&] {
      return getTransformPtr(base)->start();
    });
  }

  // stop
  static gboolean wrap_stop(GstBaseTransform* base)
    requires ImplementsStop<TransformType>
  {
    return guarded<gboolean>(GST_ELEMENT(base), FALSE, [&] {
      return getTransformPtr(base)->stop();
    });
  }

  // sink_event
  static gboolean wrap_sink_event(GstBaseTransform* base, GstEvent* event)
    requires ImplementsSinkEvent<TransformType>
  {
    return guarded<gboolean>(GST_ELEMENT(base), FALSE, [&] {
      return getTransformPtr(base)->sink_event(event);
    });
  }

  // src_event
  static gboolean wrap_src_event(GstBaseTransform* base, GstEvent* event)
    requires ImplementsSrcEvent<TransformType>
  {
    return guarded<gboolean>(GST_ELEMENT(base), FALSE, [&] {
      return getTransformPtr(base)->src_event(event);
    });
  }

  // prepare_output_buffer
  static GstFlowReturn wrap_prepare_output_buffer(GstBaseTransform* base,
                                                  GstBuffer* input,
                                                  GstBuffer** outbuf)
    requires ImplementsPrepareOutputBuffer<TransformType>
  {
    return guarded<GstFlowReturn>(GST_ELEMENT(base), GST_FLOW_ERROR, [&] {
      return getTransformPtr(base)->prepare_output_buffer(input, outbuf);
    });
  }

  // copy_metadata
  static gboolean wrap_copy_metadata(GstBaseTransform* base, GstBuffer* input,
                                     GstBuffer* outbuf)
    requires ImplementsCopyMetadata<TransformType>
  {
    return guarded<gboolean>(GST_ELEMENT(base), FALSE, [&] {
      return getTransformPtr(base)->copy_metadata(input, outbuf);
    });
  }

  // transform_meta
  static gboolean wrap_transform_meta(GstBaseTransform* base, GstBuffer* outbuf,
                                      GstMeta* meta, GstBuffer* inbuf)
    requires ImplementsTransformMeta<TransformType>
  {
    return guarded<gboolean>(GST_ELEMENT(base), FALSE, [&] {
      return getTransformPtr(base)->transform_meta(outbuf, meta, inbuf);
    });
  }

  // before_transform
  static void wrap_before_transform(GstBaseTransform* base, GstBuffer* buffer)
    requires ImplementsBeforeTransform<TransformType>
  {
    guarded(GST_ELEMENT(base), false, [&] {
      getTransformPtr(base)->before_transform(buffer);
      return true;
    });
  }

  // transform
  static GstFlowReturn wrap_transform(GstBaseTransform* base, GstBuffer* inbuf,
                                      GstBuffer* outbuf)
    requires ImplementsTransform<TransformType>
  {
    return guarded<GstFlowReturn>(GST_ELEMENT(base), GST_FLOW_ERROR, [&] {
      return getTransformPtr(base)->transform(inbuf, outbuf);
    });
  }

  // transform_ip
  static GstFlowReturn wrap_transform_ip(GstBaseTransform* base,
                                         GstBuffer* buffer)
    requires ImplementsTransformIp<TransformType>
  {
    return guarded<GstFlowReturn>(GST_ELEMENT(base), GST_FLOW_ERROR, [&] {
      return getTransformPtr(base)->transform_ip(buffer);
    });
  }

  // submit_input_buffer
  static GstFlowReturn wrap_submit_input_buffer(GstBaseTransform* base,
                                                gboolean is_discont,
                                                GstBuffer* input)
    requires ImplementsSubmitInputBuffer<TransformType>
  {
    return guarded<GstFlowReturn>(GST_ELEMENT(base), GST_FLOW_ERROR, [&] {
      return getTransformPtr(base)->submit_input_buffer(is_discont, input);
    });
  }

  // generate_output
  static GstFlowReturn wrap_generate_output(GstBaseTransform* base,
                                            GstBuffer** outbuf)
    requires ImplementsGenerateOutput<TransformType>
  {
    return guarded<GstFlowReturn>(GST_ELEMENT(base), GST_FLOW_ERROR, [&] {
      return getTransformPtr(base)->generate_output(outbuf);
    });
  }

  static void setMetaData(GstElementClass* klass) {
    gst_element_class_set_metadata(klass, Desc.longName, Desc.classification,
                                   Desc.description, Desc.author);
  }

  static void overrideBaseTransformFunctions(GstBaseTransformClass* klass) {
    // Destructor
    GObjectClass* objClass = G_OBJECT_CLASS(klass);
    parentFinalize = objClass->finalize;
    objClass->finalize = &deinit;

    setMetaData((GstElementClass*)objClass);

    installProperties(objClass);

    if constexpr (ImplementsTransformCaps<TransformType>)
      klass->transform_caps = &wrap_transform_caps;

    if constexpr (ImplementsFixateCaps<TransformType>)
      klass->fixate_caps = &wrap_fixate_caps;

    if constexpr (ImplementsAcceptCaps<TransformType>)
      klass->accept_caps = &wrap_accept_caps;

    if constexpr (ImplementsSetCaps<TransformType>)
      klass->set_caps = &wrap_set_caps;

    if constexpr (ImplementsQuery<TransformType>) klass->query = &wrap_query;

    if constexpr (ImplementsDecideAllocation<TransformType>)
      klass->decide_allocation = &wrap_decide_allocation;

    if constexpr (ImplementsFilterMeta<TransformType>)
      klass->filter_meta = &wrap_filter_meta;

    if constexpr (ImplementsProposeAllocation<TransformType>)
      klass->propose_allocation = &wrap_propose_allocation;

    if constexpr (ImplementsTransformSize<TransformType>)
      klass->transform_size = &wrap_transform_size;

    if constexpr (ImplementsGetUnitSize<TransformType>)
      klass->get_unit_size = &wrap_get_unit_size;

    if constexpr (ImplementsStart<TransformType>) klass->start = &wrap_start;

    if constexpr (ImplementsStop<TransformType>) klass->stop = &wrap_stop;

    if constexpr (ImplementsSinkEvent<TransformType>)
      klass->sink_event = &wrap_sink_event;

    if constexpr (ImplementsSrcEvent<TransformType>)
      klass->src_event = &wrap_src_event;

    if constexpr (ImplementsPrepareOutputBuffer<TransformType>)
      klass->prepare_output_buffer = &wrap_prepare_output_buffer;

    if constexpr (ImplementsCopyMetadata<TransformType>)
      klass->copy_metadata = &wrap_copy_metadata;

    if constexpr (ImplementsTransformMeta<TransformType>)
      klass->transform_meta = &wrap_transform_meta;

    if constexpr (ImplementsBeforeTransform<TransformType>)
      klass->before_transform = &wrap_before_transform;

    if constexpr (ImplementsTransform<TransformType>)
      klass->transform = &wrap_transform;

    if constexpr (ImplementsTransformIp<TransformType>)
      klass->transform_ip = &wrap_transform_ip;

    if constexpr (ImplementsSubmitInputBuffer<TransformType>)
      klass->submit_input_buffer = &wrap_submit_input_buffer;

    if constexpr (ImplementsGenerateOutput<TransformType>)
      klass->generate_output = &wrap_generate_output;
  }
};

}  // namespace GstUtils26
