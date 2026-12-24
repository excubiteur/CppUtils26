#pragma once

// AMPL-inspired, strongly typed initialization for SafeArray26.
//
// Example:
//
//   using Products = AbstractIndexBaseSet<"Products">;
//   using Demand = AbstractSafeArray<"Demand", double, Products>;
//   using Price  = AbstractSafeArray<"Price", double, Products>;
//
//   auto data = Data<>{}.init<Products, Demand, Price>(
//       {{"apple", 12.0, 2.5},
//        {"pear",   7.0, 1.8}});
//
//   auto apple = data.index<Products>("apple");
//   double demand = data.get<Demand>()[apple];
//   double price  = data.get<Price>()[apple];
//   const Products& products = data.get<Products>();
//
// The index-set type identifies an initialization block. Array types identify
// the arrays belonging to that block. Each block is held by shared_ptr because
// AbstractSafeArray stores the address of its index set; moving Data must not
// invalidate that address.

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <ranges>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "Abstract.h"
#include "LinearVar.h"

namespace SafeArray26 {

namespace detail {

template <class T>
using remove_cvref_t = std::remove_cvref_t<T>;

template <class...>
inline constexpr bool dependent_false_v = false;

// -----------------------------------------------------------------------------
// Type recognition and validation
// -----------------------------------------------------------------------------

template <class T>
struct is_base_set : std::false_type {};

template <MetaUtils26::FixedString Name>
struct is_base_set<AbstractIndexBaseSet<Name>> : std::true_type {};

template <class T>
inline constexpr bool is_base_set_v = is_base_set<remove_cvref_t<T>>::value;

template <class T>
struct safe_array_traits;

template <MetaUtils26::FixedString Name, class Value, class... Sets>
struct safe_array_traits<AbstractSafeArray<Name, Value, Sets...>> {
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
  if constexpr (!is_safe_array_v<Array>) {
    return false;
  } else {
    using traits = safe_array_traits<remove_cvref_t<Array>>;
    if constexpr (traits::dimensions != 1) {
      return false;
    } else {
      return std::same_as<std::tuple_element_t<0, typename traits::index_sets>,
                          Set>;
    }
  }
}();

template <class... Ts>
struct are_unique : std::true_type {};

template <class T, class... Rest>
struct are_unique<T, Rest...>
    : std::bool_constant<((!std::same_as<T, Rest>) && ...) &&
                         are_unique<Rest...>::value> {};

template <class... Ts>
inline constexpr bool are_unique_v = are_unique<Ts...>::value;

// -----------------------------------------------------------------------------
// Initialized block storage
// -----------------------------------------------------------------------------

template <class Set, class... Arrays>
struct initialized_block {
  using set_type = Set;
  using array_types = std::tuple<Arrays...>;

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
    static_assert((std::same_as<Array, Arrays> || ...),
                  "The requested array is not in this initialization block");
    static_assert(
        (std::size_t{0} + ... + (std::same_as<Array, Arrays> ? 1u : 0u)) == 1,
        "An array type must occur only once in an initialization block");
    return std::get<Array>(arrays);
  }

  template <class Array>
  Array& array() {
    static_assert((std::same_as<Array, Arrays> || ...),
                  "The requested array is not in this initialization block");
    static_assert(
        (std::size_t{0} + ... + (std::same_as<Array, Arrays> ? 1u : 0u)) == 1,
        "An array type must occur only once in an initialization block");
    return std::get<Array>(arrays);
  }

  template <class T>
  const T& get() const {
    if constexpr (std::same_as<T, Set>) {
      return index_set;
    } else {
      return array<T>();
    }
  }

  template <class T>
  T& get() {
    if constexpr (std::same_as<T, Set>) {
      return index_set;
    } else {
      return array<T>();
    }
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
    for (std::size_t i = 0; i < p; ++i) {
      ++it;
    }
    return *it;
  }

  template <std::size_t I, class Row>
  void assign_one(const Row& row, typename Set::IndexType index) {
    std::get<I>(arrays)[index] = std::get<I + 1>(row);
  }
};

template <class Block, class Key>
struct stored_block {
  using block_type = Block;
  using set_type = typename Block::set_type;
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
    for (std::size_t i = 0; i < keys.size(); ++i) {
      if (keys[i] == key) {
        return i;
      }
    }
    throw std::out_of_range("Unknown external identifier");
  }
};

// -----------------------------------------------------------------------------
// Declared variables
// -----------------------------------------------------------------------------

