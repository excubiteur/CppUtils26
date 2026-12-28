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

#include <span>

export module ImageUtils26:BufferAdaptor;

import :BufferBase;

export namespace ImageUtils26 {

template <typename DataTypeT, auto ChannelsT = ImageUtils26::RuntimeChannels{},
          auto WidthT = ImageUtils26::RuntimeWidth{},
          auto HeightT = ImageUtils26::RuntimeHeight{}>
class ImageBufferAdaptor
    : public ImageUtils26::ImageBufferBase<DataTypeT, ChannelsT, WidthT,
                                           HeightT> {
 public:
  ImageBufferAdaptor(std::span<DataTypeT> memory, auto, auto, auto)
      : m_memory(memory) {}
  ImageBufferAdaptor(std::span<DataTypeT> memory, Channels, auto)
      : m_memory(memory) {}
  ImageBufferAdaptor(std::span<DataTypeT> memory) : m_memory(memory) {}

  DataTypeT* ptr() const { return this->m_memory.data(); }

  static constexpr int step() {
    return (ImageUtils26::SizeOfPixelChannel<DataTypeT> * ChannelsT * WidthT)
        .value;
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
  StridedDataBufferAdaptor(std::span<DataTypeT> memory, auto, auto, auto)
      : m_memory(memory) {}
  StridedDataBufferAdaptor(std::span<DataTypeT> memory, Channels, auto)
      : m_memory(memory) {}
  StridedDataBufferAdaptor(std::span<DataTypeT> memory)
      : m_memory(memory) {}

  DataTypeT* ptr() const { return this->m_memory.data(); }      

 protected:
  std::span<DataTypeT> m_memory;
};

}  // namespace ImageUtils26
