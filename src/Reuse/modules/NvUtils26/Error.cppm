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
#include <string>

export module NvUtils26:Error;

export namespace NvUtils26 {

inline std::expected<void, std::string> checkResult(cudaError_t error) {
  if (!error) return {};
  return std::unexpected{
      std::format("{}:{}", cudaGetErrorName(error), cudaGetErrorString(error))};
}

}  // namespace NvUtils26