template <class T>
struct is_indexed_var : std::false_type {};

template <class Model, MetaUtils26::FixedString Name, class Coefficient,
          class... Sets>
struct is_indexed_var<IndexedLinearVar<Model, Name, Coefficient, Sets...>>
    : std::true_type {};

// Takes a place in Data's block list next to the initialized blocks. It is held
// by shared_ptr because terms store the address of their variable.
template <class Var>
struct stored_var {
  using block_type = stored_var;
  using set_type = Var;  // lets Data's uniqueness check cover variables

  std::shared_ptr<Var> object;

  template <class T>
  const T& get() const {
    return *object;
  }

  template <class T>
  T& get() {
    return *object;
  }
};

template <class Block, class Model>
struct column_count {
  static std::size_t of(const Block&) { return 0; }
};

template <class Var, class Model>
struct column_count<stored_var<Var>, Model> {
  static std::size_t of(const stored_var<Var>& block) {
    if constexpr (std::same_as<typename Var::model_type, Model>) {
      return block.object->size();
    } else {
      return 0;
    }
  }
};

// -----------------------------------------------------------------------------
// Compile-time lookup of a block by one of its concrete types
// -----------------------------------------------------------------------------

template <class T, class BlockType>
struct initialized_block_has_type : std::false_type {};

template <class T, class Set, class... Arrays>
struct initialized_block_has_type<T, initialized_block<Set, Arrays...>>
    : std::bool_constant<std::same_as<T, Set> ||
                         (std::same_as<T, Arrays> || ...)> {};

template <class T, class Var>
struct initialized_block_has_type<T, stored_var<Var>> : std::is_same<T, Var> {};

template <class T, class StoredBlock>
struct block_has_type
    : initialized_block_has_type<T, typename StoredBlock::block_type> {};

template <class T, class... Blocks>
inline constexpr std::size_t matching_type_count_v =
    (std::size_t{0} + ... + (block_has_type<T, Blocks>::value ? 1u : 0u));

template <class T, std::size_t I, class... Blocks>
consteval std::size_t type_block_index_impl() {
  if constexpr (I == sizeof...(Blocks)) {
    static_assert(dependent_false_v<T>,
                  "No initialization block contains the requested type");
    return 0;
  } else {
    using B = std::tuple_element_t<I, std::tuple<Blocks...>>;
    if constexpr (block_has_type<T, B>::value) {
      return I;
    } else {
      return type_block_index_impl<T, I + 1, Blocks...>();
    }
  }
}

template <class T, class... Blocks>
inline constexpr std::size_t type_block_index_v =
    type_block_index_impl<T, 0, Blocks...>();

}  // namespace detail

// -----------------------------------------------------------------------------
// Data
// -----------------------------------------------------------------------------
//
// Data is a persistent value: init() returns a new Data with one additional
// block. Existing blocks remain shared and address-stable. An index-set type
// may identify only one block in a Data object.

template <class... Blocks>
class Data {
  static_assert(
      detail::are_unique_v<typename Blocks::set_type...>,
      "Each index-set type may identify only one initialization block");

 public:
  Data() = default;

  Data(const Data&) = delete;
  Data& operator=(const Data&) = delete;
  Data(Data&&) noexcept = default;
  Data& operator=(Data&&) noexcept = default;

  explicit Data(std::tuple<Blocks...> blocks) : m_blocks(std::move(blocks)) {}

  // Each row contains a string key followed by one value for each array.
  // The array value types are obtained from the AbstractSafeArray types, so
  // callers can use ordinary nested braced initializers without make_row().
  template <class Set, class... Arrays>
    requires detail::is_base_set_v<Set> && (sizeof...(Arrays) > 0) &&
             (detail::is_array_over_set_v<Arrays, Set> && ...) &&
             detail::are_unique_v<Arrays...> &&
             (detail::matching_type_count_v<Set, Blocks...> == 0)
  [[nodiscard]] auto init(
      std::initializer_list<
          std::tuple<std::string,
                     typename detail::safe_array_traits<Arrays>::value_type...>>
          input) const {
    using Row =
        std::tuple<std::string,
                   typename detail::safe_array_traits<Arrays>::value_type...>;

    std::vector<Row> rows(input);
    return init_rows<Set, Arrays...>(std::move(rows));
  }

