// Intel IPP version of the NPP distance transform sample. Everything is in host
// memory, held in boost::array and given "shape" by the same adaptors.
#include <IppUtils26/Abbreviated.h>

// Light wrappers for host memory, specifying image and buffer properties
#include <IppUtils26/HostImageBuffer.h>
#include <IppUtils26/HostStridedDataBuffer.h>

// Looks up the IPP function from the buffer types with C++26 reflection
#include <IppUtils26/Filtering.h>

// IPP only computes distances: the Voronoi diagram is our own code
#include <IppUtils26/Voronoi.h>

#include <boost/array.hpp>

#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <span>
#include <string>

const auto path = std::filesystem::path("../images/");
const std::filesystem::path InputFile[]{
    path / "Dolphin1_313x317_8u.raw", path / "TestImage3_diamond_64x64_8u.raw"};

// Error handling here is with std::expected rather than exceptions
std::expected<void, std::string> loadRaw8BitImage(
    std::span<Ipp8u> pImage, const std::filesystem::path& path) {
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

struct OutputFiles {
  std::filesystem::path truncated, voronoi, exact;
};

template <typename Image>
std::expected<void, std::string> processImage(
    const std::filesystem::path& input, const OutputFiles& outputs) {
  using namespace IppUtils26::Abbreviated;

  // Add data type to info. Structs used for info only.
  using ImageBuffer8u = typename Image::template WithChannelDataType<Ipp8u>;
  using ImageBuffer16u = typename Image::template WithChannelDataType<Ipp16u>;
  using ImageBuffer32f = typename Image::template WithChannelDataType<Ipp32f>;

  boost::array<Ipp8u, ImageBuffer8u::elementCount> inputMemory;

  if (auto result = loadRaw8BitImage(inputMemory, input); !result)
    return result;

  boost::array<Ipp16u, ImageBuffer16u::elementCount> truncatedMemory;
  boost::array<Ipp32f, ImageBuffer32f::elementCount> exactMemory;
  // Two interleaved Ipp16s values (x, y) per pixel
  boost::array<Ipp16s, 2 * ImageBuffer16u::elementCount> voronoiMemory;

  typename ImageBuffer8u::HostImageBuffer src(std::span{inputMemory});
  typename ImageBuffer16u::HostImageBuffer truncated(
      std::span{truncatedMemory});
  typename ImageBuffer32f::HostImageBuffer exact(std::span{exactMemory});

  IppUtils26::HostStridedDataBuffer<
      Ipp16s,
      ImageUtils26::FixedStrideInBytes<SizeOfPixelChannel<Ipp16s> * C2 * Image::Width>,
      ImageUtils26::FixedHeight<Image::Height.value>>
      voronoi(std::span<Ipp16s>{voronoiMemory});

  IppUtils26::DistanceTransformBuffer<Image::Width, Image::Height> scratch;

  auto transformed =
      IppUtils26::DistanceTransform(src, exact, scratch).and_then([&](auto&&) {
        return IppUtils26::Truncate(exact, truncated);
      });
  if (!transformed) return std::unexpected{transformed.error()};

  IppUtils26::VoronoiDiagram(src, 0, 0, voronoi);

  return saveRaw(std::as_bytes(std::span{truncatedMemory}), outputs.truncated)
      .and_then([&] {
        return saveRaw(std::as_bytes(std::span{voronoiMemory}),
                       outputs.voronoi);
      })
      .and_then([&] {
        return saveRaw(std::as_bytes(std::span{exactMemory}), outputs.exact);
      });
}

std::expected<void, std::string> processImages() {
  using namespace IppUtils26::Abbreviated;

  // Structs for compile time info: width, height and channels
  using Image0 = ImageProperties<C1, W{313}, H{317}>;
  using Image1 = ImageProperties<C1, W{64}, H{64}>;

  const OutputFiles outputs0{
      path / "DistanceTransformTruncated_Dolphin1_313x317_16u.raw",
      path / "DistanceTransformVoronoi_Dolphin1_626x317_16s.raw",
      path / "DistanceTransformTrue_Dolphin1_313x317_32f.raw"};
  const OutputFiles outputs1{
      path / "DistanceTransformTruncated_TestImage3_diamond_64x64_16u.raw",
      path / "DistanceTransformVoronoi_TestImage3_128x64_16s.raw",
      path / "DistanceTransformTrue_TestImage3_diamond_64x64_32f.raw"};

  return processImage<Image0>(InputFile[0], outputs0).and_then([&] {
    return processImage<Image1>(InputFile[1], outputs1);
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
