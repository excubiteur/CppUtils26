#pragma once

#include <ImageUtils26/TypedValues.h>

namespace IppUtils26 {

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

}  // namespace IppUtils26
