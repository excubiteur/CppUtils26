#pragma once

#include <ImageUtils26/BufferAdaptor.h>
#include <IppUtils26/BufferForward.h>

namespace IppUtils26 {

template <typename DataTypeT,
          ImageUtils26::IsGeneralStrideInBytes auto StrideInBytesT,
          ImageUtils26::IsGeneralHeight auto HeightT>
class HostStridedDataBuffer
    : public ImageUtils26::StridedDataBufferBufferAdaptor<
          DataTypeT, StrideInBytesT, HeightT> {
 public:
  using ImageUtils26::StridedDataBufferBufferAdaptor<
      DataTypeT, StrideInBytesT, HeightT>::StridedDataBufferBufferAdaptor;

  DataTypeT* ptr() const { return this->m_memory.data(); }
};

}  // namespace IppUtils26
