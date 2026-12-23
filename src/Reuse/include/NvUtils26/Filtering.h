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

#pragma once

#include <MetaUtils26/FindFunction.h>
#include <NvUtils26/DataType.h>
#include <NvUtils26/DeviceImageBuffer.h>
#include <NvUtils26/DeviceStridedDataBuffer.h>
#include <NvUtils26/NppError.h>
#include <NvUtils26/Reflect.h>

#include <nppi_filtering_functions.h>

namespace NvUtils26 {

template <ImageUtils26::IsWidth auto width, ImageUtils26::IsHeight auto height,
          typename Allocator = DefaultAllocator>
class DistanceTransformPBABuffer : public ImageUtils26::DataSpec<Npp8u> {
 public:
  static constexpr auto Width = width;
  static constexpr auto Height = height;

  DistanceTransformPBABuffer(std::optional<cudaStream_t> allocationStream = std::nullopt,
                             std::optional<cudaStream_t> deallocationStream = std::nullopt)
      : m_deallocationStream(deallocationStream) {
    size_t bufferSize;
    m_state = checkStatus(nppiDistanceTransformPBAGetBufferSize(
                              NppiSize{width.value, height.value},
                              &bufferSize))
                  .and_then([this, allocationStream, &bufferSize](auto&&) {
                    if (allocationStream)
                      return Allocator().allocate(&m_memory, bufferSize, *allocationStream);
                    else
                      return Allocator().allocate(&m_memory, bufferSize);
                  });
  }

  ~DistanceTransformPBABuffer() { cleanup(); }

  // move only
  DistanceTransformPBABuffer(const DistanceTransformPBABuffer&) = delete;
  DistanceTransformPBABuffer& operator=(const DistanceTransformPBABuffer&) = delete;

  DistanceTransformPBABuffer(DistanceTransformPBABuffer&& other) noexcept {
    cleanup();
    m_memory = other.m_memory;
    other.m_memory = nullptr;
  }

  DistanceTransformPBABuffer& operator=(DistanceTransformPBABuffer&& other) noexcept {
    cleanup();
    m_memory = other.m_memory;
    other.m_memory = nullptr;
  }

  std::expected<void, std::string> state() const { return m_state; }

  Npp8u* ptr() { return static_cast<Npp8u*>(this->m_memory);}

 private:
  void cleanup() {
    if (m_deallocationStream)
      Allocator().deallocate(m_memory, *m_deallocationStream);
    else
      Allocator().deallocate(m_memory);
  }

