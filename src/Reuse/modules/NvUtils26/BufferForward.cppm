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

export module NvUtils26:BufferForward;

export import ImageUtils26;
import :Allocator;

export namespace NvUtils26 {

template <typename DataTypeT, auto ChannelsT = ImageUtils26::RuntimeChannels{},
          auto WidthT = ImageUtils26::RuntimeWidth{},
          auto HeightT = ImageUtils26::RuntimeHeight{}>
class HostImageBuffer;

template <typename DataTypeT,
          ImageUtils26::IsGeneralStrideInBytes auto StrideInBytesT =
              ImageUtils26::RuntimeStrideInBytes{},
          ImageUtils26::IsGeneralHeight auto HeightT =
              ImageUtils26::RuntimeHeight{}>
class HostStridedDataBuffer;

template <typename DataTypeT, auto ChannelsT = ImageUtils26::RuntimeChannels{},
          auto WidthT = ImageUtils26::RuntimeWidth{},
          auto HeightT = ImageUtils26::RuntimeHeight{},
          typename Allocator = DefaultAllocator>
class DeviceImageBuffer;

template <typename DataTypeT,
          ImageUtils26::IsGeneralStrideInBytes auto StrideInBytesT =
              ImageUtils26::RuntimeStrideInBytes{},
          ImageUtils26::IsGeneralHeight auto HeightT =
              ImageUtils26::RuntimeHeight{},
          typename Allocator = DefaultAllocator>
class DeviceStridedDataBuffer;

}  // namespace NvUtils26
