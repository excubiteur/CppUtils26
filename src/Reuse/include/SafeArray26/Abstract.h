#pragma once

#include <MetaUtils26/FixedString.h>

#include <boost/dynamic_bitset.hpp>

namespace SafeArray26 {

template <typename AbstractIndexSetT>
class AbstractIndexIterator;

template <typename AbstractIndexSetT>
class AbstractIndex {
 public:
  using SetType = AbstractIndexSetT;

  AbstractIndex() = default;
  std::size_t position() const noexcept { return m_index; }
  const AbstractIndexSetT* set() const noexcept { return m_set; }

  friend bool operator==(const AbstractIndex& a, const AbstractIndex& b) {
    return a.m_set == b.m_set && a.m_index == b.m_index;
  }

 private:
  friend class AbstractIndexIterator<AbstractIndexSetT>;
  friend AbstractIndexSetT;
  AbstractIndex(const AbstractIndexSetT* set, std::size_t index)
      : m_set(set), m_index(index) {}

  const AbstractIndexSetT* m_set = nullptr;
  std::size_t m_index = 0;
};

template <typename AbstractIndexSetT>
class AbstractIndexIterator {
 public:
  using value_type = AbstractIndex<AbstractIndexSetT>;

  value_type operator*() const { return value_type(m_set, m_index); }
  AbstractIndexIterator& operator++() {
    ++m_index;
    return *this;
  }
  bool operator!=(const AbstractIndexIterator& other) const {
    return m_set != other.m_set || m_index != other.m_index;
  }
  bool operator==(const AbstractIndexIterator& other) const {
    return !(*this != other);
  }

 private:
  friend AbstractIndexSetT;
  AbstractIndexIterator(const AbstractIndexSetT* set, std::size_t index)
      : m_set(set), m_index(index) {}
  const AbstractIndexSetT* m_set;
  std::size_t m_index;
};

template <MetaUtils26::FixedString UniqueName>
class AbstractIndexSet {
 public:
  using type = AbstractIndexSet<UniqueName>;
  using IndexType = AbstractIndex<type>;
  static constexpr auto name = UniqueName;

  explicit AbstractIndexSet(std::size_t cardinality = 0)
      : m_cardinality(cardinality) {}

  std::size_t cardinality() const noexcept { return m_cardinality; }
  AbstractIndexIterator<type> begin() const { return {this, 0}; }
  AbstractIndexIterator<type> end() const { return {this, m_cardinality}; }

 protected:
  void setCardinality(std::size_t n) noexcept { m_cardinality = n; }

 private:
  std::size_t m_cardinality = 0;
};

template <MetaUtils26::FixedString UniqueName>
class AbstractIndexBaseSet : public AbstractIndexSet<UniqueName> {
 public:
  using Base = AbstractIndexSet<UniqueName>;
  using IndexType = typename Base::IndexType;
  explicit AbstractIndexBaseSet(std::size_t cardinality = 0)
      : Base(cardinality) {}
};

template <MetaUtils26::FixedString UniqueName, typename Superset>
class AbstractIndexSubset : public AbstractIndexSet<UniqueName> {
 public:
  using Base = AbstractIndexSet<UniqueName>;
  using IndexType = typename Base::IndexType;
  using SuperIndex = typename Superset::IndexType;

  explicit AbstractIndexSubset(const Superset& superset)
      : Base(0),
        m_superset(&superset),
        m_supersetMembers(superset.cardinality()) {}

  // Add/remove members by their index in the superset.
  void insert(SuperIndex index) {
    checkSupersetIndex(index);
    if (!m_supersetMembers.test(index.position())) {
      m_supersetMembers.set(index.position());
      Base::setCardinality(m_supersetMembers.count());
    }
  }
  void erase(SuperIndex index) {
    checkSupersetIndex(index);
    if (m_supersetMembers.test(index.position())) {
      m_supersetMembers.reset(index.position());
      Base::setCardinality(m_supersetMembers.count());
    }
  }
  bool contains(SuperIndex index) const {
    checkSupersetIndex(index);
    return m_supersetMembers.test(index.position());
  }
  const Superset& superset() const noexcept { return *m_superset; }

 private:
  void checkSupersetIndex(SuperIndex index) const {
    if (index.set() != m_superset ||
        index.position() >= m_superset->cardinality())
      throw std::invalid_argument("Index does not belong to this superset");
  }

  const Superset* m_superset;
  boost::dynamic_bitset<> m_supersetMembers;
};

template <MetaUtils26::FixedString UniqueName,
          typename T,
          typename... AbstractIndexSets>
class AbstractSafeArray {
  static_assert(sizeof...(AbstractIndexSets) > 0,
                "An AbstractSafeArray needs at least one index set");

 public:
  using value_type = T;
  static constexpr auto name = UniqueName;

  explicit AbstractSafeArray(const AbstractIndexSets&... sets)
      : m_setAddresses{static_cast<const void*>(&sets)...},
        m_dimensions{sets.cardinality()...},
        m_items(arraySize(m_dimensions)) {}

  T& operator[](typename AbstractIndexSets::IndexType... indexes) {
    return m_items[linearIndex(indexes...)];
  }

  const T& operator[](typename AbstractIndexSets::IndexType... indexes) const {
    return m_items[linearIndex(indexes...)];
  }

  std::size_t size() const noexcept {
    return m_items.size();
  }

 private:
  static std::size_t arraySize(const std::vector<std::size_t>& dims) {
    std::size_t result = 1;

    for (auto d : dims) {
      if (d != 0 && result > static_cast<std::size_t>(-1) / d)
        throw std::length_error("AbstractSafeArray is too large");

      result *= d;
    }

    return result;
  }

  std::size_t linearIndex(
      typename AbstractIndexSets::IndexType... indexes) const {
    const void* indexSets[] = {indexes.set()...};
    const std::size_t positions[] = {indexes.position()...};

    std::size_t result = 0;

    for (std::size_t i = 0; i < sizeof...(AbstractIndexSets); ++i) {
      if (indexSets[i] != m_setAddresses[i])
        throw std::invalid_argument(
            "Array index belongs to a different index set");

      if (positions[i] >= m_dimensions[i])
        throw std::out_of_range("Array index is out of range");

      result = result * m_dimensions[i] + positions[i];
    }

    return result;
  }

  const void* m_setAddresses[sizeof...(AbstractIndexSets)];
  std::vector<std::size_t> m_dimensions;
  std::vector<T> m_items;
};

}  // namespace SafeArray26