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

export module SafeArray26:Initialize;

import std;
import :Abstract;
import :LinearVar;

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

// Not exported: invisible to importers.
namespace SafeArray26 {

namespace Private {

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

}  // namespace Private

}  // namespace SafeArray26

export namespace SafeArray26 {

// -----------------------------------------------------------------------------
// Data
// -----------------------------------------------------------------------------
//
// Data is a persistent value: init() returns a new Data with one additional
// block. Existing blocks remain shared and address-stable. An index-set type
// may identify only one block in a Data object.

template <class Array>
using TableRow = std::tuple<
    std::string,
    std::vector<typename Private::safe_array_traits<Array>::value_type>>;

template <class... Blocks>
class Data {
  static_assert(
      Private::are_unique_v<typename Blocks::set_type...>,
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
    requires Private::is_base_set_v<Set> && (sizeof...(Arrays) > 0) &&
             (Private::is_array_over_set_v<Arrays, Set> && ...) &&
             Private::are_unique_v<Arrays...> &&
             (Private::matching_type_count_v<Set, Blocks...> == 0)
  [[nodiscard]] auto init(
      std::initializer_list<
          std::tuple<std::string,
                     typename Private::safe_array_traits<Arrays>::value_type...>>
          input) const {
    using Row =
        std::tuple<std::string,
                   typename Private::safe_array_traits<Arrays>::value_type...>;

    std::vector<Row> rows(input);
    return init_rows<Set, Arrays...>(std::move(rows));
  }

  // A set with no arrays: AMPL's `set ORIG := GARY CLEV PITT;`.
  template <class Set>
    requires Private::is_base_set_v<Set> &&
             (Private::matching_type_count_v<Set, Blocks...> == 0)
  [[nodiscard]] auto set(std::initializer_list<std::string> keys) const {
    std::vector<std::tuple<std::string>> rows;
    for (const auto& key : keys) rows.emplace_back(key);
    return init_rows<Set>(std::move(rows));
  }

  // AMPL's `1..n`: a set whose keys are "1" to "n".
  template <class Set>
    requires Private::is_base_set_v<Set> &&
             (Private::matching_type_count_v<Set, Blocks...> == 0)
  [[nodiscard]] auto set(std::size_t n) const {
    std::vector<std::tuple<std::string>> rows;
    for (std::size_t i = 1; i <= n; ++i) rows.emplace_back(std::to_string(i));
    return init_rows<Set>(std::move(rows));
  }

  // A parameter array, of any rank, over sets already in this Data.
  template <class Array>
    requires Private::is_safe_array_v<Array> &&
             (Private::matching_type_count_v<Array, Blocks...> == 0)
  [[nodiscard]] auto param(typename Private::safe_array_traits<
                           Array>::value_type fill = {}) const {
    auto object = make_array<Array>(
        static_cast<typename Private::safe_array_traits<Array>::index_sets*>(
            nullptr));
    std::ranges::fill(*object, fill);
    using Stored = Private::stored_var<Array>;
    return Data<Blocks..., Stored>{
        std::tuple_cat(m_blocks, std::tuple<Stored>{Stored{std::move(object)}})};
  }

  // Fill a matrix as AMPL prints it: column keys, then one (key, values) row per
  // member of the first set. Every row and column must appear exactly once.
  template <class Array>
  void table(std::initializer_list<std::string> columns,
             std::initializer_list<TableRow<Array>> rows) {
    using Sets = typename Private::safe_array_traits<Array>::index_sets;
    using R = std::tuple_element_t<0, Sets>;
    using C = std::tuple_element_t<1, Sets>;
    auto& array = get<Array>();
    fill_table<R, C>(columns, rows, [&](auto r, auto c, const auto& v) {
      array[r, c] = v;
    });
  }

  // AMPL's (tr): the rows of the table are members of the second set.
  template <class Array>
  void tableTransposed(std::initializer_list<std::string> columns,
                       std::initializer_list<TableRow<Array>> rows) {
    using Sets = typename Private::safe_array_traits<Array>::index_sets;
    using R = std::tuple_element_t<1, Sets>;
    using C = std::tuple_element_t<0, Sets>;
    auto& array = get<Array>();
    fill_table<R, C>(columns, rows, [&](auto r, auto c, const auto& v) {
      array[c, r] = v;
    });
  }

  // One [*,*,key] slice of a three-dimensional array.
  template <class Array>
  void slice(const std::string& key,
             std::initializer_list<std::string> columns,
             std::initializer_list<TableRow<Array>> rows) {
    using Sets = typename Private::safe_array_traits<Array>::index_sets;
    using R = std::tuple_element_t<0, Sets>;
    using C = std::tuple_element_t<1, Sets>;
    using K = std::tuple_element_t<2, Sets>;
    const auto k = index<K>(key);
    auto& array = get<Array>();
    fill_table<R, C>(columns, rows, [&](auto r, auto c, const auto& v) {
      array[r, c, k] = v;
    });
  }

  // A sparse subset of From x To, such as `set LINKS within {ORIG,DEST}`. Tail
  // and Head give the typed end points of each arc; Values are its parameters.
  template <class Set, class Tail, class Head, class... Arrays>
    requires Private::is_base_set_v<Set>
  [[nodiscard]] auto arcs(
      std::initializer_list<std::tuple<
          std::string, std::string,
          typename Private::safe_array_traits<Arrays>::value_type...>>
          input) const {
    using TailIndex = typename Private::safe_array_traits<Tail>::value_type;
    using HeadIndex = typename Private::safe_array_traits<Head>::value_type;
    using From = typename TailIndex::SetType;
    using To = typename HeadIndex::SetType;
    std::vector<std::tuple<
        std::string, TailIndex, HeadIndex,
        typename Private::safe_array_traits<Arrays>::value_type...>>
        rows;
    for (const auto& row : input) {
      std::apply(
          [&](const auto& from, const auto& to, const auto&... values) {
            rows.emplace_back(from + "," + to,
                              index_of_base<From>(from),
                              index_of_base<To>(to), values...);
          },
          row);
    }
    return init_rows<Set, Tail, Head, Arrays...>(std::move(rows));
  }

  // Add a decision variable over index sets already in this Data. Its columns
  // are created in the solver, which must outlive the returned Data.
  template <class Var>
    requires Private::is_indexed_var<Var>::value &&
             (Private::matching_type_count_v<Var, Blocks...> == 0)
  [[nodiscard]] auto declare(SolverColumns& solver) const {
    auto object = make_var<Var>(
        solver, static_cast<typename Var::index_sets_type*>(nullptr));

    using Stored = Private::stored_var<Var>;
    return Data<Blocks..., Stored>{
        std::tuple_cat(m_blocks, std::tuple<Stored>{Stored{std::move(object)}})};
  }

  // Retrieve an index set, safe array or variable directly by its concrete type.
  // The type must occur in exactly one initialized block.
  template <class T>
    requires(Private::matching_type_count_v<T, Blocks...> == 1)
  [[nodiscard]] const T& get() const {
    constexpr auto i = Private::type_block_index_v<T, Blocks...>;
    return std::get<i>(m_blocks).template get<T>();
  }

  template <class T>
    requires(Private::matching_type_count_v<T, Blocks...> == 1)
  [[nodiscard]] T& get() {
    constexpr auto i = Private::type_block_index_v<T, Blocks...>;
    return std::get<i>(m_blocks).template get<T>();
  }

  // Return the zero-based row position associated with an external key.
  template <class Set, class Key>
    requires(Private::matching_type_count_v<Set, Blocks...> == 1)
  [[nodiscard]] std::size_t position(const Key& key) const {
    constexpr auto i = Private::type_block_index_v<Set, Blocks...>;
    return std::get<i>(m_blocks).position(key);
  }

  // Return the index-set value corresponding to an external key.
  template <class Set, class Key>
    requires(Private::matching_type_count_v<Set, Blocks...> == 1)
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
    requires(Private::matching_type_count_v<Set, Blocks...> == 1)
  [[nodiscard]] bool contains(const Key& key) const {
    constexpr auto i = Private::type_block_index_v<Set, Blocks...>;
    const auto& keys = std::get<i>(m_blocks).keys;

    return std::any_of(keys.begin(), keys.end(), [&](const auto& stored_key) {
      return stored_key == key;
    });
  }

  template <class Set>
    requires(Private::matching_type_count_v<Set, Blocks...> == 1)
  [[nodiscard]] std::size_t size() const {
    return get<Set>().cardinality();
  }

  // Convenience access when both the set and array types are useful at the
  // call site. In most cases get<Array>() is shorter.
  template <class Set, class Array>
    requires(Private::matching_type_count_v<Set, Blocks...> == 1) &&
            Private::is_array_over_set_v<Array, Set>
  [[nodiscard]] const Array& array() const {
    return get<Array>();
  }

  template <class Set, class Array>
    requires(Private::matching_type_count_v<Set, Blocks...> == 1) &&
            Private::is_array_over_set_v<Array, Set>
  [[nodiscard]] Array& array() {
    return get<Array>();
  }

  [[nodiscard]] static constexpr std::size_t block_count() noexcept {
    return sizeof...(Blocks);
  }

 private:
  template <class Var, class... Sets>
  [[nodiscard]] auto make_var(SolverColumns& solver,
                              std::tuple<const Sets*...>*) const {
    return std::make_shared<Var>(solver, get<Sets>()...);
  }

  // index<Set>() for an AbstractIndexSet<Name> base of a declared set.
  template <class Base>
  [[nodiscard]] auto index_of_base(const std::string& key) const {
    return index<AbstractIndexBaseSet<Base::name>>(key);
  }

  template <class Array, class... Sets>
  [[nodiscard]] auto make_array(std::tuple<Sets...>*) const {
    return std::make_shared<Array>(get<Sets>()...);
  }

  template <class R, class C, class Rows, class Store>
  void fill_table(std::initializer_list<std::string> columns, const Rows& rows,
                  Store store) const {
    const std::set<std::string> uniqueColumns(columns);
    std::set<std::string> uniqueRows;
    for (const auto& [key, values] : rows) {
      uniqueRows.insert(key);
      if (values.size() != columns.size())
        throw std::invalid_argument("Table row has the wrong length: " + key);
    }
    if (uniqueColumns.size() != columns.size() ||
        columns.size() != size<C>() || uniqueRows.size() != rows.size() ||
        rows.size() != size<R>())
      throw std::invalid_argument("Table does not cover its index sets");
    for (const auto& [key, values] : rows) {
      std::size_t n = 0;
      for (const auto& column : columns)
        store(index<R>(key), index<C>(column), values[n++]);
    }
  }

  template <class Set, class... Arrays, class Key, class... Values>
  [[nodiscard]] auto init_rows(
      std::vector<std::tuple<Key, Values...>> rows) const {
    using Block = Private::initialized_block<Set, Arrays...>;
    using Stored = Private::stored_block<Block, Key>;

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
