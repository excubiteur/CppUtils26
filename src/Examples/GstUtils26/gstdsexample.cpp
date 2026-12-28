/**
 * Copyright (c) 2017-2019, NVIDIA CORPORATION.  All rights reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 */

// Based on
// https://github.com/NVIDIA/DeepStream/tree/main/src/gst-plugins/gst-dsexample

// Rewritten on GstUtils26

#include <GstUtils26/PluginExport.h>
#include <cuda_runtime.h>
#include <gst/gst.h>
#include <gst/video/video.h>

#include "gstnvdsmeta.h"
#include "nvbufsurface.h"

import std;
import GstUtils26;
import MetaUtils26;
import NvUtils26.DeepStream;

using namespace GstUtils26;
using ImageUtils26::Box;
using ImageUtils26::Height;
using ImageUtils26::Width;
using NvUtils26::BatchIndex;

GST_DEBUG_CATEGORY_STATIC(gst_dsexample_debug);
#define GST_CAT_DEFAULT gst_dsexample_debug

namespace {

// Smaller objects cause hardware scaling issues
constexpr Width MinObjectWidth{16};
constexpr Height MinObjectHeight{16};

struct Detection {
  Box box;  // in the preprocessed image
  std::string label;
};

// Stand-in for the real detector or classifier: fakes its results
std::vector<Detection> detect(const NvUtils26::RoiPreprocessor::Image& image,
                              bool fullFrame) {
  using namespace ImageUtils26;
  const float w = image.width().value, h = image.height().value;
  const BoxWidth boxWidth{w / 8};
  const BoxHeight boxHeight{h / 8};
  const Box first{BoxLeft{w / 8}, BoxTop{h / 8}, boxWidth, boxHeight};
  if (!fullFrame) return {{first, "Obj_label"}};
  return {{first, "Obj0"},
          {{BoxLeft{w / 2}, BoxTop{h / 2}, boxWidth, boxHeight}, "Obj1"}};
}

bool ok(const std::expected<void, std::string>& result, std::string_view what,
        std::source_location where = std::source_location::current()) {
  if (result) return true;
  GST_ERROR("%.*s: %s (%s:%u)", static_cast<int>(what.size()), what.data(),
            result.error().c_str(), where.file_name(),
            static_cast<unsigned>(where.line()));
  return false;
}

// Sink and source pads accept the same
constexpr auto DsCaps = RawVideoCaps<MemoryFeature::NVMM, VideoFormat::NV12,
                                     VideoFormat::RGBA, VideoFormat::I420>;

class DsExample
    : public TransformBase<
          DsExample, "dsexample",
          TransformDesc{
              LongName{"DsExample plugin"}, Classification{"DsExample Plugin"},
              Description{"Process a 3rdparty example algorithm on objects / "
                          "full frame"},
              Author{"NVIDIA Corporation. Post on Deepstream for Tesla forum "
                     "for any queries @ "
                     "https://devtalk.nvidia.com/default/board/209/"}},
          DsCaps, DsCaps> {
  // ---- properties: declaration, range and default in one place ----
  [[= GetterSetter<"unique-id",
                   NumericPropDesc{
                       Nick{"Unique ID"},
                       Blurb{
                           "Unique ID for the element. Can be used to identify "
                           "output of the element"},
                       0u, G_MAXUINT, 15u}>]] unsigned uniqueId_;

  [[= GetterSetter<"processing-width",
                   NumericPropDesc{
                       Nick{"Processing Width"},
                       Blurb{"Width of the input buffer to algorithm"}, 1,
                       int{G_MAXUINT16}, 640, GST_PARAM_MUTABLE_READY}>]] int
      width_;

  [[= GetterSetter<"processing-height",
                   NumericPropDesc{
                       Nick{"Processing Height"},
                       Blurb{"Height of the input buffer to algorithm"}, 1,
                       int{G_MAXUINT16}, 480, GST_PARAM_MUTABLE_READY}>]] int
      height_;

  [[= GetterSetter<"full-frame",
                   PropDesc{
                       Nick{"Full frame"},
                       Blurb{"Enable to process full frame or disable to "
                             "process objects detected by primary detector"},
                       true}>]] bool fullFrame_;

  [[= GetterSetter<"gpu-id", NumericPropDesc{
                                 Nick{"Set GPU Device ID"},
                                 Blurb{"Set GPU Device ID"}, 0u, G_MAXUINT, 0u,
                                 GST_PARAM_MUTABLE_READY}>]] unsigned gpuId_;

  std::optional<NvUtils26::RoiPreprocessor> preprocessor_;

  std::uint64_t frameNum_ = 0;

 public:
  static constexpr guint Rank = GST_RANK_PRIMARY;
  static constexpr const char* TypeName = "GstDsExample";

  DsExample() {
    [[maybe_unused]] static const bool once = [] {
      GST_DEBUG_CATEGORY_INIT(gst_dsexample_debug, Name, 0, "dsexample plugin");
      g_setenv("DS_NEW_BUFAPI", "1", TRUE);
      return true;
    }();
    // Only metadata changes, but transform_ip must still be called
    set_in_place(TRUE);
    set_passthrough(TRUE);
  }

  gboolean start() {
    const ImageUtils26::Size output{
        Width{static_cast<std::uint16_t>(width_)},
        Height{static_cast<std::uint16_t>(height_)}};

    auto made = setDevice().and_then(
        [&] { return NvUtils26::RoiPreprocessor::create(output, gpuId_); });
    if (!made) {
      GST_ERROR_OBJECT(element(), "%s", made.error().c_str());
      return FALSE;
    }
    preprocessor_.emplace(std::move(*made));
    return TRUE;
  }

  gboolean stop() {
    preprocessor_.reset();
    return TRUE;
  }

  gboolean set_caps(GstCaps*, GstCaps*) {
    return ok(setDevice(), "Unable to set cuda device");
  }

  GstFlowReturn transform_ip(GstBuffer* buffer) {
    ++frameNum_;
    if (!ok(setDevice(), "Unable to set cuda device")) return GST_FLOW_ERROR;

    const BufferMap map{buffer};
    if (!map) return GST_FLOW_ERROR;
    NvBufSurface* surface = map.as<NvBufSurface>();
    GST_DEBUG_OBJECT(element(), "Processing Frame %" G_GUINT64_FORMAT,
                     frameNum_);
    const NvUtils26::SurfaceBatch input{*surface};
    if (!onOurGpu(input)) return GST_FLOW_ERROR;

    NvDsBatchMeta* batch = gst_buffer_get_nvds_batch_meta(buffer);
    if (!batch) {
      GST_ELEMENT_ERROR(element(), STREAM, FAILED,
                        ("NvDsBatchMeta not found for input buffer."), (NULL));
      return GST_FLOW_ERROR;
    }
    return fullFrame_ ? processFrames(input, *batch)
                      : processObjects(input, *batch);
  }

 private:
  std::expected<void, std::string> setDevice() const {
    return NvUtils26::checkResult(cudaSetDevice(gpuId_));
  }

  bool onOurGpu(const NvUtils26::SurfaceBatch& surface) {
    if (!surface.isDeviceMemory() || surface.gpuId() == gpuId_) return true;
    GST_ELEMENT_ERROR(
        element(), RESOURCE, FAILED,
        ("Input surface gpu-id doesnt match with configured gpu-id for "
         "element, please allocate input using unified memory, or use same "
         "gpu-ids"),
        ("surface-gpu-id=%u,%s-gpu-id=%u", surface.gpuId(),
         GST_ELEMENT_NAME(element()), gpuId_));
    return false;
  }

  GstFlowReturn processFrames(const NvUtils26::SurfaceBatch& surface,
                              NvDsBatchMeta& batch) {
    for (auto* frame :
         NvUtils26::listOf<NvDsFrameMeta>(batch.frame_meta_list)) {
      const BatchIndex index{frame->batch_id};
      const auto size = surface.size(index);
      if (!size) return fail(size.error());

      const NvUtils26::Region whole{{}, {}, size->width, size->height};
      const auto scale = preprocessor_->run(surface, index, whole);
      if (!scale) return fail(scale.error());
      if (!*scale) continue;
      for (const Detection& found : detect(preprocessor_->image(), true))
        NvUtils26::addDetection(
            *frame, ImageUtils26::toSource(found.box, **scale, whole),
            found.label);
    }
    return GST_FLOW_OK;
  }

  GstFlowReturn processObjects(const NvUtils26::SurfaceBatch& surface,
                               NvDsBatchMeta& batch) {
    for (auto* frame :
         NvUtils26::listOf<NvDsFrameMeta>(batch.frame_meta_list)) {
      const BatchIndex index{frame->batch_id};
      const auto size = surface.size(index);
      if (!size) return fail(size.error());

      for (auto* object :
           NvUtils26::listOf<NvDsObjectMeta>(frame->obj_meta_list)) {
        const auto crop =
            ImageUtils26::clip(NvUtils26::toBox(object->rect_params), *size);
        if (!crop || crop->width < MinObjectWidth ||
            crop->height < MinObjectHeight)
          continue;
        const auto scale = preprocessor_->run(surface, index, *crop);
        if (!scale) return fail(scale.error());
        if (!*scale) continue;
        const auto found = detect(preprocessor_->image(), false);
        if (!found.empty())
          NvUtils26::addClassification(*object, uniqueId_, found.front().label);
      }
    }
    return GST_FLOW_OK;
  }

  GstFlowReturn fail(const std::string& why) {
    GST_ELEMENT_ERROR(element(), STREAM, FAILED, ("%s", why.c_str()), (NULL));
    return GST_FLOW_ERROR;
  }
};

constexpr PluginDesc pluginInfo{
    GST_VERSION_MAJOR,
    GST_VERSION_MINOR,
    Description{
        "NVIDIA example plugin for integration with DeepStream on DGPU"},
    PluginVersion{DS_VERSION},
    License::Proprietary,
    SourceModule{"dsexample"},
    PackageName{"NVIDIA DeepStream 3rdparty IP integration example plugin"},
    Origin{"http://nvidia.com/"}};

}  // namespace

GSTUTILS26_PLUGIN_EXPORT(pluginInfo, DsExample)
