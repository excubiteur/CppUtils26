#pragma once
#include <MetaUtils26/FixedString.h>

#include <array>
#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "Abstract.h"

namespace SafeArray26 {

class IndexedLinearVarBase {
 public:
  // Column of this variable's first entry in the HiGHS/SCIP model.
  [[nodiscard]] std::size_t firstIndexInModel() const noexcept {
    return m_firstIndexInModel;
  }

 private:
  template <class...>
  friend class Data;
  std::size_t m_firstIndexInModel = 0;
};

// Tag naming the model a variable belongs to. The column layout itself lives in
// Data, so that Data stays a persistent value.
template <MetaUtils26::FixedString UniqueName>
struct LinearModel {};

namespace detail {
template <class T>
concept Arithmetic = std::is_arithmetic_v<std::remove_cvref_t<T>>;

template <class Index, class Set>
[[nodiscard]] bool belongs_to(const Index& index, const Set* expected) {
  const auto& owner = index.set();
  if constexpr (std::is_pointer_v<std::remove_cvref_t<decltype(owner)>>) {
    return owner == expected;
  } else {
    using Owner = std::remove_cvref_t<decltype(owner)>;
    return std::addressof(owner) == static_cast<const Owner*>(expected);
  }
}
}  // namespace detail

// Indexed decision-variable storage plus symbolic references to its
// entries. A LinearVar is a (variable, index tuple, scalar coefficient)
// term; an Expression is a sum of such terms. Assignment accumulates
// terms by index.
template <typename Model, MetaUtils26::FixedString UniqueName,
          typename CoefficientType, typename... IndexSets>
class IndexedLinearVar : public IndexedLinearVarBase {
  static_assert(sizeof...(IndexSets) > 0,
                "IndexedLinearVar needs at least one index set.");
  static_assert(std::is_arithmetic_v<CoefficientType>,
                "CoefficientType must be arithmetic.");

 public:
  using model_type = Model;
  using coefficient_type = CoefficientType;
  using index_tuple_type = std::tuple<typename IndexSets::IndexType...>;
  using index_sets_type = std::tuple<const IndexSets*...>;
  static constexpr std::size_t dimensions = sizeof...(IndexSets);
  static constexpr auto name = UniqueName;

  class LinearVar;
  using LinearExpression = std::vector<LinearVar>;

  class LinearVar {
   public:
    [[nodiscard]] const index_tuple_type& indices() const noexcept {
      return m_indices;
    }
    [[nodiscard]] CoefficientType coefficient() const noexcept {
      return m_coefficient;
    }

    // Solver column of this term.
    [[nodiscard]] std::size_t column() const {
      return m_owner->firstIndexInModel() + m_owner->linear_position(m_indices);
    }

    template <detail::Arithmetic Scalar>
    friend LinearVar operator*(Scalar scalar, LinearVar term) {
      term.m_coefficient *= static_cast<CoefficientType>(scalar);
      return term;
    }
    template <detail::Arithmetic Scalar>
    friend LinearVar operator*(LinearVar term, Scalar scalar) {
      return static_cast<CoefficientType>(scalar) * std::move(term);
    }
    friend LinearExpression operator+(LinearVar lhs, LinearVar rhs) {
      return {std::move(lhs), std::move(rhs)};
    }
    friend LinearExpression operator+(LinearExpression lhs, LinearVar rhs) {
      lhs.push_back(std::move(rhs));
      return lhs;
    }
    friend LinearExpression operator+(LinearVar lhs, LinearExpression rhs) {
      rhs.insert(rhs.begin(), std::move(lhs));
      return rhs;
    }
    friend LinearExpression operator+(LinearExpression lhs,
                                      const LinearExpression& rhs) {
      lhs.insert(lhs.end(), rhs.begin(), rhs.end());
      return lhs;
    }

   private:
    friend class IndexedLinearVar;
    LinearVar(const IndexedLinearVar* owner, index_tuple_type indices,
              CoefficientType coefficient = CoefficientType{1})
        : m_owner(owner),
          m_indices(std::move(indices)),
          m_coefficient(coefficient) {}

