#pragma once

#include <ImageUtils26/ImageTraits.h>
#include <IppUtils26/BufferForward.h>

namespace IppUtils26 {

template <typename T, ImageUtils26::Channels channels,
          ImageUtils26::Width width, ImageUtils26::Height height>
struct ImageBufferProperties
    : ImageUtils26::ImageBufferProperties<T, channels, width, height> {
  using HostImageBuffer =
      IppUtils26::HostImageBuffer<T, channels, width, height>;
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

}  // namespace IppUtils26
