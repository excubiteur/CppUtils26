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

#include <GstUtils26/TransformCommon.h>
#include <MetaUtils26/FixedString.h>
#include <MetaUtils26/Property.h>

#include <cstddef>

namespace GstUtils26 {

using MetaUtils26::Getter;
using MetaUtils26::GetterSetter;
using MetaUtils26::Setter;
using MetaUtils26::SetterOnly;

template <std::size_t N1, std::size_t N2, std::size_t N3, std::size_t N4>
struct TransformDesc {
  MetaUtils26::FixedString<N1> LongName;
  MetaUtils26::FixedString<N2> Classification;
  MetaUtils26::FixedString<N3> Description;
  MetaUtils26::FixedString<N4> Author;
};

template <std::size_t N1, std::size_t N2, std::size_t N3, std::size_t N4>
TransformDesc(const char (&)[N1], const char (&)[N2], const char (&)[N3],
              const char (&)[N4]) -> TransformDesc<N1, N2, N3, N4>;

template <typename T, MetaUtils26::FixedString name, auto desc,
          MetaUtils26::FixedString sink_caps = "ANY",
          MetaUtils26::FixedString src_caps = "ANY">
class TransformBase {
 private:
  GstBaseTransform* getParent() {
    return &reinterpret_cast<TransformContainer<T>*>(
                reinterpret_cast<char*>(this) -
                offsetof(TransformContainer<T>, transform))
                ->parent;
  }

  const GstBaseTransform* getParent() const {
    return &reinterpret_cast<const TransformContainer<T>*>(
                reinterpret_cast<const char*>(this) -
                offsetof(TransformContainer<T>, transform))
                ->parent;
  }

 public:
  static constexpr auto Name = name;
  static constexpr auto Desc = desc;
  static constexpr auto SinkCaps = sink_caps;
  static constexpr auto SrcCaps = src_caps;

  // ------------------------------------------------------------
  // Allocation
  // ------------------------------------------------------------

  void get_allocator(GstAllocator** allocator, GstAllocationParams* params) {
    gst_base_transform_get_allocator(getParent(), allocator, params);
  }

  GstBufferPool* get_buffer_pool() {
    return gst_base_transform_get_buffer_pool(getParent());
  }

  gboolean set_allocator(GstBufferPool* pool, GstAllocator* allocator,
                         const GstAllocationParams* params, GstQuery* query) {
    return gst_base_transform_set_allocator(getParent(), pool, allocator,
                                            params, query);
  }

  // ------------------------------------------------------------
  // Transform configuration
  // ------------------------------------------------------------

  gboolean is_in_place() const {
    return gst_base_transform_is_in_place(
        const_cast<GstBaseTransform*>(getParent()));
  }

  gboolean is_passthrough() const {
    return gst_base_transform_is_passthrough(
        const_cast<GstBaseTransform*>(getParent()));
  }

  gboolean is_qos_enabled() const {
    return gst_base_transform_is_qos_enabled(
        const_cast<GstBaseTransform*>(getParent()));
  }

  void set_in_place(gboolean in_place) {
    gst_base_transform_set_in_place(getParent(), in_place);
  }

  void set_passthrough(gboolean passthrough) {
    gst_base_transform_set_passthrough(getParent(), passthrough);
  }

  void set_prefer_passthrough(gboolean prefer_passthrough) {
    gst_base_transform_set_prefer_passthrough(getParent(), prefer_passthrough);
  }

  void set_gap_aware(gboolean gap_aware) {
    gst_base_transform_set_gap_aware(getParent(), gap_aware);
  }

  void set_qos_enabled(gboolean enabled) {
    gst_base_transform_set_qos_enabled(getParent(), enabled);
  }

  // ------------------------------------------------------------
  // Negotiation
  // ------------------------------------------------------------

  void reconfigure() { gst_base_transform_reconfigure(getParent()); }

  void reconfigure_sink() { gst_base_transform_reconfigure_sink(getParent()); }

  void reconfigure_src() { gst_base_transform_reconfigure_src(getParent()); }

  gboolean update_src_caps(GstCaps* updated_caps) {
    return gst_base_transform_update_src_caps(getParent(), updated_caps);
  }

  // ------------------------------------------------------------
  // QoS
  // ------------------------------------------------------------

  void update_qos(gdouble proportion, GstClockTimeDiff diff,
                  GstClockTime timestamp) {
    gst_base_transform_update_qos(getParent(), proportion, diff, timestamp);
  }

  // ------------------------------------------------------------
  // Convenience accessors
  // ------------------------------------------------------------

  GstBaseTransform* gst() { return getParent(); }

  const GstBaseTransform* gst() const { return getParent(); }

  GstElement* element() { return GST_ELEMENT(getParent()); }

  GstPad* sink_pad() { return GST_BASE_TRANSFORM_SINK_PAD(getParent()); }

  GstPad* src_pad() { return GST_BASE_TRANSFORM_SRC_PAD(getParent()); }
};

}  // namespace GstUtils26