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

export module NvUtils26:HostStridedDataBuffer;

import std;
export import ImageUtils26;
import :BufferForward;

export namespace NvUtils26 {

template <typename DataTypeT,
          ImageUtils26::IsGeneralStrideInBytes auto StrideInBytesT,
          ImageUtils26::IsGeneralHeight auto HeightT>
class HostStridedDataBuffer
    : public ImageUtils26::StridedDataBufferAdaptor<
          DataTypeT, StrideInBytesT, HeightT> {
 public:
  using ImageUtils26::StridedDataBufferAdaptor<
      DataTypeT, StrideInBytesT, HeightT>::StridedDataBufferAdaptor;

  template <typename Allocator>
  using DeviceBufferType = DeviceStridedDataBuffer<DataTypeT, StrideInBytesT,
                                                   HeightT, Allocator>;

  template <typename Allocator = DefaultAllocator>
  std::expected<DeviceBufferType<Allocator>, std::string> toDevice(
      std::optional<cudaStream_t> allocationStream = std::nullopt,
      std::optional<cudaStream_t> deallocationStream = std::nullopt) const {
    using CurrentDeviceBufferType = DeviceBufferType<Allocator>;

    CurrentDeviceBufferType buffer(this->strideInBytes(), this->height(),
                                   allocationStream, deallocationStream);

    return buffer.state()
        .and_then([this, &buffer, &allocationStream] {
          const auto size = this->sizeInBytes();

          if (allocationStream)
            return checkResult(cudaMemcpyAsync(
                buffer.memory(), static_cast<void*>(this->m_memory.data()),
                size, cudaMemcpyHostToDevice, *allocationStream));
          else
            return checkResult(cudaMemcpy(
                buffer.memory(), static_cast<void*>(this->m_memory.data()),
                size, cudaMemcpyHostToDevice));
        })
        .transform_error([](const std::string& msg) {
          return std::format("Error allocating device memory in toDevice: {}",
                             msg);
        })
        .transform(
            [temp = std::move(buffer)] mutable -> CurrentDeviceBufferType {
              return std::move(temp);
            });
  }
};

}  // namespace NvUtils26
