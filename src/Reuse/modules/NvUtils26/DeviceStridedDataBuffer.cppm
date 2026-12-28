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

export module NvUtils26:DeviceStridedDataBuffer;

import std;
export import ImageUtils26;
import :Allocator;
import :BufferForward;
import :DeviceBuffer;

export namespace NvUtils26 {

template <typename DataTypeT,
          ImageUtils26::IsGeneralStrideInBytes auto StrideInBytesT,
          ImageUtils26::IsGeneralHeight auto HeightT, typename Allocator>
class DeviceStridedDataBuffer
    : public DeviceBuffer<Allocator>,
      public ImageUtils26::StridedImageInfoBufferBase<DataTypeT, StrideInBytesT,
                                                      HeightT> {
 public:
  DeviceStridedDataBuffer(
      std::optional<cudaStream_t> allocationStream = std::nullopt,
      std::optional<cudaStream_t> deallocationStream = std::nullopt)
      : DeviceBuffer<Allocator>(deallocationStream),
        ImageUtils26::StridedImageInfoBufferBase<DataTypeT, StrideInBytesT,
                                                 HeightT>() {
    init(allocationStream);
  }

  // For a stride or height known only at run time
  DeviceStridedDataBuffer(
      ImageUtils26::StrideInBytes stride, ImageUtils26::Height height,
      std::optional<cudaStream_t> allocationStream = std::nullopt,
      std::optional<cudaStream_t> deallocationStream = std::nullopt)
      : DeviceBuffer<Allocator>(deallocationStream),
        ImageUtils26::StridedImageInfoBufferBase<DataTypeT, StrideInBytesT,
                                                 HeightT>(stride, height) {
    init(allocationStream);
  }

  // Tag arguments, used by the deduction guides
  template <typename T>
  DeviceStridedDataBuffer(
      ImageUtils26::ConstExprDataType<T>, auto, auto,
      std::optional<cudaStream_t> allocationStream = std::nullopt,
      std::optional<cudaStream_t> deallocationStream = std::nullopt)
      : DeviceStridedDataBuffer(allocationStream, deallocationStream) {}

  template <typename T>
  DeviceStridedDataBuffer(
      ImageUtils26::ConstExprDataType<T>, auto, auto, ConstExprAllocator<Allocator>,
      std::optional<cudaStream_t> allocationStream = std::nullopt,
      std::optional<cudaStream_t> deallocationStream = std::nullopt)
      : DeviceStridedDataBuffer(allocationStream, deallocationStream) {}

  using HostBufferType =
      HostStridedDataBuffer<DataTypeT, StrideInBytesT, HeightT>;

  std::expected<HostBufferType, std::string> toHost(
      std::span<DataTypeT> memory,
      std::optional<cudaStream_t> stream = std::nullopt) const {
    return this->copyToHost(
        HostBufferType{memory, this->strideInBytes(), this->height()}, memory,
        stream);
  }

  DataTypeT* ptr() { return reinterpret_cast<DataTypeT*>(this->memory()); }

 private:
  void init(std::optional<cudaStream_t> allocationStream) {
    this->allocate(allocationStream, this->sizeInBytes());
  }
};

template <typename DataType, std::size_t S, std::uint16_t H, typename Allocator>
DeviceStridedDataBuffer(ImageUtils26::ConstExprDataType<DataType>,
                        ImageUtils26::ConstExprStrideInBytes<S>,
                        ImageUtils26::ConstExprHeight<H>,
                        ConstExprAllocator<Allocator>)
    -> DeviceStridedDataBuffer<DataType, ImageUtils26::FixedStrideInBytes<S>,
                               ImageUtils26::FixedHeight<H>, Allocator>;

template <typename DataType, std::size_t S, std::uint16_t H>
DeviceStridedDataBuffer(ImageUtils26::ConstExprDataType<DataType>,
                        ImageUtils26::ConstExprStrideInBytes<S>,
                        ImageUtils26::ConstExprHeight<H>)
    -> DeviceStridedDataBuffer<DataType, ImageUtils26::FixedStrideInBytes<S>,
                               ImageUtils26::FixedHeight<H>, DefaultAllocator>;

}  // namespace NvUtils26
