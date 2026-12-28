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

#include <gst/base/gstbasetransform.h>
#include <concepts>
#include <glib-object.h>

export module GstUtils26:TransformConcepts;

export namespace GstUtils26 {

// transform_caps
template <typename T>
concept ImplementsTransformCaps = requires(T* ptr, GstPadDirection direction,
                                           GstCaps* caps, GstCaps* filter) {
  { ptr->transform_caps(direction, caps, filter) } -> std::same_as<GstCaps*>;
};

// fixate_caps
template <typename T>
concept ImplementsFixateCaps = requires(T* ptr, GstPadDirection direction,
                                        GstCaps* caps, GstCaps* othercaps) {
  { ptr->fixate_caps(direction, caps, othercaps) } -> std::same_as<GstCaps*>;
};

// accept_caps
template <typename T>
concept ImplementsAcceptCaps =
    requires(T* ptr, GstPadDirection direction, GstCaps* caps) {
      { ptr->accept_caps(direction, caps) } -> std::same_as<gboolean>;
    };

// set_caps
template <typename T>
concept ImplementsSetCaps =
    requires(T* ptr, GstCaps* incaps, GstCaps* outcaps) {
      { ptr->set_caps(incaps, outcaps) } -> std::same_as<gboolean>;
    };

// query
template <typename T>
concept ImplementsQuery =
    requires(T* ptr, GstPadDirection direction, GstQuery* query) {
      { ptr->query(direction, query) } -> std::same_as<gboolean>;
    };

// decide_allocation
template <typename T>
concept ImplementsDecideAllocation = requires(T* ptr, GstQuery* query) {
  { ptr->decide_allocation(query) } -> std::same_as<gboolean>;
};

// filter_meta
template <typename T>
concept ImplementsFilterMeta =
    requires(T* ptr, GstQuery* query, GType api, const GstStructure* params) {
      { ptr->filter_meta(query, api, params) } -> std::same_as<gboolean>;
    };

// propose_allocation
template <typename T>
concept ImplementsProposeAllocation =
    requires(T* ptr, GstQuery* decide_query, GstQuery* query) {
      {
        ptr->propose_allocation(decide_query, query)
      } -> std::same_as<gboolean>;
    };

// transform_size
template <typename T>
concept ImplementsTransformSize =
    requires(T* ptr, GstPadDirection direction, GstCaps* caps, gsize size,
             GstCaps* othercaps, gsize* othersize) {
      {
        ptr->transform_size(direction, caps, size, othercaps, othersize)
      } -> std::same_as<gboolean>;
    };

// get_unit_size
template <typename T>
concept ImplementsGetUnitSize = requires(T* ptr, GstCaps* caps, gsize* size) {
  { ptr->get_unit_size(caps, size) } -> std::same_as<gboolean>;
};

// start
template <typename T>
concept ImplementsStart = requires(T* ptr) {
  { ptr->start() } -> std::same_as<gboolean>;
};

// stop
template <typename T>
concept ImplementsStop = requires(T* ptr) {
  { ptr->stop() } -> std::same_as<gboolean>;
};

// sink_event
template <typename T>
concept ImplementsSinkEvent = requires(T* ptr, GstEvent* event) {
  { ptr->sink_event(event) } -> std::same_as<gboolean>;
};

// src_event
template <typename T>
concept ImplementsSrcEvent = requires(T* ptr, GstEvent* event) {
  { ptr->src_event(event) } -> std::same_as<gboolean>;
};

// prepare_output_buffer
template <typename T>
concept ImplementsPrepareOutputBuffer =
    requires(T* ptr, GstBuffer* input, GstBuffer** outbuf) {
      {
        ptr->prepare_output_buffer(input, outbuf)
      } -> std::same_as<GstFlowReturn>;
    };

// copy_metadata
template <typename T>
concept ImplementsCopyMetadata =
    requires(T* ptr, GstBuffer* input, GstBuffer* outbuf) {
      { ptr->copy_metadata(input, outbuf) } -> std::same_as<gboolean>;
    };

// transform_meta
template <typename T>
concept ImplementsTransformMeta =
    requires(T* ptr, GstBuffer* outbuf, GstMeta* meta, GstBuffer* inbuf) {
      { ptr->transform_meta(outbuf, meta, inbuf) } -> std::same_as<gboolean>;
    };

// before_transform
template <typename T>
concept ImplementsBeforeTransform = requires(T* ptr, GstBuffer* buffer) {
  { ptr->before_transform(buffer) } -> std::same_as<void>;
};

// transform
template <typename T>
concept ImplementsTransform =
    requires(T* ptr, GstBuffer* inbuf, GstBuffer* outbuf) {
      { ptr->transform(inbuf, outbuf) } -> std::same_as<GstFlowReturn>;
    };

// transform_ip
template <typename T>
concept ImplementsTransformIp = requires(T* ptr, GstBuffer* buf) {
  { ptr->transform_ip(buf) } -> std::same_as<GstFlowReturn>;
};

// submit_input_buffer
template <typename T>
concept ImplementsSubmitInputBuffer =
    requires(T* ptr, gboolean is_discont, GstBuffer* input) {
      {
        ptr->submit_input_buffer(is_discont, input)
      } -> std::same_as<GstFlowReturn>;
    };

// generate_output
template <typename T>
concept ImplementsGenerateOutput = requires(T* ptr, GstBuffer** outbuf) {
  { ptr->generate_output(outbuf) } -> std::same_as<GstFlowReturn>;
};

}  // namespace GstUtils26
