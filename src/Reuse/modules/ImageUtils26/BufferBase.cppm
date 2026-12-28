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

#include <concepts>
#include <cstddef>

export module ImageUtils26:BufferBase;

import :TypedValues;

export namespace ImageUtils26 {

template <typename DataTypeT>
class DataSpec {
 public:
  using DataType = DataTypeT;
};

template <typename DataTypeT, IsGeneralHeight auto HeightT = RuntimeHeight{}>
class MultiRowBase : public DataSpec<DataTypeT> {
 public:
  static constexpr auto DataElementSize =
      ImageUtils26::DataElementSize<DataTypeT>{};

  constexpr auto height() const
    requires IsHeight<decltype(HeightT)>
  {
    return HeightT;
  }
};

template <typename DataTypeT,
          IsGeneralChannels auto ChannelsT = RuntimeChannels{},
          IsGeneralHeight auto HeightT = RuntimeHeight{}>
class PixelSpec : public MultiRowBase<DataTypeT, HeightT> {
 public:
  using DataType = DataTypeT;

  constexpr Channels channels() const
    requires std::same_as<decltype(ChannelsT), Channels>
  {
    return ChannelsT;
  }
};

/////////////////////////////
// Base class for all buffers
template <typename DataTypeT,
          IsGeneralChannels auto ChannelsT = RuntimeChannels{},
          IsGeneralWidth auto WidthT = RuntimeWidth{},
          IsGeneralHeight auto HeightT = RuntimeHeight{}>
class ImageBufferBase : public PixelSpec<DataTypeT, ChannelsT, HeightT> {
 public:
  constexpr auto width() const
    requires IsWidth<decltype(WidthT)>
  {
    return WidthT;
  }

  static constexpr auto bufferSizeInBytes =
      (ImageUtils26::SizeOfPixelChannel<DataTypeT> * ChannelsT * WidthT *
       HeightT)
          .value;
};

template <typename DataTypeT,
          IsGeneralStrideInBytes auto StrideInBytesT = RuntimeStrideInBytes{},
          IsGeneralHeight auto HeightT = RuntimeHeight{}>
class StridedImageInfoBufferBase : public MultiRowBase<DataTypeT, HeightT> {
 public:
  constexpr auto strideInBytes() const
    requires IsStrideInBytes<decltype(StrideInBytesT)>
  {
    return StrideInBytesT;
  }

  static constexpr std::size_t bufferSizeInBytes =
      static_cast<std::size_t>(StrideInBytesT.value) * HeightT.value;
};

}  // namespace ImageUtils26
