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

// Rewritten on GstUtils26

#include <cuda_runtime.h>
#include <gst/gst.h>
#include <gst/video/video.h>

#include <GstUtils26/PluginExport.h>

#include "gstnvdsmeta.h"
#include "nvbufsurface.h"
#include "nvbufsurftransform.h"

import std;
import GstUtils26;
import MetaUtils26;
import NvUtils26;

using namespace GstUtils26;
using ImageUtils26::Height;
using ImageUtils26::StrideInBytes;
using ImageUtils26::Width;

GST_DEBUG_CATEGORY_STATIC(gst_dsexample_debug);
#define GST_CAT_DEFAULT gst_dsexample_debug

namespace {

constexpr int RgbBytesPerPixel = 3;
constexpr int RgbaBytesPerPixel = 4;
constexpr unsigned MinObjectSize = 16;

template <auto Free>
struct Deleter {
  void operator()(auto* p) const { Free(p); }
};

template <typename T, auto Free>
using Handle = std::unique_ptr<T, Deleter<Free>>;

using CudaStream =
    Handle<std::remove_pointer_t<cudaStream_t>, cudaStreamDestroy>;
using HostBuffer = Handle<void, cudaFreeHost>;
using Surface = Handle<NvBufSurface, NvBufSurfaceDestroy>;

constexpr auto C3 = ImageUtils26::Channels::C3;
constexpr auto C4 = ImageUtils26::Channels::C4;

// Sizes are known only at run time: they come from properties and surfaces
using BgrImage = NvUtils26::HostImageBuffer<std::uint8_t, C3>;
using PitchedBytes = NvUtils26::HostStridedDataBuffer<std::uint8_t>;

// Drop alpha and the row padding, and swap red and blue
void rgbaToBgr(const PitchedBytes& rgba, const BgrImage& bgr) {
  const std::uint8_t* row = rgba.ptr();
  std::uint8_t* out = bgr.ptr();
  for (int y = 0; y < bgr.height().value;
       ++y, row += rgba.strideInBytes().value)
    for (int x = 0; x < bgr.width().value; ++x, out += RgbBytesPerPixel)
      for (int c = 0; c < RgbBytesPerPixel; ++c)
        out[c] = row[x * RgbaBytesPerPixel + 2 - c];
}

struct Detection {
  int left, top, width, height;
  std::string label;
};

// Stand-in for the real detector or classifier: fakes its results
std::vector<Detection> detect(const BgrImage& image, bool fullFrame) {
  const int h = image.height().value, w = image.width().value;
  if (fullFrame)
    return {{w / 8, h / 8, w / 8, h / 8, "Obj0"},
            {w / 2, h / 2, w / 8, h / 8, "Obj1"}};
  return {{w / 8, h / 8, w / 8, h / 8, "Obj_label"}};
}

class BufferMap {
  GstBuffer* buffer_;
  GstMapInfo info_{};
  bool mapped_;

 public:
  explicit BufferMap(GstBuffer* buffer)
      : buffer_(buffer),
        mapped_(gst_buffer_map(buffer, &info_, GST_MAP_READ)) {}
  ~BufferMap() {
    if (mapped_) gst_buffer_unmap(buffer_, &info_);
  }
  BufferMap(const BufferMap&) = delete;
  BufferMap& operator=(const BufferMap&) = delete;

