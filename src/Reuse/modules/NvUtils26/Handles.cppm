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

export module NvUtils26:Handles;

import std;
import :Error;

export namespace NvUtils26 {

template <auto Free>
struct Deleter {
  void operator()(auto* p) const { Free(p); }
};

using CudaStream = std::unique_ptr<std::remove_pointer_t<cudaStream_t>,
                                   Deleter<cudaStreamDestroy>>;
// Page-locked host memory
using PinnedBuffer = std::unique_ptr<void, Deleter<cudaFreeHost>>;

inline std::expected<CudaStream, std::string> makeStream() {
  cudaStream_t stream{};
  return checkResult(cudaStreamCreate(&stream)).transform([&] {
    return CudaStream{stream};
  });
}

inline std::expected<PinnedBuffer, std::string> makePinnedBuffer(
    std::size_t sizeInBytes) {
  void* memory = nullptr;
  return checkResult(cudaMallocHost(&memory, sizeInBytes)).transform([&] {
    return PinnedBuffer{memory};
  });
}

}  // namespace NvUtils26