  std::expected<void, std::string> m_state{};
  std::optional<cudaStream_t> m_deallocationStream;
  void* m_memory;
};

template <ImageUtils26::Channels C, NppData InputDataType, auto InputWidth, auto InputHeight,
          typename InputAllocator, NppData OutputDataType, auto OutputWidth, auto OutputHeight,
          typename OutputAllocator, auto VoronoiStride = ImageUtils26::StrideInBytes{0},
          auto VoronoiHeight = ImageUtils26::Height{0},
          typename VoronoiAllocator = NvUtils26::DefaultAllocator,
          auto VoronoiIndicesStride = ImageUtils26::StrideInBytes{0},
          auto VoronoiIndicesHeight = ImageUtils26::Height{0},
          typename VoronoiIndicesAllocator = NvUtils26::DefaultAllocator,
          auto VoronoiAbsoluteManhattanDistancesStride = ImageUtils26::StrideInBytes{0},
          auto VoronoiAbsoluteManhattanDistancesHeight = ImageUtils26::Height{0},
          typename VoronoiAbsoluteManhattanDistancesAllocator = NvUtils26::DefaultAllocator,
          auto ScratchWidth, auto ScratchHeight, typename ScratchAllocator>
  requires ImageUtils26::SameWidth<InputWidth, OutputWidth> &&
           ImageUtils26::SameWidth<InputWidth, ScratchWidth>
std::expected<NppResult, std::string> DistanceTransformPBA(
    NvUtils26::DeviceImageBuffer<InputDataType, C, InputWidth, InputHeight, InputAllocator>& src,
    std::convertible_to<InputDataType> auto nMinSiteValue,
    std::convertible_to<InputDataType> auto nMaxSiteValue,
    std::optional<DeviceStridedDataBuffer<Npp16s, VoronoiStride, VoronoiHeight, VoronoiAllocator>&>
        voronoi,
    std::optional<DeviceStridedDataBuffer<Npp16s>&> voronoiIndices,
    std::optional<DeviceStridedDataBuffer<Npp16s>&> voronoiMahattanDistances,
    NvUtils26::DeviceImageBuffer<OutputDataType, C, OutputWidth, OutputHeight, OutputAllocator>&
        transform,
    ImageUtils26::Size size,
    NvUtils26::DistanceTransformPBABuffer<ScratchWidth, ScratchHeight, ScratchAllocator>&
        deviceBuffer,
    NppStreamContext nppStreamCtx) {
  static constexpr auto func = MetaUtils26::FindGlobalFunction(
      GetFunctionName<InputDataType, OutputDataType, C>("DistanceTransformPBA"));

  static_assert(std::meta::is_function(func), "Input/Output format combo not found!");

  InputDataType* pSrc = src.ptr();
  int nSrcStep = (ImageUtils26::SizeOfPixelChannel<InputDataType> * C * InputWidth).value;

  using VoronoiPair = std::pair<Npp16s*, int>;

  Npp16s* pDstVoronoi;
  int nDstVoronoiStep;
  std::tie(pDstVoronoi, nDstVoronoiStep) = voronoi.transform([](auto& v) 
    {
      return VoronoiPair{v.ptr(), VoronoiStride.value};
    }).or_else([] ->std::optional<VoronoiPair> {
      return VoronoiPair{static_cast<Npp16s*>(nullptr), 0};
    }).value();

  Npp16s* pDstVoronoiIndices;
  int nDstVoronoiIndicesStep;
  std::tie(pDstVoronoiIndices, nDstVoronoiIndicesStep) = voronoiIndices.transform([](auto& v) {
      return VoronoiPair{v.ptr(), VoronoiIndicesStride.value}; })
    .or_else([]  ->std::optional<VoronoiPair>{
      return VoronoiPair{static_cast<Npp16s*>(nullptr), 0}; }).value();


  Npp16s* pDstVoronoiAbsoluteManhattanDistances;
  int nDstVoronoiManhattanDistancesStep;
  std::tie(pDstVoronoiAbsoluteManhattanDistances, nDstVoronoiManhattanDistancesStep) = voronoiMahattanDistances.transform([](auto& v) {
      return VoronoiPair{v.ptr(), VoronoiAbsoluteManhattanDistancesStride.value}; }).or_else([] ->std::optional<VoronoiPair> {
      return VoronoiPair{static_cast<Npp16s*>(nullptr), 0};
  }).value();

  OutputDataType* pDstTransform = transform.ptr();
  int nDstTransformStep =
      (ImageUtils26::SizeOfPixelChannel<OutputDataType> * C * OutputWidth).value;

  NppiSize oSizeROI{InputWidth.value, InputHeight.value};

  Npp8u* pDeviceBuffer = deviceBuffer.ptr();

  auto result = [:func:](pSrc, nSrcStep, nMinSiteValue, nMaxSiteValue, pDstVoronoi, nDstVoronoiStep,
                         pDstVoronoiIndices, nDstVoronoiIndicesStep,
                         pDstVoronoiAbsoluteManhattanDistances, nDstVoronoiManhattanDistancesStep,
                         pDstTransform, nDstTransformStep, oSizeROI, pDeviceBuffer, nppStreamCtx);

  return NvUtils26::checkStatus(result);
}

}  // namespace NvUtils26