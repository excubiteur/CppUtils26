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
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <utility>
#include <cstddef>
#include <string>

export module NvUtils26:DeviceBuffer;

import :Error;

export namespace NvUtils26 {

template <typename Allocator>
class DeviceBuffer {
 public:
  DeviceBuffer(std::optional<cudaStream_t> deallocationStream = std::nullopt)
      : m_deallocationStream(deallocationStream) {}

  // move only
  DeviceBuffer(const DeviceBuffer&) = delete;
  DeviceBuffer& operator=(const DeviceBuffer&) = delete;

  DeviceBuffer(DeviceBuffer&& other) noexcept
      : m_memory(std::exchange(other.m_memory, nullptr)),
        m_deallocationStream(other.m_deallocationStream),
        m_state(std::move(other.m_state)) {}

  DeviceBuffer& operator=(DeviceBuffer&& other) noexcept {
    if (this != &other) {
      cleanup();
      m_memory = std::exchange(other.m_memory, nullptr);
      m_deallocationStream = other.m_deallocationStream;
      m_state = std::move(other.m_state);
    }
    return *this;
  }

  void allocate(std::optional<cudaStream_t> allocationStream, size_t size) {
    if (allocationStream)
      m_state = Allocator().allocate(&m_memory, size, *allocationStream);
    else
      m_state = Allocator().allocate(&m_memory, size);
  }

  ~DeviceBuffer() { cleanup(); }

  // With a stream, the copy is asynchronous: synchronize before reading.
  template <typename HostBufferType>
  std::expected<HostBufferType, std::string> copyToHost(
      std::span<typename HostBufferType::DataType> memory,
      std::optional<cudaStream_t> stream = std::nullopt) const {
    constexpr std::size_t requiredSize = HostBufferType::bufferSizeInBytes;

    if (!m_state)
      return std::unexpected{std::format(
          "DeviceBuffer::copyToHost: source buffer is in error state: {}",
          m_state.error())};

    if (memory.size_bytes() < requiredSize)
      return std::unexpected{std::format(
          "DeviceBuffer::copyToHost: destination ({} bytes) is smaller than "
          "source ({} bytes)",
          memory.size_bytes(), requiredSize)};

    auto copied = checkResult(
        stream ? cudaMemcpyAsync(memory.data(), m_memory, requiredSize,
                                 cudaMemcpyDeviceToHost, *stream)
               : cudaMemcpy(memory.data(), m_memory, requiredSize,
                            cudaMemcpyDeviceToHost));
    if (!copied)
      return std::unexpected{std::format(
          "DeviceBuffer::copyToHost: copy failed: {}", copied.error())};

    return HostBufferType{memory};
  }

  std::expected<void, std::string> state() const { return m_state; }

  void setDeallocationStream(std::optional<cudaStream_t> deallocationStream) {
    m_deallocationStream = deallocationStream;
  }

  void* memory() { return m_memory; }

 private:
  void* m_memory{};

  void cleanup() {
    if (!m_memory) return;
    if (m_deallocationStream)
      Allocator().deallocate(m_memory, *m_deallocationStream);
    else
      Allocator().deallocate(m_memory);
  }

  std::optional<cudaStream_t> m_deallocationStream;
  std::expected<void, std::string> m_state{};
};

}  // namespace NvUtils26
