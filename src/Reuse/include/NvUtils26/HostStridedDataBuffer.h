#pragma once

#include <ImageUtils26/BufferAdaptor.h>
#include <NvUtils26/BufferForward.h>

#include <format>

namespace NvUtils26 {

template <typename DataTypeT,
          ImageUtils26::IsGeneralStrideInBytes auto StrideInBytesT,
          ImageUtils26::IsGeneralHeight auto HeightT>
class HostStridedDataBuffer
    : public ImageUtils26::StridedDataBufferBufferAdaptor<
          DataTypeT, StrideInBytesT, HeightT> {
 public:
  using ImageUtils26::StridedDataBufferBufferAdaptor<
      DataTypeT, StrideInBytesT, HeightT>::StridedDataBufferBufferAdaptor;

  template <typename Allocator>
  using DeviceBufferType = DeviceStridedDataBuffer<DataTypeT, StrideInBytesT,
                                                   HeightT, Allocator>;

  template <typename Allocator = DefaultAllocator>
  std::expected<DeviceBufferType<Allocator>, std::string> toDevice(
      std::optional<cudaStream_t> allocationStream = std::nullopt,
      std::optional<cudaStream_t> deallocationStream = std::nullopt) const {
    using CurrentDeviceBufferType = DeviceBufferType<Allocator>;

    CurrentDeviceBufferType buffer(allocationStream, deallocationStream);

    return buffer.state()
        .and_then([this, &buffer, &allocationStream] {
          constexpr auto size = HostStridedDataBuffer::bufferSizeInBytes;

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