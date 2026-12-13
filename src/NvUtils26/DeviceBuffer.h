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

#include <cuda_runtime.h>

#include <expected>
#include <format>
#include <optional>

namespace NvUtils26 {

template <typename Allocator>
class DeviceBuffer {
 public:
  DeviceBuffer(std::optional<cudaStream_t> deallocationStream = std::nullopt)
      : m_deallocationStream(deallocationStream) {}

  // move only
  DeviceBuffer(const DeviceBuffer&) = delete;
  DeviceBuffer& operator=(const DeviceBuffer&) = delete;

  DeviceBuffer(DeviceBuffer&& other) noexcept {
    this->cleanup();
    this->m_memory = other.m_memory;
    other.m_memory = nullptr;
    this->m_deallocationStream = other.m_deallocationStream;
  }

  DeviceBuffer& operator=(DeviceBuffer&& other) noexcept {
    this->cleanup();
    this->m_memory = other.m_memory;
    other.m_memory = nullptr;
    this->m_deallocationStream = other.m_deallocationStream;
  }

  void allocate(std::optional<cudaStream_t> allocationStream, size_t size) {
    if (allocationStream)
      m_state = Allocator().allocate(&m_memory, size, *allocationStream);
    else
      m_state = Allocator().allocate(&m_memory, size);
  }

  ~DeviceBuffer() { cleanup(); }

  template <typename HostBufferType>
  std::expected<HostBufferType, std::string> toHost(
      std::span<typename HostBufferType::DataType> memory,
      std::optional<cudaStream_t> stream = std::nullopt) const {
    using DataType = HostBufferType::DataType;
    constexpr auto requiredSize = HostBufferType::bufferSizeInBytes;

    return state()
        .transform_error([](const std::string& msg) {
          return std::format(
              "DeviceBuffer::toHost - operation cannot be performed because "
              "source device buffer is in error state from a previous "
              "operation: {}",
              msg);
        })
        .and_then([memory] {
          auto actualSize = memory.size_bytes();

          if (requiredSize <= actualSize) return;

          return std::unexpected{
              std::format("DeviceBuffer::toHost: destination buffer is smaller "
                          "({} bytes) than source buffer ({} bytes)",
                          actualSize, requiredSize)};
        })
        .and_then([this, memory, stream] {
          if (stream)
            return checkResult(
                cudaMemcpyAsync(static_cast<void*>(memory.data()), m_memory,
                                requiredSize, cudaMemcpyDeviceToHost, *stream));
          else
            return checkResult(cudaMemcpy(static_cast<void*>(memory.data()),
                                          m_memory, requiredSize,
                                          cudaMemcpyDeviceToHost));
        })
        .tranform_error([](const std::string& msg) {
          return std::format("DeviceBuffer::toHost error during copy: {}", msg);
        })
        .transform([memory] { return HostBufferType{memory}; });
  }

  std::expected<void, std::string> state() const { return m_state; }

  void setDeallocationStream(std::optional<cudaStream_t> deallocationStream) {
    m_deallocationStream = deallocationStream;
  }

  void* memory() { return m_memory; }

 private:
  void* m_memory{};

  void cleanup() {
    if (m_deallocationStream)
      Allocator().deallocate(m_memory, *m_deallocationStream);
    else
      Allocator().deallocate(m_memory);
  }

  std::optional<cudaStream_t> m_deallocationStream;
  std::expected<void, std::string> m_state{};
};

}  // namespace NvUtils26