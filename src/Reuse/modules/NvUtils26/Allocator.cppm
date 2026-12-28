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
#include <string>
#include <expected>

export module NvUtils26:Allocator;

import :Error;

export namespace NvUtils26 {

struct DefaultAllocator {
  std::expected<void, std::string> allocate(void** devPtr, size_t size) {
    return checkResult(cudaMalloc(devPtr, size));
  }

  void deallocate(void* devPtr) { cudaFree(devPtr); }

  std::expected<void, std::string> allocate(void** devPtr, size_t size,
                                            cudaStream_t hStream) {
    return checkResult(cudaMallocAsync(devPtr, size, hStream));
  }

  void deallocate(void* devPtr, cudaStream_t hStream) {
    cudaFreeAsync(devPtr, hStream);
  }
};

template <typename Allocator>
struct ConstExprAllocator {
  using type = Allocator;
};


}  // namespace NvUtils26
