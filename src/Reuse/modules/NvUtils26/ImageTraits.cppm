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

export module NvUtils26:ImageTraits;

export import ImageUtils26;
import :BufferForward;

export namespace NvUtils26 {

template <typename T, ImageUtils26::Channels channels,
          ImageUtils26::Width width, ImageUtils26::Height height>
struct ImageBufferProperties
    : ImageUtils26::ImageBufferProperties<T, channels, width, height> {
  using HostImageBuffer =
      NvUtils26::HostImageBuffer<T, channels, width, height>;

  template <typename Allocator = DefaultAllocator>
  using DeviceImageBuffer =
      NvUtils26::DeviceImageBuffer<T, channels, width, height, Allocator>;
};

template <ImageUtils26::Channels channels, ImageUtils26::Width width,
          ImageUtils26::Height height>
struct ImageProperties
    : ImageUtils26::ImageProperties<channels, width, height> {
  template <typename DataType>
  using WithChannelDataType =
      ImageBufferProperties<DataType, channels, width, height>;
};

template <ImageUtils26::Width width, ImageUtils26::Height height>
struct ImageDimensions : ImageUtils26::ImageDimensions<width, height> {
  template <typename DataType, ImageUtils26::Channels channels>
  using WithPixels = ImageBufferProperties<DataType, channels, width, height>;
  template <ImageUtils26::Channels channels>
  using WithChannels = ImageProperties<channels, width, height>;
};

}  // namespace NvUtils26
