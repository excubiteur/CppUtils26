#pragma once

// AMPL-inspired, strongly typed initialization for SafeArray26.
//
// Example:
//   struct ProductID {};
//   struct DemandID {};
//   using Products = AbstractIndexBaseSet<"Products">;
//   using Demand  = AbstractSafeArray<double, Products>;
//
//   auto data = Data<>{}
//       .init<ProductID, Products, Demand>({
//           std::tuple{std::string{"apple"}, 12.0},
//           std::tuple{std::string{"pear"}, 7.0}
//       });
//
//   const auto& products = data.get<ProductID>().index_set;
//   auto apple = data.index<ProductID>("apple");
//   double d = data.array<ProductID, Demand>()[apple];
//
// Every init block owns its index set and arrays in a shared heap allocation.
// This is intentional: AbstractSafeArray stores the addresses of its index
// sets, so moving or copying Data must not invalidate those addresses.

#include <concepts>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <memory>
#include <ranges>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "Abstract.h"

namespace SafeArray26 {

template <class PriorData, class ExternalID, class Set, class... Arrays>
class IncrementalInitializer;

namespace detail {

template <class T>
using remove_cvref_t = std::remove_cvref_t<T>;

template <class T>
struct is_base_set : std::false_type {};

template <MetaUtils26::FixedString Name>
struct is_base_set<AbstractIndexBaseSet<Name>> : std::true_type {};

template <class T>
inline constexpr bool is_base_set_v = is_base_set<remove_cvref_t<T>>::value;

template <class T>
struct safe_array_traits;

template <class Value, class... Sets>
struct safe_array_traits<AbstractSafeArray<Value, Sets...>> {
  using value_type = Value;
  using index_sets = std::tuple<Sets...>;
  static constexpr std::size_t dimensions = sizeof...(Sets);
};

template <class T, class = void>
struct is_safe_array : std::false_type {};

template <class T>
struct is_safe_array<
    T, std::void_t<typename safe_array_traits<remove_cvref_t<T>>::value_type>>
    : std::true_type {};

template <class T>
inline constexpr bool is_safe_array_v = is_safe_array<T>::value;

template <class Array, class Set>
inline constexpr bool is_array_over_set_v = [] {
  if constexpr (!is_safe_array_v<Array>)
    return false;
  else {
    using traits = safe_array_traits<remove_cvref_t<Array>>;
    if constexpr (traits::dimensions != 1)
      return false;
    else
      return std::same_as<std::tuple_element_t<0, typename traits::index_sets>,
                          Set>;
  }
}();

template <class T>
concept tuple_like =
    requires { typename std::tuple_size<remove_cvref_t<T>>::type; };

template <class ExternalID, class... Blocks>
inline constexpr bool has_external_id_v =
    (std::same_as<ExternalID, typename Blocks::external_id_type> || ...);

template <class ExternalID, class... Blocks>
inline constexpr std::size_t external_block_count_v =
    (std::size_t{0} + ... +
     (std::same_as<ExternalID, typename Blocks::external_id_type> ? 1u : 0u));

template <class... Blocks>
consteval bool unique_external_ids() {
  constexpr std::size_t n = sizeof...(Blocks);
  if constexpr (n < 2)
    return true;
  else {
    using ids = std::tuple<typename Blocks::external_id_type...>;
    return []<std::size_t... I>(std::index_sequence<I...>) {
      return (([]<std::size_t A, class Tuple, std::size_t... J>(
                   std::index_sequence<J...>) {
                return (
                    (!std::same_as<std::tuple_element_t<A, Tuple>,
                                   std::tuple_element_t<A + 1 + J, Tuple>>) &&
                    ...);
              }.template
               operator()<I, ids>(std::make_index_sequence<n - I - 1>{})) &&
              ...);
    }(std::make_index_sequence<n - 1>{});
  }
}

template <class ExternalID, std::size_t I, class... Blocks>
consteval std::size_t block_index_impl() {
  if constexpr (I == sizeof...(Blocks)) {
    static_assert(sizeof...(Blocks) == static_cast<std::size_t>(-1),
                  "No initialization block exists for this ExternalID");
    return 0;
  } else {
    using block = std::tuple_element_t<I, std::tuple<Blocks...>>;
    if constexpr (std::same_as<ExternalID, typename block::external_id_type>)
      return I;
    else
      return block_index_impl<ExternalID, I + 1, Blocks...>();
  }
}

template <class ExternalID, class... Blocks>
inline constexpr std::size_t block_index_v =
    block_index_impl<ExternalID, 0, Blocks...>();

template <class Set, class... Arrays>
struct initialized_block {
  Set index_set;
  std::tuple<Arrays...> arrays;

