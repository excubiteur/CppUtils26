#pragma once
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

#include <MetaUtils26/FixedString.h>

#include <boost/dynamic_bitset/dynamic_bitset.hpp>
#include <cstddef>
#include <vector>

namespace MILP26 {

class BaseAbstractIndexSet {
  std::size_t m_cardinality;
};

template <typename T>
class AbstractIndexSubset {
  T* m_superset;
  // bitset
};

template <typename T>
class SparseAbstractIndexSubset {
  T* m_superset;
};

template <typename T>
class DenseAbstractIndexSubset {
  T* m_superset;
  // bitset
};

template <typename T, MetaUtils26::FixedString Name>
class TypedAbstractIndexSet : public T {
 public:
  using T::T;
};

template <typename T, typename... IndexTypes>
struct SafeArray {
  std::vector<T> m_elements;
  T operator[](IndexTypes...) {}
};

class ExternalIndexIdentifier {};

template <typename T, typename... ExternalIndexes>
class ExternallyIndexedSafeArray {
 public:
  auto commit() {}
};

}  // namespace MILP26