  explicit operator bool() const { return mapped_; }
  NvBufSurface* surface() const {
    return reinterpret_cast<NvBufSurface*>(info_.data);
  }
};

bool ok(const std::expected<void, std::string>& result, std::string_view what,
        std::source_location where = std::source_location::current()) {
  if (result) return true;
  GST_ERROR("%.*s: %s (%s:%u)", static_cast<int>(what.size()), what.data(),
            result.error().c_str(), where.file_name(),
            static_cast<unsigned>(where.line()));
  return false;
}

std::expected<CudaStream, std::string> makeStream() {
  cudaStream_t stream{};
  return NvUtils26::checkResult(cudaStreamCreate(&stream)).transform([&] {
    return CudaStream{stream};
  });
}

std::expected<Surface, std::string> makeSurface(NvBufSurfaceCreateParams params) {
  NvBufSurface* surface = nullptr;
  if (NvBufSurfaceCreate(&surface, 1, &params) != 0)
    return std::unexpected{"Could not allocate internal surface"};
  return Surface{surface};
}

std::expected<HostBuffer, std::string> makeHostBuffer(std::size_t size) {
  void* memory = nullptr;
  return NvUtils26::checkResult(cudaMallocHost(&memory, size)).transform([&] {
    return HostBuffer{memory};
  });
}


class DsExample
    : public TransformBase<
          DsExample, "dsexample",
          TransformDesc{
              "DsExample plugin", "DsExample Plugin",
              "Process a 3rdparty example algorithm on objects / full frame",
              "NVIDIA Corporation. Post on Deepstream for Tesla forum for any "
              "queries @ https://devtalk.nvidia.com/default/board/209/"},
          "video/x-raw(memory:NVMM), format=(string){ NV12, RGBA, I420 }, "
          "width=(int)[ 1, 2147483647 ], height=(int)[ 1, 2147483647 ], "
          "framerate=(fraction)[ 0/1, 2147483647/1 ]",
          "video/x-raw(memory:NVMM), format=(string){ NV12, RGBA, I420 }, "
          "width=(int)[ 1, 2147483647 ], height=(int)[ 1, 2147483647 ], "
          "framerate=(fraction)[ 0/1, 2147483647/1 ]"> {
  // ---- properties: declaration, range and default in one place ----
  [[= GetterSetter<
        "unique-id",
        NumericPropDesc{"Unique ID",
                        "Unique ID for the element. Can be used to identify "
                        "output of the element",
                        0u, G_MAXUINT, 15u}>]] unsigned uniqueId_;

  [[= GetterSetter<"processing-width",
                   NumericPropDesc{"Processing Width",
                                   "Width of the input buffer to algorithm", 1,
                                   int{G_MAXUINT16}, 640,
                                   GST_PARAM_MUTABLE_READY}>]] int width_;

  [[= GetterSetter<"processing-height",
                   NumericPropDesc{"Processing Height",
                                   "Height of the input buffer to algorithm",
                                   1, int{G_MAXUINT16}, 480,
                                   GST_PARAM_MUTABLE_READY}>]] int height_;

  [[= GetterSetter<"full-frame",
                   PropDesc{"Full frame",
                            "Enable to process full frame or disable to "
                            "process objects detected by primary detector",
                            true}>]] bool fullFrame_;

  [[= GetterSetter<"gpu-id",
                   NumericPropDesc{"Set GPU Device ID", "Set GPU Device ID",
                                   0u, G_MAXUINT, 0u,
                                   GST_PARAM_MUTABLE_READY}>]] unsigned gpuId_;

  // ---- resources: released in reverse order of declaration ----
  CudaStream stream_;
  Surface interBuf_;
  HostBuffer rgb_;
  std::optional<BgrImage> image_;  // view of rgb_

  GstVideoInfo videoInfo_{};
  std::uint64_t frameNum_ = 0;

 public:
  static constexpr guint Rank = GST_RANK_PRIMARY;
  static constexpr const char* TypeName = "GstDsExample";

  DsExample() {
    static const bool once = [] {
      GST_DEBUG_CATEGORY_INIT(gst_dsexample_debug, "dsexample", 0,
                              "dsexample plugin");
      g_setenv("DS_NEW_BUFAPI", "1", TRUE);
      return true;
    }();
    // Only metadata changes, but transform_ip must still be called
    set_in_place(TRUE);
    set_passthrough(TRUE);
  }

  gboolean start() {
    NvBufSurfaceCreateParams create{};
    create.gpuId = gpuId_;
    create.width = width_;
    create.height = height_;
    create.colorFormat = NVBUF_COLOR_FORMAT_RGBA;
    create.layout = NVBUF_LAYOUT_PITCH;
#ifdef __aarch64__
    create.memType = NVBUF_MEM_DEFAULT;
#else
    create.memType = NVBUF_MEM_CUDA_UNIFIED;
#endif
    const std::size_t size =
        std::size_t{RgbBytesPerPixel} * width_ * height_;

    auto made =
        MetaUtils26::ExpectedTuple([&] {
          return NvUtils26::checkResult(cudaSetDevice(gpuId_));
        })
            .Append([] { return makeStream(); })
            .Append([&] { return makeSurface(create); })
            .Append([&] { return makeHostBuffer(size); });
    if (!made) {
      GST_ERROR_OBJECT(element(), "%s", made.error().c_str());
      return FALSE;
    }

    // Everything succeeded: take ownership
    auto& [stream, surface, rgb] = *made;
    stream_ = std::move(stream);
    interBuf_ = std::move(surface);
    rgb_ = std::move(rgb);
    image_.emplace(
        std::span{static_cast<std::uint8_t*>(rgb_.get()), size}, C3,
        Width{static_cast<std::uint16_t>(width_)},
        Height{static_cast<std::uint16_t>(height_)});
    return TRUE;
  }

  gboolean stop() {
    image_.reset();
    rgb_.reset();
    interBuf_.reset();
    stream_.reset();
    return TRUE;
  }

  gboolean set_caps(GstCaps* incaps, GstCaps*) {
    gst_video_info_from_caps(&videoInfo_, incaps);
    return ok(NvUtils26::checkResult(cudaSetDevice(gpuId_)),
              "Unable to set cuda device");
  }

  GstFlowReturn transform_ip(GstBuffer* buffer) {
    ++frameNum_;
    if (!ok(NvUtils26::checkResult(cudaSetDevice(gpuId_)),
            "Unable to set cuda device"))
      return GST_FLOW_ERROR;

    const BufferMap map{buffer};
    if (!map) return GST_FLOW_ERROR;
    NvBufSurface* surface = map.surface();
    GST_DEBUG_OBJECT(element(), "Processing Frame %" G_GUINT64_FORMAT,
                     frameNum_);
    if (!onOurGpu(*surface)) return GST_FLOW_ERROR;

    NvDsBatchMeta* batch = gst_buffer_get_nvds_batch_meta(buffer);
    if (!batch) {
      GST_ELEMENT_ERROR(element(), STREAM, FAILED,
                        ("NvDsBatchMeta not found for input buffer."), (NULL));
      return GST_FLOW_ERROR;
    }
    return fullFrame_ ? processFrames(*surface, *batch)
                      : processObjects(*surface, *batch);
  }

 private:
  bool onOurGpu(const NvBufSurface& surface) {
    const bool deviceMemory = surface.memType == NVBUF_MEM_DEFAULT ||
                              surface.memType == NVBUF_MEM_CUDA_DEVICE;
    if (!deviceMemory || surface.gpuId == gpuId_) return true;
    GST_ELEMENT_ERROR(
        element(), RESOURCE, FAILED,
        ("Input surface gpu-id doesnt match with configured gpu-id for "
         "element, please allocate input using unified memory, or use same "
         "gpu-ids"),
        ("surface-gpu-id=%d,%s-gpu-id=%d", surface.gpuId,
         GST_ELEMENT_NAME(element()), gpuId_));
    return false;
  }

  GstFlowReturn processFrames(NvBufSurface& surface, NvDsBatchMeta& batch) {
    unsigned index = 0;
    for (auto* l = batch.frame_meta_list; l; l = l->next, ++index) {
      auto* frame = static_cast<NvDsFrameMeta*>(l->data);
      NvOSD_RectParams whole{};
      whole.width = videoInfo_.width;
      whole.height = videoInfo_.height;

      const auto ratio = convert(surface, index, whole);
      if (!ratio) return GST_FLOW_ERROR;
      attachToFrame(*frame, *ratio, detect(*image_, true));
    }
    return GST_FLOW_OK;
  }

  GstFlowReturn processObjects(NvBufSurface& surface, NvDsBatchMeta& batch) {
    for (auto* f = batch.frame_meta_list; f; f = f->next) {
      auto* frame = static_cast<NvDsFrameMeta*>(f->data);
      for (auto* o = frame->obj_meta_list; o; o = o->next) {
        auto* object = static_cast<NvDsObjectMeta*>(o->data);
        // Smaller objects cause hardware scaling issues
        if (object->rect_params.width < MinObjectSize ||
            object->rect_params.height < MinObjectSize)
          continue;
        if (!convert(surface, frame->batch_id, object->rect_params)) continue;
        attachToObject(*object, detect(*image_, false));
      }
    }
    return GST_FLOW_OK;
  }

  // Crop and scale into image_, keeping the aspect ratio. Returns the scale.
  std::optional<double> convert(const NvBufSurface& input, unsigned index,
                                const NvOSD_RectParams& crop) {
    if (crop.width == 0 || crop.height == 0) {
      GST_ELEMENT_ERROR(element(), STREAM, FAILED,
                        ("crop rectangle dimensions are zero"), (NULL));
      return std::nullopt;
    }

    NvBufSurface one = input;
    one.numFilled = one.batchSize = 1;
    one.surfaceList = &input.surfaceList[index];

    const int left = GST_ROUND_UP_2(static_cast<int>(crop.left));
    const int top = GST_ROUND_UP_2(static_cast<int>(crop.top));
    const int width = GST_ROUND_DOWN_2(static_cast<int>(crop.width));
    const int height = GST_ROUND_DOWN_2(static_cast<int>(crop.height));

    // The sizes the buffers were allocated with
    const int outWidth = image_->width().value;
    const int outHeight = image_->height().value;
    const double hdest = outWidth * height / static_cast<double>(width);
    const double wdest = outHeight * width / static_cast<double>(height);
    const bool fitsWidth = hdest <= outHeight;
    const unsigned destWidth = fitsWidth ? outWidth : wdest;
    const unsigned destHeight = fitsWidth ? hdest : outHeight;

    NvBufSurfTransformConfigParams config{};
    config.compute_mode = NvBufSurfTransformCompute_Default;
    config.gpu_id = gpuId_;
    config.cuda_stream = stream_.get();
    if (const auto err = NvBufSurfTransformSetSessionParams(&config);
        err != NvBufSurfTransformError_Success) {
      GST_ELEMENT_ERROR(
          element(), STREAM, FAILED,
          ("NvBufSurfTransformSetSessionParams failed with error %d", err),
          (NULL));
      return std::nullopt;
    }

    const double ratio = std::min(1.0 * destWidth / width,
                                  1.0 * destHeight / height);
#ifdef __aarch64__
    // Jetson cannot scale by ratio > 16 or < 1/16
    if (ratio <= 1.0 / 16 || ratio >= 16.0) return std::nullopt;
#endif

    NvBufSurfTransformRect src{static_cast<unsigned>(top),
                               static_cast<unsigned>(left),
                               static_cast<unsigned>(width),
                               static_cast<unsigned>(height)};
    NvBufSurfTransformRect dst{0, 0, destWidth, destHeight};
    NvBufSurfTransformParams params{};
    params.src_rect = &src;
    params.dst_rect = &dst;
    params.transform_flag = NVBUFSURF_TRANSFORM_FILTER |
                            NVBUFSURF_TRANSFORM_CROP_SRC |
                            NVBUFSURF_TRANSFORM_CROP_DST;
    params.transform_filter = NvBufSurfTransformInter_Default;

    NvBufSurfaceMemSet(interBuf_.get(), 0, 0, 0);
    if (const auto err = NvBufSurfTransform(&one, interBuf_.get(), &params);
        err != NvBufSurfTransformError_Success) {
      GST_ELEMENT_ERROR(
          element(), STREAM, FAILED,
          ("NvBufSurfTransform failed with error %d while converting buffer",
           err),
          (NULL));
      return std::nullopt;
    }

    if (NvBufSurfaceMap(interBuf_.get(), 0, 0, NVBUF_MAP_READ) != 0)
      return std::nullopt;
    NvBufSurfaceSyncForCpu(interBuf_.get(), 0, 0);
    const NvBufSurfaceParams& mapped = interBuf_->surfaceList[0];
    const PitchedBytes rgba{
        std::span{static_cast<std::uint8_t*>(mapped.mappedAddr.addr[0]),
                  std::size_t{mapped.pitch} * outHeight},
        StrideInBytes{mapped.pitch},
        Height{static_cast<std::uint16_t>(outHeight)}};
    rgbaToBgr(rgba, *image_);
    if (NvBufSurfaceUnMap(interBuf_.get(), 0, 0)) return std::nullopt;

#ifdef __aarch64__
    // Placeholder for CUDA-EGL interop, as in the original
    if (NvBufSurfaceMapEglImage(interBuf_.get(), 0) != 0) return std::nullopt;
    NvBufSurfaceUnMapEglImage(interBuf_.get(), 0);
#endif
    return ratio;
  }

  static void styleText(NvOSD_TextParams& text) {
    static char font[] = "Serif";
    text.font_params.font_name = font;
    text.font_params.font_size = 11;
    text.font_params.font_color = {1, 1, 1, 1};
    text.set_bg_clr = 1;
    text.text_bg_clr = {0, 0, 0, 1};
  }

  void attachToFrame(NvDsFrameMeta& frame, double ratio,
                     std::span<const Detection> detections) {
    NvDsBatchMeta* batch = frame.base_meta.batch_meta;
    for (const Detection& found : detections) {
      NvDsObjectMeta* object = nvds_acquire_obj_meta_from_pool(batch);
      NvOSD_RectParams& rect = object->rect_params;
      NvOSD_TextParams& text = object->text_params;

      rect.left = found.left;
      rect.top = found.top;
      rect.width = found.width;
      rect.height = found.height;
      rect.has_bg_color = 0;
      rect.bg_color = {1, 1, 0, 0.4};
      rect.border_width = 3;
      rect.border_color = {1, 0, 0, 1};
      rect.left /= ratio;
      rect.top /= ratio;
      rect.width /= ratio;
      rect.height /= ratio;

      object->object_id = UNTRACKED_OBJECT_ID;
      g_strlcpy(object->obj_label, found.label.c_str(),
                sizeof object->obj_label);
      text.display_text = g_strdup(found.label.c_str());
      text.x_offset = rect.left;
      text.y_offset = rect.top - 10;
      styleText(text);

      nvds_add_obj_meta_to_frame(&frame, object, nullptr);
    }
  }

  void attachToObject(NvDsObjectMeta& object, std::span<const Detection> detections) {
    if (detections.empty()) return;
    const char* label = detections.front().label.c_str();
    NvDsBatchMeta* batch = object.base_meta.batch_meta;

    NvDsClassifierMeta* classifier =
        nvds_acquire_classifier_meta_from_pool(batch);
    classifier->unique_component_id = uniqueId_;
    NvDsLabelInfo* info = nvds_acquire_label_info_meta_from_pool(batch);
    g_strlcpy(info->result_label, label, sizeof info->result_label);
    nvds_add_label_info_meta_to_classifier(classifier, info);
    nvds_add_classifier_meta_to_object(&object, classifier);

    nvds_acquire_meta_lock(batch);
    NvOSD_TextParams& text = object.text_params;
    if (text.display_text) {
      char* joined = g_strconcat(text.display_text, " ", label, nullptr);
      g_free(text.display_text);
      text.display_text = joined;
    } else {
      text.x_offset = object.rect_params.left;
      text.y_offset = object.rect_params.top - 10;
      text.display_text = g_strdup(label);
      styleText(text);
    }
    nvds_release_meta_lock(batch);
  }
};

constexpr PluginDesc pluginInfo{
    GST_VERSION_MAJOR,
    GST_VERSION_MINOR,
    "NVIDIA example plugin for integration with DeepStream on DGPU",
    DS_VERSION,
    "Proprietary",
    "dsexample",
    "NVIDIA DeepStream 3rdparty IP integration example plugin",
    "http://nvidia.com/",
    ""};

}  // namespace

GSTUTILS26_PLUGIN_EXPORT(pluginInfo, DsExample)
