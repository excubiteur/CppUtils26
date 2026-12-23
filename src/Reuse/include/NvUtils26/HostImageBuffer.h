#pragma once

#include <ImageUtils26/BufferAdaptor.h>
#include <NvUtils26/BufferForward.h>

#include <format>

namespace NvUtils26 {

template <typename DataTypeT, auto ChannelsT, auto WidthT, auto HeightT>
class HostImageBuffer
    : public ImageUtils26::ImageBufferAdaptor<DataTypeT, ChannelsT, WidthT,
                                              HeightT> {
 public:
  using ImageUtils26::ImageBufferAdaptor<DataTypeT, ChannelsT, WidthT,
                                         HeightT>::ImageBufferAdaptor;

  template <typename Allocator>
  using DeviceBufferType =
      DeviceImageBuffer<DataTypeT, ChannelsT, WidthT, HeightT, Allocator>;

  template <typename Allocator = DefaultAllocator>
  std::expected<DeviceBufferType<Allocator>, std::string> toDevice(
      std::optional<cudaStream_t> allocationStream = std::nullopt,
      std::optional<cudaStream_t> deallocationStream = std::nullopt) const {
    using CurrentDeviceBufferType = DeviceBufferType<Allocator>;

    CurrentDeviceBufferType buffer(allocationStream, deallocationStream);

    return buffer.state()
        .and_then([this, &buffer, &allocationStream] { 
          constexpr auto size = (ImageUtils26::SizeOfPixelChannel<DataTypeT> * ChannelsT * WidthT * HeightT).value;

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