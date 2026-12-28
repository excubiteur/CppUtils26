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

// A module of its own, not a partition of NvUtils26: it needs DeepStream.
module;

#include <cuda_runtime.h>

#include "nvbufsurface.h"
#include "nvbufsurftransform.h"

export module NvUtils26.Surface;

import std;
export import NvUtils26;

export namespace NvUtils26 {

struct Region {
  ImageUtils26::Left left{};
  ImageUtils26::Top top{};
  ImageUtils26::Width width{};
  ImageUtils26::Height height{};
};

// A CPU mapping of an RGBA surface, unmapped on destruction
class MappedSurface {
 public:
  using Pixels = HostStridedDataBuffer<std::uint8_t>;

  static std::expected<MappedSurface, std::string> map(NvBufSurface* surface) {
    if (NvBufSurfaceMap(surface, 0, 0, NVBUF_MAP_READ) != 0)
      return std::unexpected{"NvBufSurfaceMap failed"};
    MappedSurface mapped{surface};  // unmaps if the sync fails
    if (NvBufSurfaceSyncForCpu(surface, 0, 0) != 0)
      return std::unexpected{"NvBufSurfaceSyncForCpu failed"};
    return mapped;
  }

  // Pitched rows, including any padding
  Pixels pixels() const {
    const auto& params = m_surface->surfaceList[0];
    return Pixels{
        std::span{static_cast<std::uint8_t*>(params.mappedAddr.addr[0]),
                  std::size_t{params.pitch} * params.height},
        ImageUtils26::StrideInBytes{params.pitch},
        ImageUtils26::Height{static_cast<std::uint16_t>(params.height)}};
  }

 private:
  explicit MappedSurface(NvBufSurface* surface) : m_surface(surface) {}

  struct Unmap {
    void operator()(NvBufSurface* s) const { NvBufSurfaceUnMap(s, 0, 0); }
  };
  std::unique_ptr<NvBufSurface, Unmap> m_surface;
};

// Non-owning view of a batched surface, such as the one in a GstBuffer
class SurfaceBatch {
 public:
  explicit SurfaceBatch(const NvBufSurface& surface) : m_surface(&surface) {}

  std::uint32_t gpuId() const { return m_surface->gpuId; }

  bool isDeviceMemory() const {
    return m_surface->memType == NVBUF_MEM_DEFAULT ||
           m_surface->memType == NVBUF_MEM_CUDA_DEVICE;
  }

  // One surface of the batch, as a batch of one
  std::expected<NvBufSurface, std::string> at(std::size_t index) const {
    if (index >= m_surface->batchSize)
      return std::unexpected{std::format("surface {} is outside a batch of {}",
                                         index, m_surface->batchSize)};
    NvBufSurface one = *m_surface;
    one.numFilled = one.batchSize = 1;
    one.surfaceList = &m_surface->surfaceList[index];
    return one;
  }

 private:
  const NvBufSurface* m_surface;
};

// Owns one pitch-linear RGBA surface
class RgbaSurface {
 public:
  static std::expected<RgbaSurface, std::string> create(
      ImageUtils26::Width width, ImageUtils26::Height height,
      std::uint32_t gpuId) {
    NvBufSurfaceCreateParams params{};
    params.gpuId = gpuId;
    params.width = width.value;
    params.height = height.value;
    params.colorFormat = NVBUF_COLOR_FORMAT_RGBA;
    params.layout = NVBUF_LAYOUT_PITCH;
#ifdef __aarch64__
    params.memType = NVBUF_MEM_DEFAULT;
#else
    params.memType = NVBUF_MEM_CUDA_UNIFIED;
#endif
    NvBufSurface* surface = nullptr;
    if (NvBufSurfaceCreate(&surface, 1, &params) != 0)
      return std::unexpected{"NvBufSurfaceCreate failed"};
    return RgbaSurface{surface, gpuId};
  }

  // Clears this surface, then scales the source region of one surface of the
  // batch into its top left corner
  std::expected<void, std::string> cropResize(const SurfaceBatch& batch,
                                              std::size_t index, Region from,
                                              ImageUtils26::Size to,
                                              cudaStream_t stream) {
    auto source = batch.at(index);
    if (!source) return std::unexpected{source.error()};

    NvBufSurfTransformConfigParams config{};
    config.compute_mode = NvBufSurfTransformCompute_Default;
    config.gpu_id = m_gpuId;
    config.cuda_stream = stream;
    if (const auto err = NvBufSurfTransformSetSessionParams(&config);
        err != NvBufSurfTransformError_Success)
      return failed("NvBufSurfTransformSetSessionParams", err);

    // NVIDIA's order is top before left
    NvBufSurfTransformRect src{from.top.value, from.left.value,
                               from.width.value, from.height.value};
    NvBufSurfTransformRect dst{0, 0, to.width.value, to.height.value};
    NvBufSurfTransformParams params{};
    params.src_rect = &src;
    params.dst_rect = &dst;
    params.transform_flag = NVBUFSURF_TRANSFORM_FILTER |
                            NVBUFSURF_TRANSFORM_CROP_SRC |
                            NVBUFSURF_TRANSFORM_CROP_DST;
    params.transform_filter = NvBufSurfTransformInter_Default;

    if (NvBufSurfaceMemSet(m_surface.get(), 0, 0, 0) != 0)
      return std::unexpected{"NvBufSurfaceMemSet failed"};
    if (const auto err =
            NvBufSurfTransform(&*source, m_surface.get(), &params);
        err != NvBufSurfTransformError_Success)
      return failed("NvBufSurfTransform", err);
    return {};
  }

  // The mapping must not outlive this surface
  std::expected<MappedSurface, std::string> map() {
    return MappedSurface::map(m_surface.get());
  }

  // For CUDA-EGL interop on Jetson: maps and unmaps the EGL image
  std::expected<void, std::string> touchEglImage() {
    if (NvBufSurfaceMapEglImage(m_surface.get(), 0) != 0)
      return std::unexpected{"NvBufSurfaceMapEglImage failed"};
    NvBufSurfaceUnMapEglImage(m_surface.get(), 0);
    return {};
  }

 private:
  RgbaSurface(NvBufSurface* surface, std::uint32_t gpuId)
      : m_surface(surface), m_gpuId(gpuId) {}

  static std::unexpected<std::string> failed(const char* what, int error) {
    return std::unexpected{std::format("{} failed with error {}", what, error)};
  }

  struct Destroy {
    void operator()(NvBufSurface* s) const { NvBufSurfaceDestroy(s); }
  };
  std::unique_ptr<NvBufSurface, Destroy> m_surface;
  std::uint32_t m_gpuId;
};

}  // namespace NvUtils26
