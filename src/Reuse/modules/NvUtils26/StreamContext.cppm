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
#include <nppdefs.h>
#include <string>
#include <expected>

export module NvUtils26:StreamContext;

import :Error;

export namespace NvUtils26 {

// NPP's _Ctx functions need the device properties of the stream they run on
inline std::expected<NppStreamContext, std::string> makeStreamContext(
    cudaStream_t stream = nullptr) {
  NppStreamContext ctx{};
  ctx.hStream = stream;
  cudaDeviceProp props{};

  return checkResult(cudaGetDevice(&ctx.nCudaDeviceId))
      .and_then([&] {
        return checkResult(
            cudaGetDeviceProperties(&props, ctx.nCudaDeviceId));
      })
      .and_then([&] {
        return checkResult(cudaStreamGetFlags(stream, &ctx.nStreamFlags));
      })
      .transform([&] {
        ctx.nCudaDevAttrComputeCapabilityMajor = props.major;
        ctx.nCudaDevAttrComputeCapabilityMinor = props.minor;
        ctx.nMultiProcessorCount = props.multiProcessorCount;
        ctx.nMaxThreadsPerMultiProcessor = props.maxThreadsPerMultiProcessor;
        ctx.nMaxThreadsPerBlock = props.maxThreadsPerBlock;
        ctx.nSharedMemPerBlock = props.sharedMemPerBlock;
        return ctx;
      });
}

}  // namespace NvUtils26