    const IndexedLinearVar* m_owner;
    index_tuple_type m_indices;
    CoefficientType m_coefficient;
  };

  explicit IndexedLinearVar(const IndexSets&... sets)
      : m_sets{std::addressof(sets)...},
        m_cardinalities{static_cast<std::size_t>(sets.cardinality())...},
        m_coefficients(total_size(m_cardinalities), CoefficientType{}) {}

  // Multi-argument operator[] is supported since C++23; e.g. x[i, j].
  template <class... Indices>
    requires(sizeof...(Indices) == dimensions &&
             (std::same_as<std::remove_cvref_t<Indices>,
                           typename IndexSets::IndexType> &&
              ...))
  [[nodiscard]] LinearVar operator[](Indices&&... indices) const {
    return LinearVar{this, index_tuple_type{std::forward<Indices>(indices)...}};
  }

  IndexedLinearVar& operator=(const LinearExpression& expression) {
    std::vector<CoefficientType> replacement(m_coefficients.size(),
                                             CoefficientType{});
    for (const auto& term : expression) {
      if (term.m_owner != this)
        throw std::invalid_argument(
            "Expression contains a term from another IndexedLinearVar.");
      replacement.at(linear_position(term.m_indices)) += term.m_coefficient;
    }
    m_coefficients = std::move(replacement);
    return *this;
  }

  IndexedLinearVar& operator=(const LinearVar& term) {
    return *this = LinearExpression{term};
  }

  template <class... Indices>
    requires(sizeof...(Indices) == dimensions &&
             (std::same_as<std::remove_cvref_t<Indices>,
                           typename IndexSets::IndexType> &&
              ...))
  [[nodiscard]] CoefficientType value(Indices&&... indices) const {
    return m_coefficients.at(
        linear_position(index_tuple_type{std::forward<Indices>(indices)...}));
  }

  // Solver column of x[i, ...].
  template <class... Indices>
    requires(sizeof...(Indices) == dimensions &&
             (std::same_as<std::remove_cvref_t<Indices>,
                           typename IndexSets::IndexType> &&
              ...))
  [[nodiscard]] std::size_t column(Indices&&... indices) const {
    return (*this)[std::forward<Indices>(indices)...].column();
  }

  [[nodiscard]] const std::vector<CoefficientType>& coefficients()
      const noexcept {
    return m_coefficients;
  }
  [[nodiscard]] std::size_t size() const noexcept {
    return m_coefficients.size();
  }

 private:
  static std::size_t total_size(
      const std::array<std::size_t, dimensions>& sizes) {
    std::size_t result = 1;
    for (const auto size : sizes) {
      if (size != 0 && result > std::numeric_limits<std::size_t>::max() / size)
        throw std::length_error("IndexedLinearVar size overflows size_t.");
      result *= size;
    }
    return result;
  }

  template <std::size_t... I>
  [[nodiscard]] std::size_t linear_position_impl(
      const index_tuple_type& indices, std::index_sequence<I...>) const {
    std::size_t result = 0;
    auto append = [&]<std::size_t K>() {
      const auto& index = std::get<K>(indices);
      const auto* set = std::get<K>(m_sets);
      if (!detail::belongs_to(index, set))
        throw std::invalid_argument("Index belongs to a different index set.");
      const auto position = index.position();
      if (position >= m_cardinalities[K])
        throw std::out_of_range("Index position is outside its index set.");
      result = result * m_cardinalities[K] + position;
    };
    (append.template operator()<I>(), ...);
    return result;
  }

  [[nodiscard]] std::size_t linear_position(
      const index_tuple_type& indices) const {
    return linear_position_impl(indices,
                                std::make_index_sequence<dimensions>{});
  }

  index_sets_type m_sets;
  std::array<std::size_t, dimensions> m_cardinalities;
  std::vector<CoefficientType> m_coefficients;
};

}  // namespace SafeArray26