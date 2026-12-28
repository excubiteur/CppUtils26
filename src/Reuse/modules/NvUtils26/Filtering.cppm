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

#include <nppi_filtering_functions.h>
#include <utility>
#include <concepts>
#include <cstddef>
#include <string>
#include <type_traits>
#include <optional>
#include <expected>
#include <meta>
#include <cuda_runtime.h>
#include <nppdefs.h>

export module NvUtils26:Filtering;

export import MetaUtils26;
import :DataType;
import :DeviceImageBuffer;
import :DeviceStridedDataBuffer;
import :NppError;
import :Reflect;

export namespace NvUtils26 {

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

  DistanceTransformPBABuffer(DistanceTransformPBABuffer&& other) noexcept
      : m_state(std::move(other.m_state)),
        m_deallocationStream(other.m_deallocationStream),
        m_memory(std::exchange(other.m_memory, nullptr)) {}

  DistanceTransformPBABuffer& operator=(
      DistanceTransformPBABuffer&& other) noexcept {
    if (this != &other) {
      cleanup();
      m_state = std::move(other.m_state);
      m_deallocationStream = other.m_deallocationStream;
      m_memory = std::exchange(other.m_memory, nullptr);
    }
    return *this;
  }

  std::expected<void, std::string> state() const { return m_state; }

  Npp8u* ptr() { return static_cast<Npp8u*>(this->m_memory);}

 private:
  void cleanup() {
    if (!m_memory) return;
    if (m_deallocationStream)
      Allocator().deallocate(m_memory, *m_deallocationStream);
    else
      Allocator().deallocate(m_memory);
  }

  std::expected<void, std::string> m_state{};
  std::optional<cudaStream_t> m_deallocationStream;
  void* m_memory{};
};

}  // namespace NvUtils26

// Not exported: invisible to importers.
namespace NvUtils26 {

namespace FilteringPrivate {

template <typename T>
concept NoOutput = std::same_as<std::remove_cvref_t<T>, std::nullopt_t>;

// Data type of the transform output. Without one, NPP's 16u variant is used.
template <typename T>
struct TransformData {
  using type = typename std::remove_cvref_t<T>::DataType;
};
template <NoOutput T>
struct TransformData<T> {
  using type = Npp16u;
};

// Optional Voronoi-type output: std::nullopt or a strided Npp16s buffer
template <auto Width, auto Height, typename T>
std::pair<Npp16s*, int> StridedPlane(T&& buffer) {
  if constexpr (NoOutput<T>) {
    return {nullptr, 0};
  } else {
    using Buffer = std::remove_cvref_t<T>;
    static_assert(std::same_as<typename Buffer::DataType, Npp16s>);
    // Two interleaved Npp16s values per pixel
    static_assert(Buffer::bufferSizeInBytes >=
                      std::size_t{Width.value} * 2 * sizeof(Npp16s) *
                          Height.value,
                  "Voronoi-type output buffer is too small");
    return {buffer.ptr(), static_cast<int>(buffer.strideInBytes().value)};
  }
}

}  // namespace FilteringPrivate

}  // namespace NvUtils26

export namespace NvUtils26 {

// voronoi, voronoiIndices, manhattanDistances and transform are each either a
// device buffer or std::nullopt. ROI is the whole source image.
template <ImageUtils26::Channels C, NppData InputDataType, auto Width,
          auto Height, typename InputAllocator, typename Voronoi,
          typename Indices, typename Distances, typename Transform,
          auto ScratchWidth, auto ScratchHeight, typename ScratchAllocator>
  requires(Width.value == ScratchWidth.value &&
           Height.value == ScratchHeight.value)
std::expected<NppResult, std::string> DistanceTransformPBA(
    DeviceImageBuffer<InputDataType, C, Width, Height, InputAllocator>& src,
    std::convertible_to<InputDataType> auto nMinSiteValue,
    std::convertible_to<InputDataType> auto nMaxSiteValue, Voronoi&& voronoi,
    Indices&& voronoiIndices, Distances&& manhattanDistances,
    Transform&& transform,
    DistanceTransformPBABuffer<ScratchWidth, ScratchHeight, ScratchAllocator>&
        scratch,
    NppStreamContext nppStreamCtx) {
  using OutputDataType =
      typename FilteringPrivate::TransformData<Transform>::type;

  static constexpr auto func = MetaUtils26::FindGlobalFunction(
      GetFunctionName<InputDataType, OutputDataType, C>(
          "DistanceTransformPBA"));
  static_assert(std::meta::is_function(func),
                "Input/Output format combo not found!");

  if (auto state = src.state(); !state)
    return std::unexpected{state.error()};
  if (auto state = scratch.state(); !state)
    return std::unexpected{state.error()};

  std::expected<void, std::string> outputs{};
  auto check = [&outputs](auto&& output) {
    if constexpr (!FilteringPrivate::NoOutput<decltype(output)>)
      if (outputs) outputs = output.state();
  };
  check(voronoi);
  check(voronoiIndices);
  check(manhattanDistances);
  check(transform);
  if (!outputs) return std::unexpected{outputs.error()};

  auto [pVoronoi, voronoiStep] =
      FilteringPrivate::StridedPlane<Width, Height>(voronoi);
  auto [pIndices, indicesStep] =
      FilteringPrivate::StridedPlane<Width, Height>(voronoiIndices);
  auto [pDistances, distancesStep] =
      FilteringPrivate::StridedPlane<Width, Height>(manhattanDistances);

  OutputDataType* pTransform = nullptr;
  int transformStep = 0;
  if constexpr (!FilteringPrivate::NoOutput<Transform>) {
    static_assert(std::remove_cvref_t<Transform>::bufferSizeInBytes ==
                      std::size_t{Width.value} * Height.value *
                          sizeof(OutputDataType),
                  "Transform buffer does not match the source image");
    pTransform = transform.ptr();
    transformStep = static_cast<int>(Width.value * sizeof(OutputDataType));
  }

  const int srcStep = static_cast<int>(Width.value * sizeof(InputDataType));
  const NppiSize roi{Width.value, Height.value};

  return checkStatus([:func:](
      src.ptr(), srcStep, static_cast<InputDataType>(nMinSiteValue),
      static_cast<InputDataType>(nMaxSiteValue), pVoronoi, voronoiStep,
      pIndices, indicesStep, pDistances, distancesStep, pTransform,
      transformStep, roi, scratch.ptr(), nppStreamCtx));
}

}  // namespace NvUtils26
