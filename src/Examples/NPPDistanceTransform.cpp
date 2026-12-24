// This is a C++26 version of
// https://github.com/NVIDIA/CUDALibrarySamples/blob/master/NPP/distanceTransform/distanceTransform.cpp
// It tries to eliminate as much boilerplate as possible using C++26

// For W{width} and H{height} : wrap width and height values so it is always
// clear what the values mean and in a way that is checked by the compiler.
// Multiplication is overloaded so only valid operations are allowed based on
// types. See below for expression for Voronoi step.
// Also C1, C2, C3 and C4 as enum.
// Type definitions and image and buffer properties are collected into structs
// See ImageProperties<...> below
#include <NvUtils26/Abbreviated.h>

// Light wrapper for host memory to specify
// image and buffer properties. In this example,
// all are compile time so no extra members are needed.
// Host and device buffers are wrapped in classes that have
// compile time image and buffer info
#include <NvUtils26/HostImageBuffer.h>
#include <NvUtils26/HostStridedDataBuffer.h>

// CUDA memory for images
// Supports custom allocators
// Dimensions and buffer size are compile runtime
// Runtime to be added later
#include <NvUtils26/DeviceImageBuffer.h>

// Checks template parameters are
// NPP data types: Npp8u, Npp16s, etc
#include <NvUtils26/DataType.h>

// Defines DistanceTransformPBA which calls the correct version of
// nppiDistanceTransformPBA_NxNx_CnR_Ctx based on the buffer parameters.
// The name of the correct function to call is constructed from buffer
// information and C++ 26 reflection is used to look up the function.
#include <NvUtils26/Filtering.h>

// Very close to raw C manually allocated buffers
#include <boost/array.hpp>

// Usd std as far as possible
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <span>
#include <string>

// Fills in NppStreamContext from the current device
#include <NvUtils26/StreamContext.h>

// Collects several std::expected results, returning early on the first failure
#include <MetaUtils26/ExpectedTuple.h>

const auto path = std::filesystem::path("../images/");
const std::filesystem::path InputFile[]{
    path / "Dolphin1_313x317_8u.raw", path / "TestImage3_diamond_64x64_8u.raw"};

// Error handling here is with std::expected rather than exceptions. This is a
// better match with cudaError_t and NppStatus
std::expected<void, std::string> loadRaw8BitImage(
    std::span<Npp8u> pImage, const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);

  if (!file)
    return std::unexpected{std::format("Could not open file {}", path.c_str())};

  auto bytesToRead = pImage.size_bytes();

  file.read(reinterpret_cast<char*>(pImage.data()), bytesToRead);

  if (!file)
    return std::unexpected{
        std::format("Expected to read {} bytes from {}, only {} bytes read",
                    bytesToRead, path.string(), file.gcount())};

  return {};
}

std::expected<void, std::string> saveRaw(std::span<const std::byte> data,
                                         const std::filesystem::path& path) {
  std::ofstream file(path, std::ios::binary);

  if (!file.write(reinterpret_cast<const char*>(data.data()), data.size()))
    return std::unexpected{std::format("Could not write {}", path.string())};

  return {};
}

// Copy a device result back to host memory and write it to a file
template <typename T, std::size_t N>
std::expected<void, std::string> download(const auto& deviceBuffer,
                                          boost::array<T, N>& hostMemory,
                                          const std::filesystem::path& file) {
  return deviceBuffer.toHost(std::span{hostMemory}).and_then([&](auto&&) {
    return saveRaw(std::as_bytes(std::span{hostMemory}), file);
  });
}

// Buffers report allocation failure through state(): turn that into expected
template <typename Buffer>
std::expected<Buffer, std::string> checked(Buffer buffer) {
  if (auto state = buffer.state(); !state)
    return std::unexpected{state.error()};
  return buffer;
}

struct OutputFiles {
  std::filesystem::path truncated, voronoi, exact;
};

// The upstream sample passes the Voronoi buffer of the second image in the
// relative Manhattan distances position. SecondPlane reproduces that.
enum class SecondPlane { Voronoi, ManhattanDistances };