  template <class Row>
  explicit initialized_block(const std::vector<Row>& rows)
      : index_set(rows.size()),
        arrays(make_arrays(std::index_sequence_for<Arrays...>{})) {
    populate(rows, std::index_sequence_for<Arrays...>{});
  }

  template <class Array>
  const Array& array() const {
    return std::get<Array>(arrays);
  }
  template <class Array>
  Array& array() {
    return std::get<Array>(arrays);
  }

  template <class T>
  const T& get() const {
    if constexpr (std::same_as<T, Set>)
      return index_set;
    else
      return std::get<T>(arrays);
  }

  template <class T>
  T& get() {
    if constexpr (std::same_as<T, Set>)
      return index_set;
    else
      return std::get<T>(arrays);
  }

 private:
  template <std::size_t... I>
  auto make_arrays(std::index_sequence<I...>) {
    return std::tuple<Arrays...>{(static_cast<void>(I), Arrays{index_set})...};
  }

  template <class Row, std::size_t... I>
  void populate(const std::vector<Row>& rows, std::index_sequence<I...>) {
    for (std::size_t p = 0; p < rows.size(); ++p) {
      const auto index = index_at(p);
      (assign_one<I>(rows[p], index), ...);
    }
  }

  typename Set::IndexType index_at(std::size_t p) const {
    auto it = index_set.begin();
    for (std::size_t i = 0; i < p; ++i) ++it;
    return *it;
  }

  template <std::size_t I, class Row>
  void assign_one(const Row& row, typename Set::IndexType index) {
    std::get<I>(arrays)[index] = std::get<I + 1>(row);
  }
};

template <class ExternalID, class Block, class Key>
struct stored_block {
  using external_id_type = ExternalID;
  using block_type = Block;
  using key_type = Key;

  std::shared_ptr<Block> object;
  std::vector<Key> keys;

  template <class T>
  const T& get() const {
    return object->template get<T>();
  }

  template <class T>
  T& get() {
    return object->template get<T>();
  }

  template <class Query>
  [[nodiscard]] std::size_t position(const Query& key) const {
    for (std::size_t i = 0; i < keys.size(); ++i)
      if (keys[i] == key) return i;
    throw std::out_of_range("Unknown external identifier");
  }
};

template <class ExternalID, class... Blocks>
using block_t = std::tuple_element_t<block_index_v<ExternalID, Blocks...>,
                                     std::tuple<Blocks...>>;

template <class T, class BlockType>
struct initialized_block_has_type : std::false_type {};

template <class T, class Set, class... Arrays>
struct initialized_block_has_type<T, initialized_block<Set, Arrays...>>
    : std::bool_constant<std::same_as<T, Set> ||
                         (std::same_as<T, Arrays> || ...)> {};

template <class T, class StoredBlock>
struct block_has_type
    : initialized_block_has_type<T, typename StoredBlock::block_type> {};

template <class T, class... Blocks>
inline constexpr std::size_t matching_type_count_v =
    (std::size_t{0} + ... + (block_has_type<T, Blocks>::value ? 1u : 0u));

template <class T, std::size_t I, class... Blocks>
consteval std::size_t type_block_index_impl() {
  if constexpr (I == sizeof...(Blocks)) {
    static_assert(sizeof...(Blocks) == static_cast<std::size_t>(-1),
                  "No initialization block contains the requested type");
    return 0;
  } else {
    using B = std::tuple_element_t<I, std::tuple<Blocks...>>;
    if constexpr (block_has_type<T, B>::value)
      return I;
    else
      return type_block_index_impl<T, I + 1, Blocks...>();
  }
}

template <class T, class... Blocks>
inline constexpr std::size_t type_block_index_v =
    type_block_index_impl<T, 0, Blocks...>();

}  // namespace detail

// Data is a persistent value: init() returns a new Data with one additional
// block, while existing blocks remain shared and address-stable.
template <class... Blocks>
class Data {
  static_assert(detail::unique_external_ids<Blocks...>(),
                "Every initialization block must have a distinct ExternalID");

