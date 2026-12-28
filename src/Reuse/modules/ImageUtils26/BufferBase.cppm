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

export module ImageUtils26:BufferBase;

import std;
import :TypedValues;

export namespace ImageUtils26 {

template <typename DataTypeT>
class DataSpec {
 public:
  using DataType = DataTypeT;
};

// One image property. It is a stored member only when Spec is the runtime tag
// Tag; otherwise it comes from the template argument and takes no space.
// Name keeps the types of different properties distinct.
template <typename Value, typename Tag, auto Spec>
class Extent {
  static constexpr bool runtime = std::same_as<decltype(Spec), Tag>;

  struct Members;
  consteval {
    std::vector<std::meta::info> members;
    if (runtime)
      members.push_back(std::meta::data_member_spec(^^Value, {.name = "value"}));
    std::meta::define_aggregate(^^Members, members);
  }
  [[no_unique_address]] Members m_{};

 public:
  static constexpr bool isRuntime = runtime;

  constexpr Extent() requires(!runtime) = default;

  // A fixed property ignores the argument
  constexpr explicit Extent(const auto& argument) {
    if constexpr (runtime) m_.value = argument;
  }

  constexpr Value get() const {
    if constexpr (runtime)
      return m_.value;
    else if constexpr (std::same_as<std::remove_cv_t<decltype(Spec)>, Value>)
      return Spec;
    else if constexpr (std::is_enum_v<Value>)
      return Spec.value;
    else
      return Value{static_cast<decltype(Value::value)>(Spec.value)};
  }
};

template <auto HeightT>
using HeightExtent = Extent<Height, RuntimeHeight, HeightT>;
template <auto WidthT>
using WidthExtent = Extent<Width, RuntimeWidth, WidthT>;
template <auto ChannelsT>
using ChannelsExtent = Extent<Channels, RuntimeChannels, ChannelsT>;
template <auto StrideT>
using StrideExtent = Extent<StrideInBytes, RuntimeStrideInBytes, StrideT>;

template <typename DataTypeT, IsGeneralHeight auto HeightT = RuntimeHeight{}>
class MultiRowBase : public DataSpec<DataTypeT>, private HeightExtent<HeightT> {
 public:
  static constexpr auto DataElementSize =
      ImageUtils26::DataElementSize<DataTypeT>{};

  constexpr MultiRowBase() = default;
  constexpr explicit MultiRowBase(const auto& height)
      : HeightExtent<HeightT>(height) {}

  constexpr Height height() const { return HeightExtent<HeightT>::get(); }
};

template <typename DataTypeT,
          IsGeneralChannels auto ChannelsT = RuntimeChannels{},
          IsGeneralHeight auto HeightT = RuntimeHeight{}>
class PixelSpec : public MultiRowBase<DataTypeT, HeightT>,
                  private ChannelsExtent<ChannelsT> {
 public:
  using DataType = DataTypeT;

  constexpr PixelSpec() = default;
  constexpr PixelSpec(const auto& channels, const auto& height)
      : MultiRowBase<DataTypeT, HeightT>(height),
        ChannelsExtent<ChannelsT>(channels) {}

  constexpr Channels channels() const {
    return ChannelsExtent<ChannelsT>::get();
  }
};

// bufferSizeInBytes is a static member only when every extent is fixed
template <typename DataTypeT, auto ChannelsT, auto WidthT, auto HeightT>
struct StaticImageSize {};

template <typename DataTypeT, auto ChannelsT, auto WidthT, auto HeightT>
  requires(IsChannels<decltype(ChannelsT)> && IsWidth<decltype(WidthT)> &&
           IsHeight<decltype(HeightT)>)
struct StaticImageSize<DataTypeT, ChannelsT, WidthT, HeightT> {
  static constexpr auto bufferSizeInBytes =
      (ImageUtils26::SizeOfPixelChannel<DataTypeT> * ChannelsT * WidthT *
       HeightT)
          .value;
};

/////////////////////////////
// Base class for all buffers
template <typename DataTypeT,
          IsGeneralChannels auto ChannelsT = RuntimeChannels{},
          IsGeneralWidth auto WidthT = RuntimeWidth{},
          IsGeneralHeight auto HeightT = RuntimeHeight{}>
class ImageBufferBase
    : public PixelSpec<DataTypeT, ChannelsT, HeightT>,
      public StaticImageSize<DataTypeT, ChannelsT, WidthT, HeightT>,
      private WidthExtent<WidthT> {
 public:
  constexpr ImageBufferBase() = default;
  constexpr ImageBufferBase(const auto& channels, const auto& width,
                            const auto& height)
      : PixelSpec<DataTypeT, ChannelsT, HeightT>(channels, height),
        WidthExtent<WidthT>(width) {}

  constexpr Width width() const { return WidthExtent<WidthT>::get(); }

  // Tightly packed row
  constexpr StrideInBytes rowSizeInBytes() const {
    const auto pixel =
        ImageUtils26::SizeOfPixelChannel<DataTypeT> * this->channels();
    return width() * pixel;
  }

  constexpr std::size_t sizeInBytes() const {
    return std::size_t{rowSizeInBytes().value} * this->height().value;
  }
};

template <auto StrideInBytesT, auto HeightT>
struct StaticStridedSize {};

template <auto StrideInBytesT, auto HeightT>
  requires(IsStrideInBytes<decltype(StrideInBytesT)> &&
           IsHeight<decltype(HeightT)>)
struct StaticStridedSize<StrideInBytesT, HeightT> {
  static constexpr std::size_t bufferSizeInBytes =
      static_cast<std::size_t>(StrideInBytesT.value) * HeightT.value;
};

template <typename DataTypeT,
          IsGeneralStrideInBytes auto StrideInBytesT = RuntimeStrideInBytes{},
          IsGeneralHeight auto HeightT = RuntimeHeight{}>
class StridedImageInfoBufferBase
    : public MultiRowBase<DataTypeT, HeightT>,
      public StaticStridedSize<StrideInBytesT, HeightT>,
      private StrideExtent<StrideInBytesT> {
 public:
  constexpr StridedImageInfoBufferBase() = default;
  constexpr StridedImageInfoBufferBase(const auto& stride, const auto& height)
      : MultiRowBase<DataTypeT, HeightT>(height),
        StrideExtent<StrideInBytesT>(stride) {}

  constexpr StrideInBytes strideInBytes() const {
    return StrideExtent<StrideInBytesT>::get();
  }

  constexpr std::size_t sizeInBytes() const {
    return std::size_t{strideInBytes().value} * this->height().value;
  }
};

}  // namespace ImageUtils26
