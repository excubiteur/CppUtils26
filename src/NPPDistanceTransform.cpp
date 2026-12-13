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
#include <fstream>
#include <iostream>
#include <span>
#include <string>
#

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

std::expected<void, std::string> processImages() {
  using namespace NvUtils26::Abbreviated;

  constexpr int nImage0Width = 313;
  constexpr int nImage0Height = 317;
  constexpr int nImage1Width = 64;
  constexpr int nImage1Height = 64;

  // Structs for compile time info: width, height and channels
  using Image0 = ImageProperties<C1, W{nImage0Width}, H{nImage0Height}>;
  using Image1 = ImageProperties<C1, W{nImage1Width}, H{nImage1Height}>;

  // Add data type to info
  using ImageBuffer0_8u = Image0::WithChannelDataType<Npp8u>;
  using ImageBuffer1_8u = Image1::WithChannelDataType<Npp8u>;

  // In this example, boost::array is used for host buffers.
  // Any alternative is possible e.g.OpenCV and FFmpeg. The only required
  // interface is the memory wrapped in a std::span.
  boost::array<Npp8u, ImageBuffer1_8u::bufferSize> inputImage0;
  boost::array<Npp8u, ImageBuffer1_8u::bufferSize> inputImage1;

  if (auto result = loadRaw8BitImage(inputImage0, InputFile[0])
                        .transform_error([](const std::string& msg) {
                          return std::format("Error loading first image: {}",
                                             msg);
                        });
      !result)
    return result;

  if (auto result = loadRaw8BitImage(inputImage1, InputFile[1])
                        .transform_error([](const std::string& msg) {
                          return std::format("Error loading second image: {}",
                                             msg);
                        });
      !result)
    return result;

  // Adaptors to give raw host memory "shape". Takes the boost::array memory
  // as std::span and wraps it in a class with compile time width/height/type
  // info They also know how to copy contents to CUDA memory
  ImageBuffer0_8u::HostImageBuffer inputImage0_8u_Host(std::span{inputImage0});
  ImageBuffer1_8u::HostImageBuffer inputImage1_8u_Host(std::span{inputImage1});

  // structs used for info only.
  using ImageBuffer0_32f = Image0::WithChannelDataType<Npp32f>;
  using ImageBuffer1_32f = Image1::WithChannelDataType<Npp32f>;

  ImageBuffer0_32f::DeviceImageBuffer outputTransformImage0_32f_Device;
  ImageBuffer1_32f::DeviceImageBuffer outputTransformImage1_32f_Device;

  using ImageBuffer0_16u = Image0::WithChannelDataType<Npp16u>;
  using ImageBuffer1_16u = Image1::WithChannelDataType<Npp16u>;

  ImageBuffer0_16u::DeviceImageBuffer outputTruncatedImage0_16u_Device;
  ImageBuffer1_16u::DeviceImageBuffer outputTruncatedImage1_16u_Device;

  // The contents of boost:: a
  auto result = inputImage0_8u_Host.toDevice().transform_error(
      [](const std::string& msg) {
        return std::format("inputImageDeviceBuffer0 copying error: {}", msg);
      });

  auto inputImageDeviceBuffer0 = std::move(*result);

  ImageBuffer0_16u::DeviceImageBuffer output;

  NvUtils26::DistanceTransformPBABuffer<Image0::Width, Image0::Height>
      scratchBuffer0;

  NvUtils26::DistanceTransformPBABuffer<Image1::Width, Image0::Height>
      scratchBuffer1;

  boost::array<Npp32f, ImageBuffer0_32f::bufferSize>
      outputTransformImage0_32f_Host;
  boost::array<Npp32f, ImageBuffer0_32f::bufferSize>
      outputTransformImage1_32f_Host;

  boost::array<Npp16u, ImageBuffer0_16u::bufferSize>
      outputTruncatedImage0_16u_Host;
  boost::array<Npp16u, ImageBuffer1_16u::bufferSize>
      outputTruncatedImage1_16u_Host;

  // This is a way to get compile time quatities without angle brackets. Uses
  // deduction guides.
  NvUtils26::DeviceStridedDataBuffer buffer(Fixed::D<Npp16s>,
                                      Fixed::S<D<Npp16s> * W{nImage0Width}>,
                                      Fixed::H<nImage0Height>);

  // constexpr auto image0voronoiSize =
  //     Image0::Width * SizeOf<Npp16s> * C2 * Image0::Height;

  // constexpr auto image1voronoiSize =
  //     Image1::Width * SizeOf<Npp16s> * 2 * Image1::Height;

  // boost::array<Npp16s, image0voronoiSize.value>
  //     outputVoronoiDiagram0_16s_Host;
  // boost::array<Npp16s, image1voronoiSize.value>
  //     outputVoronoiDiagram1_16s_Host;

  // auto r = DistanceTransformPBA(inputImageDeviceBuffer0, 0, 0, {}, {}, {},
  //                               output, Image0::Size, scratchBuffer0, {});

  return {};
}

int main() {
  if (auto result = processImages(); !result) {
    std::cout << result.error().c_str() << std::endl;
    return -1;
  }

  std::cout << "Completed" << std::endl;
  return 0;
}