 public:
  Data() = default;
  Data(const Data&) = delete;
  Data& operator=(const Data&) = delete;
  Data(Data&&) noexcept = default;
  Data& operator=(Data&&) noexcept = default;

  explicit Data(std::tuple<Blocks...> blocks) : m_blocks(std::move(blocks)) {}

  // Each row is (external identifier, one value for each one-dimensional
  // safe array). The arrays are indexed by the newly created IndexSet.
  template <class ExternalID, class Set, class... Arrays>
  [[nodiscard]] auto initializer() &&;

  template <class ExternalID, class Set, class... Arrays, class Key,
            class... Values>
  [[nodiscard]] auto init_rows(
      std::vector<std::tuple<Key, Values...>> rows) const {
    static_assert(!detail::has_external_id_v<ExternalID, Blocks...>,
                  "An ExternalID may only be initialized once");
    using Row = std::tuple<Key, Values...>;
    using KeyType = detail::remove_cvref_t<Key>;
    using Block = detail::initialized_block<Set, Arrays...>;
    using Stored = detail::stored_block<ExternalID, Block, KeyType>;
    static_assert(sizeof...(Values) == sizeof...(Arrays),
                  "Each row must contain one external identifier and one value "
                  "per array");
    static_assert(
        []<std::size_t... I>(std::index_sequence<I...>) {
          return (std::assignable_from<
                      typename detail::safe_array_traits<
                          detail::remove_cvref_t<Arrays>>::value_type&,
                      decltype(std::get<I + 1>(std::declval<const Row&>()))> &&
                  ...);
        }(std::index_sequence_for<Arrays...>{}),
        "Each row value must be assignable to its corresponding safe-array "
        "value_type");
    std::vector<KeyType> keys;
    keys.reserve(rows.size());
    for (const auto& row : rows) {
      const auto& key = std::get<0>(row);
      if (std::ranges::find(keys, key) != keys.end())
        throw std::invalid_argument(
            "Duplicate external identifier in initialization block");
      keys.push_back(key);
    }
    auto object = std::make_shared<Block>(rows);
    Stored stored{std::move(object), std::move(keys)};
    return Data<Blocks..., Stored>{
        std::tuple_cat(m_blocks, std::tuple<Stored>{std::move(stored)})};
  }

  template <class ExternalID, class Set, class A1, class Key, class V1>
    requires detail::is_base_set_v<Set> &&
             (detail::is_array_over_set_v<A1, Set>) &&
             std::equality_comparable<detail::remove_cvref_t<Key>>
  [[nodiscard]] auto init(
      std::initializer_list<std::tuple<Key, V1>> input) const {
    return init_rows<ExternalID, Set, A1>(
        std::vector<std::tuple<Key, V1>>(input));
  }

  template <class ExternalID, class Set, class A1, class A2, class Key,
            class V1, class V2>
    requires detail::is_base_set_v<Set> &&
             (detail::is_array_over_set_v<A1, Set> &&
              detail::is_array_over_set_v<A2, Set>) &&
             std::equality_comparable<detail::remove_cvref_t<Key>>
  [[nodiscard]] auto init(
      std::initializer_list<std::tuple<Key, V1, V2>> input) const {
    return init_rows<ExternalID, Set, A1, A2>(
        std::vector<std::tuple<Key, V1, V2>>(input));
  }

