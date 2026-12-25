#pragma once

#include <ImageUtils26/BufferAdaptor.h>
#include <IppUtils26/BufferForward.h>

namespace IppUtils26 {

// Shape for host memory owned elsewhere. Rows are tightly packed.
template <typename DataTypeT, auto ChannelsT, auto WidthT, auto HeightT>
class HostImageBuffer
    : public ImageUtils26::ImageBufferAdaptor<DataTypeT, ChannelsT, WidthT,
                                              HeightT> {
 public:
  using ImageUtils26::ImageBufferAdaptor<DataTypeT, ChannelsT, WidthT,
                                         HeightT>::ImageBufferAdaptor;

  DataTypeT* ptr() const { return this->m_memory.data(); }

  static constexpr int step() {
    return (ImageUtils26::SizeOfPixelChannel<DataTypeT> * ChannelsT * WidthT)
        .value;
  }
};

}  // namespace IppUtils26
