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

export module ImageUtils26:BufferAdaptor;

import std;
import :BufferBase;

export namespace ImageUtils26 {

template <typename DataTypeT, auto ChannelsT = ImageUtils26::RuntimeChannels{},
          auto WidthT = ImageUtils26::RuntimeWidth{},
          auto HeightT = ImageUtils26::RuntimeHeight{}>
class ImageBufferAdaptor
    : public ImageUtils26::ImageBufferBase<DataTypeT, ChannelsT, WidthT,
                                           HeightT> {
 public:
  // The extents are only read for the ones that are not fixed
  ImageBufferAdaptor(std::span<DataTypeT> memory, const auto& channels,
                     const auto& width, const auto& height)
      : ImageBufferBase<DataTypeT, ChannelsT, WidthT, HeightT>(channels, width,
                                                               height),
        m_memory(memory) {}
  ImageBufferAdaptor(std::span<DataTypeT> memory) : m_memory(memory) {}

  DataTypeT* ptr() const { return this->m_memory.data(); }

  constexpr int step() const {
    return static_cast<int>(this->rowSizeInBytes().value);
  }

 protected:
  std::span<DataTypeT> m_memory;
};

template <typename DataTypeT,
          IsGeneralStrideInBytes auto StrideInBytesT = RuntimeStrideInBytes{},
          IsGeneralHeight auto HeightT = RuntimeHeight{}>
class StridedDataBufferAdaptor
    : public ImageUtils26::StridedImageInfoBufferBase<DataTypeT, StrideInBytesT,
                                                      HeightT> {
 public:
  StridedDataBufferAdaptor(std::span<DataTypeT> memory, const auto& stride,
                           const auto& height)
      : StridedImageInfoBufferBase<DataTypeT, StrideInBytesT, HeightT>(stride,
                                                                       height),
        m_memory(memory) {}
  StridedDataBufferAdaptor(std::span<DataTypeT> memory)
      : m_memory(memory) {}

  DataTypeT* ptr() const { return this->m_memory.data(); }      

 protected:
  std::span<DataTypeT> m_memory;
};

// Interleaved pixels with possibly padded rows
template <typename DataTypeT,
          IsGeneralChannels auto ChannelsT = RuntimeChannels{},
          IsGeneralWidth auto WidthT = RuntimeWidth{},
          IsGeneralHeight auto HeightT = RuntimeHeight{},
          IsGeneralStrideInBytes auto StrideT = RuntimeStrideInBytes{}>
class PitchedImageBufferAdaptor
    : public PixelSpec<DataTypeT, ChannelsT, HeightT>,
      private WidthExtent<WidthT>,
      private StrideExtent<StrideT> {
 public:
  constexpr PitchedImageBufferAdaptor(std::span<DataTypeT> memory,
                                      const auto& channels, const auto& width,
                                      const auto& height, const auto& stride)
      : PixelSpec<DataTypeT, ChannelsT, HeightT>(channels, height),
        WidthExtent<WidthT>(width),
        StrideExtent<StrideT>(stride),
        m_memory(memory) {}

  constexpr DataTypeT* ptr() const { return m_memory.data(); }
  constexpr Width width() const { return WidthExtent<WidthT>::get(); }
  constexpr StrideInBytes strideInBytes() const {
    return StrideExtent<StrideT>::get();
  }
  constexpr std::size_t sizeInBytes() const {
    return std::size_t{strideInBytes().value} * this->height().value;
  }

 private:
  std::span<DataTypeT> m_memory;
};

using PitchedRgba =
    PitchedImageBufferAdaptor<const std::uint8_t, Channels::C4>;
using PitchedBgr = PitchedImageBufferAdaptor<std::uint8_t, Channels::C3>;

}  // namespace ImageUtils26
