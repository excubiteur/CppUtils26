#pragma once

#include <NvUtils26/Error.h>
#include <cuda_runtime.h>
#include <nppdefs.h>

namespace NvUtils26 {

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