  // Add a decision variable over index sets already in this Data. It takes the
  // next free columns of its model, in declaration order.
  template <class Var>
    requires detail::is_indexed_var<Var>::value &&
             (detail::matching_type_count_v<Var, Blocks...> == 0)
  [[nodiscard]] auto declare() const {
    auto object =
        make_var<Var>(static_cast<typename Var::index_sets_type*>(nullptr));
    object->m_firstIndexInModel = columns<typename Var::model_type>();

    using Stored = detail::stored_var<Var>;
    return Data<Blocks..., Stored>{std::tuple_cat(
        m_blocks, std::tuple<Stored>{Stored{std::move(object)}})};
  }

  // Number of solver columns used by a model's variables.
  template <class Model>
  [[nodiscard]] std::size_t columns() const {
    return std::apply(
        [](const auto&... block) {
          return (std::size_t{0} + ... +
                  detail::column_count<std::remove_cvref_t<decltype(block)>,
                                       Model>::of(block));
        },
        m_blocks);
  }

  // Retrieve an index set, safe array or variable directly by its concrete
  // type. The type must occur in exactly one initialized block.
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

  // Return the zero-based row position associated with an external key.
  template <class Set, class Key>
    requires(detail::matching_type_count_v<Set, Blocks...> == 1)
  [[nodiscard]] std::size_t position(const Key& key) const {
    constexpr auto i = detail::type_block_index_v<Set, Blocks...>;
    return std::get<i>(m_blocks).position(key);
  }

  // Return the index-set value corresponding to an external key.
  template <class Set, class Key>
    requires(detail::matching_type_count_v<Set, Blocks...> == 1)
  [[nodiscard]] auto index(const Key& key) const {
    const auto p = position<Set>(key);
    const auto& index_set = get<Set>();

    auto it = index_set.begin();
    for (std::size_t i = 0; i < p; ++i) {
      ++it;
    }
    return *it;
  }

  template <class Set, class Key>
    requires(detail::matching_type_count_v<Set, Blocks...> == 1)
  [[nodiscard]] bool contains(const Key& key) const {
    constexpr auto i = detail::type_block_index_v<Set, Blocks...>;
    const auto& keys = std::get<i>(m_blocks).keys;

    return std::any_of(keys.begin(), keys.end(), [&](const auto& stored_key) {
      return stored_key == key;
    });
  }

  template <class Set>
    requires(detail::matching_type_count_v<Set, Blocks...> == 1)
  [[nodiscard]] std::size_t size() const {
    return get<Set>().cardinality();
  }

  // Convenience access when both the set and array types are useful at the
  // call site. In most cases get<Array>() is shorter.
  template <class Set, class Array>
    requires(detail::matching_type_count_v<Set, Blocks...> == 1) &&
            detail::is_array_over_set_v<Array, Set>
  [[nodiscard]] const Array& array() const {
    return get<Array>();
  }

  template <class Set, class Array>
    requires(detail::matching_type_count_v<Set, Blocks...> == 1) &&
            detail::is_array_over_set_v<Array, Set>
  [[nodiscard]] Array& array() {
    return get<Array>();
  }

  [[nodiscard]] static constexpr std::size_t block_count() noexcept {
    return sizeof...(Blocks);
  }

 private:
  template <class Var, class... Sets>
  [[nodiscard]] auto make_var(std::tuple<const Sets*...>*) const {
    return std::make_shared<Var>(get<Sets>()...);
  }

  template <class Set, class... Arrays, class Key, class... Values>
  [[nodiscard]] auto init_rows(
      std::vector<std::tuple<Key, Values...>> rows) const {
    using Block = detail::initialized_block<Set, Arrays...>;
    using Stored = detail::stored_block<Block, Key>;

    static_assert(sizeof...(Values) == sizeof...(Arrays),
                  "Each row must contain one key and one value per array");

    std::vector<Key> keys;
    keys.reserve(rows.size());

    for (const auto& row : rows) {
      const auto& key = std::get<0>(row);

      if (std::find(keys.begin(), keys.end(), key) != keys.end()) {
        throw std::invalid_argument(
            "Duplicate external identifier in initialization block");
      }

      keys.push_back(key);
    }

    auto object = std::make_shared<Block>(rows);
    Stored stored{std::move(object), std::move(keys)};

    return Data<Blocks..., Stored>{
        std::tuple_cat(m_blocks, std::tuple<Stored>{std::move(stored)})};
  }

  std::tuple<Blocks...> m_blocks;
};

template <typename T>
const auto& GetModelData(const auto& data) {
  return data.template get<T>();
}

}  // namespace SafeArray26