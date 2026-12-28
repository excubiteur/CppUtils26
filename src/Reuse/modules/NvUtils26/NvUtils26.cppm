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

export module NvUtils26;

export import :Allocator;
export import :BufferForward;
export import :DataType;
export import :DeviceBuffer;
export import :DeviceImageBuffer;
export import :DeviceStridedDataBuffer;
export import :Error;
export import :Filtering;
export import :Handles;
export import :HostImageBuffer;
export import :HostStridedDataBuffer;
export import :ImageTraits;
export import :NppError;
export import :Reflect;
export import :StreamContext;

// Kept in the primary interface: GCC 16 loses these names when they come from a partition.
export namespace NvUtils26 {

namespace Abbreviated {

using ImageUtils26::Abbreviated::W;
using ImageUtils26::Abbreviated::H;
using ImageUtils26::Abbreviated::D;
using ImageUtils26::Abbreviated::C1;
using ImageUtils26::Abbreviated::C2;
using ImageUtils26::Abbreviated::C3;
using ImageUtils26::Abbreviated::C4;
using ImageUtils26::Abbreviated::Fixed;
using ImageUtils26::Abbreviated::SizeOfDataElement;
using ImageUtils26::Abbreviated::SizeOfPixelChannel;

using NvUtils26::ImageDimensions;
using NvUtils26::ImageProperties;

}  // namespace Abbreviated

}  // namespace NvUtils26