  template <class ExternalID, class Set, class A1, class A2, class A3,
            class Key, class V1, class V2, class V3>
    requires detail::is_base_set_v<Set> &&
             (detail::is_array_over_set_v<A1, Set> &&
              detail::is_array_over_set_v<A2, Set> &&
              detail::is_array_over_set_v<A3, Set>) &&
             std::equality_comparable<detail::remove_cvref_t<Key>>
  [[nodiscard]] auto init(
      std::initializer_list<std::tuple<Key, V1, V2, V3>> input) const {
    return init_rows<ExternalID, Set, A1, A2, A3>(
        std::vector<std::tuple<Key, V1, V2, V3>>(input));
  }

  template <class ExternalID, class Set, class A1, class A2, class A3, class A4,
            class Key, class V1, class V2, class V3, class V4>
    requires detail::is_base_set_v<Set> &&
             (detail::is_array_over_set_v<A1, Set> &&
              detail::is_array_over_set_v<A2, Set> &&
              detail::is_array_over_set_v<A3, Set> &&
              detail::is_array_over_set_v<A4, Set>) &&
             std::equality_comparable<detail::remove_cvref_t<Key>>
  [[nodiscard]] auto init(
      std::initializer_list<std::tuple<Key, V1, V2, V3, V4>> input) const {
    return init_rows<ExternalID, Set, A1, A2, A3, A4>(
        std::vector<std::tuple<Key, V1, V2, V3, V4>>(input));
  }

  template <class ExternalID, class Set, class A1, class A2, class A3, class A4,
            class A5, class Key, class V1, class V2, class V3, class V4,
            class V5>
    requires detail::is_base_set_v<Set> &&
             (detail::is_array_over_set_v<A1, Set> &&
              detail::is_array_over_set_v<A2, Set> &&
              detail::is_array_over_set_v<A3, Set> &&
              detail::is_array_over_set_v<A4, Set> &&
              detail::is_array_over_set_v<A5, Set>) &&
             std::equality_comparable<detail::remove_cvref_t<Key>>
  [[nodiscard]] auto init(
      std::initializer_list<std::tuple<Key, V1, V2, V3, V4, V5>> input) const {
    return init_rows<ExternalID, Set, A1, A2, A3, A4, A5>(
        std::vector<std::tuple<Key, V1, V2, V3, V4, V5>>(input));
  }

  // Retrieve an index set or safe array directly by its concrete type.
  // On a const Data object this always returns const T&.
  template <class T>
    requires(detail::matching_type_count_v<T, Blocks...> == 1)
  [[nodiscard]] const T& get() const {
    constexpr auto i = detail::type_block_index_v<T, Blocks...>;
    return std::get<i>(m_blocks).template get<T>();
  }

  template <class T>
    requires(detail::matching_type_count_v<T, Blocks...> == 1)
  [[nodiscard]] T& get() {
    constexpr auto i = detail::type_block_index_v<T, Blocks...>;
    return std::get<i>(m_blocks).template get<T>();
  }

  template <class ExternalID>
    requires(detail::external_block_count_v<ExternalID, Blocks...> == 1)
  [[nodiscard]] const auto& get() const {
    constexpr auto i = detail::block_index_v<ExternalID, Blocks...>;
    return *std::get<i>(m_blocks).object;
  }

  template <class ExternalID>
    requires(detail::external_block_count_v<ExternalID, Blocks...> == 1)
  [[nodiscard]] auto& get() {
    constexpr auto i = detail::block_index_v<ExternalID, Blocks...>;
    return *std::get<i>(m_blocks).object;
  }

  template <class ExternalID, class Key>
  [[nodiscard]] std::size_t position(const Key& key) const {
    constexpr auto i = detail::block_index_v<ExternalID, Blocks...>;
    const auto& stored = std::get<i>(m_blocks);
    return stored.position(key);
  }

  template <class ExternalID, class Key>
  [[nodiscard]] auto index(const Key& key) const {
    const auto& block = get<ExternalID>();
    const auto p = position<ExternalID>(key);
    auto it = block.index_set.begin();
    for (std::size_t i = 0; i < p; ++i) ++it;
    return *it;
  }

