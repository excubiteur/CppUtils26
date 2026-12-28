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

#include <cstddef>

export module ImageUtils26:ImageTraits;

import :TypedValues;
import :BufferAdaptor;

export namespace ImageUtils26 {

template <typename DataType, ImageUtils26::Channels channels,
          ImageUtils26::Width width, ImageUtils26::Height height>
struct ImageBufferProperties;

template <ImageUtils26::Channels channels, ImageUtils26::Width width,
          ImageUtils26::Height height>
struct ImageProperties;

template <ImageUtils26::Width width, ImageUtils26::Height height>
struct ImageDimensions {
  template <typename DataType, ImageUtils26::Channels channels>
  using WithPixels =
      ImageUtils26::ImageBufferProperties<DataType, channels, width, height>;
  template <ImageUtils26::Channels channels>
  using WithChannels = ImageUtils26::ImageProperties<channels, width, height>;

  static constexpr auto Width = width;
  static constexpr auto Height = height;
  static constexpr auto Size = ImageUtils26::Size{Width, Height};
};

template <ImageUtils26::Channels channels, ImageUtils26::Width width,
          ImageUtils26::Height height>
struct ImageProperties : ImageDimensions<width, height> {
  template <typename DataType>
  using WithChannelDataType =
      ImageUtils26::ImageBufferProperties<DataType, channels, width, height>;

  static constexpr auto Channels = channels;
};

template <typename T, ImageUtils26::Channels channels,
          ImageUtils26::Width width, ImageUtils26::Height height>
struct ImageBufferProperties : ImageProperties<channels, width, height> {
  static constexpr std::size_t bufferSize = (channels * ImageUtils26::SizeOfPixelChannel<T> * width * height).value;
  static constexpr std::size_t elementCount = bufferSize / sizeof(T);

  using DataType = T;

  using ImageBufferAdaptor = ImageUtils26::ImageBufferAdaptor<T, channels, width, height>;  
};

}  // namespace ImageUtils26
