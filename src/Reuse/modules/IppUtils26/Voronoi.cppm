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

#include <boost/array.hpp>
#include <limits>
#include <cstddef>
#include <ipp/ippdefs.h>

export module IppUtils26:Voronoi;

export import ImageUtils26;

// IPP has no Voronoi output, so this is plain C++ (not IPP): the exact two pass
// algorithm of Felzenszwalb and Huttenlocher, keeping track of the closest site.

export namespace IppUtils26 {

// Writes the (x, y) of the closest site for every pixel, or (-1, -1) if the
// image has no sites
template <auto Width, auto Height, auto Stride>
void VoronoiDiagram(
    const ImageUtils26::ImageBufferAdaptor<Ipp8u, ImageUtils26::Channels::C1, Width, Height>& src,
    Ipp8u minSiteValue, Ipp8u maxSiteValue,
    ImageUtils26::StridedDataBufferAdaptor<Ipp16s, Stride,
                          ImageUtils26::FixedHeight<Height.value>>& voronoi) {
  constexpr int width = Width.value;
  constexpr int height = Height.value;
  static_assert(Stride.value >= width * 2 * sizeof(Ipp16s),
                "Voronoi buffer is too small");

  // First pass: row of the closest site within each column, -1 if none
  boost::array<Ipp16s, std::size_t{width} * height> siteRow;
  const auto isSite = [&](int x, int y) {
    const Ipp8u v = src.ptr()[y * width + x];
    return v >= minSiteValue && v <= maxSiteValue;
  };

  for (int x = 0; x < width; ++x) {
    int last = -1;
    for (int y = 0; y < height; ++y) {
      if (isSite(x, y)) last = y;
      siteRow[y * width + x] = last;
    }
    last = -1;
    for (int y = height - 1; y >= 0; --y) {
      if (isSite(x, y)) last = y;
      const int above = siteRow[y * width + x];
      if (last >= 0 && (above < 0 || last - y < y - above))
        siteRow[y * width + x] = last;
    }
  }

  // Second pass: lower envelope of parabolas along each row
  boost::array<int, width> column;
  boost::array<double, width> start;

  for (int y = 0; y < height; ++y) {
    const auto cost = [&](int q) {
      const double dy = y - siteRow[y * width + q];
      return dy * dy + double(q) * q;
    };

    int k = -1;
    for (int q = 0; q < width; ++q) {
      if (siteRow[y * width + q] < 0) continue;
      double s = -std::numeric_limits<double>::infinity();
      while (k >= 0) {
        s = (cost(q) - cost(column[k])) / (2.0 * (q - column[k]));
        if (s > start[k]) break;
        --k;
      }
      ++k;
      column[k] = q;
      start[k] = k == 0 ? -std::numeric_limits<double>::infinity() : s;
    }

    auto* row = reinterpret_cast<Ipp16s*>(
        reinterpret_cast<Ipp8u*>(voronoi.ptr()) + y * Stride.value);
    for (int x = 0, i = 0; x < width; ++x) {
      while (i < k && start[i + 1] < x) ++i;
      row[2 * x] = k < 0 ? -1 : column[i];
      row[2 * x + 1] = k < 0 ? -1 : siteRow[y * width + column[i]];
    }
  }
}

}  // namespace IppUtils26