  template <class ExternalID, class Key>
  [[nodiscard]] bool contains(const Key& key) const {
    constexpr auto i = detail::block_index_v<ExternalID, Blocks...>;
    const auto& keys = std::get<i>(m_blocks).keys;
    return std::ranges::any_of(
        keys, [&](const auto& stored_key) { return stored_key == key; });
  }

  template <class ExternalID>
  [[nodiscard]] std::size_t size() const {
    return get<ExternalID>().index_set.cardinality();
  }

  template <class ExternalID, class Array>
  [[nodiscard]] const Array& array() const {
    return get<ExternalID>().template array<Array>();
  }

  template <class ExternalID, class Array>
  [[nodiscard]] Array& array() {
    return get<ExternalID>().template array<Array>();
  }

  [[nodiscard]] static constexpr std::size_t block_count() noexcept {
    return sizeof...(Blocks);
  }

 private:
  std::tuple<Blocks...> m_blocks;
};

// Incremental counterpart to init(). The first addRow() fixes the external
// key and value types; later rows must use compatible types.
template <class PriorData, class ExternalID, class Set, class... Arrays>
class IncrementalInitializer {
 public:
  explicit IncrementalInitializer(PriorData&& prior)
      : m_prior(std::move(prior)) {}

  IncrementalInitializer(const IncrementalInitializer&) = delete;
  IncrementalInitializer& operator=(const IncrementalInitializer&) = delete;
  IncrementalInitializer(IncrementalInitializer&&) noexcept = default;
  IncrementalInitializer& operator=(IncrementalInitializer&&) noexcept =
      default;

  template <class Key, class... Values>
    requires(sizeof...(Values) == sizeof...(Arrays))
  [[nodiscard]] auto addRow(Key&& key, Values&&... values) && {
    using KeyType = std::decay_t<Key>;
    using Row = std::tuple<KeyType, std::decay_t<Values>...>;
    std::vector<Row> rows;
    rows.emplace_back(std::forward<Key>(key), std::forward<Values>(values)...);
    return Rows<KeyType, std::decay_t<Values>...>{std::move(m_prior),
                                                  std::move(rows)};
  }

  template <class Key, class... Values>
    requires(sizeof...(Values) == sizeof...(Arrays))
  [[nodiscard]] auto addRow(Key&& key, Values&&... values) & {
    return std::move(*this).addRow(std::forward<Key>(key),
                                   std::forward<Values>(values)...);
  }

 private:
  template <class Key, class... Values>
  class Rows {
   public:
    using Row = std::tuple<Key, Values...>;
    Rows(PriorData&& prior, std::vector<Row>&& rows)
        : m_prior(std::move(prior)), m_rows(std::move(rows)) {}

    Rows(const Rows&) = delete;
    Rows& operator=(const Rows&) = delete;
    Rows(Rows&&) noexcept = default;
    Rows& operator=(Rows&&) noexcept = default;

    template <class K, class... Vs>
      requires(sizeof...(Vs) == sizeof...(Arrays))
    Rows&& addRow(K&& key, Vs&&... values) & {
      m_rows.emplace_back(std::forward<K>(key), std::forward<Vs>(values)...);
      return std::move(*this);
    }

    template <class K, class... Vs>
      requires(sizeof...(Vs) == sizeof...(Arrays))
    Rows&& addRow(K&& key, Vs&&... values) && {
      m_rows.emplace_back(std::forward<K>(key), std::forward<Vs>(values)...);
      return std::move(*this);
    }

    [[nodiscard]] auto finalize() && {
      return m_prior.template init_rows<ExternalID, Set, Arrays...>(
          std::move(m_rows));
    }

    [[nodiscard]] auto freeze() && { return std::move(*this).finalize(); }

    [[nodiscard]] std::size_t rowCount() const noexcept {
      return m_rows.size();
    }

   private:
    PriorData m_prior;
    std::vector<Row> m_rows;
  };

  PriorData m_prior;
};

template <class... Blocks>
template <class ExternalID, class Set, class... Arrays>
auto Data<Blocks...>::initializer() && {
  return IncrementalInitializer<Data<Blocks...>, ExternalID, Set, Arrays...>{
      std::move(*this)};
}

}  // namespace SafeArray26
