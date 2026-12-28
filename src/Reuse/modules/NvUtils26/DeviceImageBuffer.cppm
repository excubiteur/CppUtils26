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

#include <cuda_runtime.h>

export module NvUtils26:DeviceImageBuffer;

import std;
export import ImageUtils26;
import :BufferForward;
import :DeviceBuffer;

export namespace NvUtils26 {

template <typename DataTypeT, auto ChannelsT, auto WidthT, auto HeightT,
          typename Allocator>
class DeviceImageBuffer
    : public DeviceBuffer<Allocator>,
      public ImageUtils26::ImageBufferBase<DataTypeT, ChannelsT, WidthT,
                                           HeightT> {
 public:
  // For extents known only at run time; fixed ones ignore their argument
  DeviceImageBuffer(
      const auto& channels, const auto& width, const auto& height,
      std::optional<cudaStream_t> allocationStream = std::nullopt,
      std::optional<cudaStream_t> deallocationStream = std::nullopt)
      : DeviceBuffer<Allocator>(deallocationStream),
        ImageUtils26::ImageBufferBase<DataTypeT, ChannelsT, WidthT, HeightT>(
            channels, width, height) {
    init(allocationStream);
  }

  DeviceImageBuffer(
      std::optional<cudaStream_t> allocationStream = std::nullopt,
      std::optional<cudaStream_t> deallocationStream = std::nullopt)
      : DeviceBuffer<Allocator>(deallocationStream),
        ImageUtils26::ImageBufferBase<DataTypeT, ChannelsT, WidthT, HeightT>() {
    init(allocationStream);
  }

  using HostBufferType = HostImageBuffer<DataTypeT, ChannelsT, WidthT, HeightT>;

  std::expected<HostBufferType, std::string> toHost(
      std::span<DataTypeT> memory,
      std::optional<cudaStream_t> stream = std::nullopt) const {
    return this->copyToHost(
        HostBufferType{memory, this->channels(), this->width(), this->height()},
        memory, stream);
  }

  DataTypeT* ptr() { return reinterpret_cast<DataTypeT*>(this->memory()); }

 private:
  void init(std::optional<cudaStream_t> allocationStream) {
    this->allocate(allocationStream, this->sizeInBytes());
  }
};

}  // namespace NvUtils26