template <typename Image, SecondPlane Plane>
std::expected<void, std::string> processImage(
    const std::filesystem::path& input, const OutputFiles& outputs,
    const NppStreamContext& ctx) {
  using namespace NvUtils26::Abbreviated;
  using NvUtils26::DistanceTransformPBA;

  // Add data type to info. Structs used for info only.
  using ImageBuffer8u = typename Image::template WithChannelDataType<Npp8u>;
  using ImageBuffer16u = typename Image::template WithChannelDataType<Npp16u>;
  using ImageBuffer32f = typename Image::template WithChannelDataType<Npp32f>;

  // In this example, boost::array is used for host buffers.
  // Any alternative is possible e.g.OpenCV and FFmpeg. The only required
  // interface is the memory wrapped in a std::span.
  boost::array<Npp8u, ImageBuffer8u::elementCount> inputHostMemory;

  if (auto result = loadRaw8BitImage(inputHostMemory, input); !result)
    return result;

  // Adaptor to give raw host memory "shape", with compile time
  // width/height/type info. It also knows how to copy to CUDA memory
  typename ImageBuffer8u::HostImageBuffer inputHost(
      std::span{inputHostMemory});

  // All device memory, allocated up front
  auto buffers =
      MetaUtils26::ExpectedTuple([&] { return inputHost.toDevice(); })
          .Append([] {
            return checked(
                typename ImageBuffer16u::template DeviceImageBuffer<>{});
          })
          .Append([] {
            return checked(
                typename ImageBuffer32f::template DeviceImageBuffer<>{});
          })
          .Append([] {
            // Two interleaved Npp16s values (x, y) per pixel. This is a way
            // to get compile time quantities without angle brackets on the
            // buffer: deduction guides.
            return checked(NvUtils26::DeviceStridedDataBuffer(
                Fixed::D<Npp16s>,
                Fixed::S<SizeOfPixelChannel<Npp16s> * C2 * Image::Width>,
                Fixed::H<Image::Height.value>));
          })
          .Append([] {
            return checked(NvUtils26::DistanceTransformPBABuffer<
                           Image::Width, Image::Height>{});
          });
  if (!buffers) return std::unexpected{buffers.error()};
  auto& [src, truncated, exact, voronoi, scratch] = buffers.value();

  constexpr Npp8u site = 0;
  constexpr auto none = std::nullopt;

  auto transformed =
      DistanceTransformPBA(src, site, site, none, none, none, truncated,
                           scratch, ctx)
          .and_then([&](auto&&) {
            if constexpr (Plane == SecondPlane::Voronoi)
              return DistanceTransformPBA(src, site, site, voronoi, none, none,
                                          none, scratch, ctx)
                  .and_then([&](auto&&) {
                    return DistanceTransformPBA(src, site, site, none, none,
                                                none, exact, scratch, ctx);
                  });
            else
              return DistanceTransformPBA(src, site, site, none, none, voronoi,
                                          exact, scratch, ctx);
          });
  if (!transformed) return std::unexpected{transformed.error()};

  boost::array<Npp16u, ImageBuffer16u::elementCount> truncatedHost;
  boost::array<Npp16s, 2 * ImageBuffer16u::elementCount> voronoiHost;
  boost::array<Npp32f, ImageBuffer32f::elementCount> exactHost;

  return download(truncated, truncatedHost, outputs.truncated)
      .and_then([&] {
        return download(voronoi, voronoiHost, outputs.voronoi);
      })
      .and_then([&] { return download(exact, exactHost, outputs.exact); });
}

std::expected<void, std::string> processImages() {
  using namespace NvUtils26::Abbreviated;

  // Structs for compile time info: width, height and channels
  using Image0 = ImageProperties<C1, W{313}, H{317}>;
  using Image1 = ImageProperties<C1, W{64}, H{64}>;

  auto ctx = NvUtils26::makeStreamContext();
  if (!ctx) return std::unexpected{ctx.error()};

  const OutputFiles outputs0{
      path / "DistanceTransformTruncated_Dolphin1_313x317_16u.raw",
      path / "DistanceTransformVoronoi_Dolphin1_626x317_16s.raw",
      path / "DistanceTransformTrue_Dolphin1_313x317_32f.raw"};
  const OutputFiles outputs1{
      path / "DistanceTransformTruncated_TestImage3_diamond_64x64_16u.raw",
      path / "DistanceTransformVoronoi_TestImage3_128x64_16s.raw",
      path / "DistanceTransformTrue_TestImage3_diamond_64x64_32f.raw"};

  return processImage<Image0, SecondPlane::Voronoi>(InputFile[0], outputs0,
                                                    *ctx)
      .and_then([&] {
        return processImage<Image1, SecondPlane::ManhattanDistances>(
            InputFile[1], outputs1, *ctx);
      });
}

int main() {
  if (auto result = processImages(); !result) {
    std::cout << result.error() << std::endl;
    return -1;
  }

  std::cout << "Completed" << std::endl;
  return 0;
}
