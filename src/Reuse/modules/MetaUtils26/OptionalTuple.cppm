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

#include <concepts>
#include <functional>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>

export module MetaUtils26:OptionalTuple;

export namespace MetaUtils26 {

template <typename T>
struct OptionalTraits {
  using value_type = T;
};

template <typename T>
struct OptionalTraits<std::optional<T>> {
  using value_type = T;
};

template <typename F>
concept CallableReturnsOptional = std::invocable<F> && requires {
  typename OptionalTraits<
      std::remove_cvref_t<std::invoke_result_t<F>>>::value_type;
};

template <typename... Ts>
class OptionalTupleT : public std::optional<std::tuple<Ts...>> {
  using Base = std::optional<std::tuple<Ts...>>;

 public:
  using Base::Base;

  template <typename F>
    requires CallableReturnsOptional<F>
  auto Append(F&& f) && -> OptionalTupleT<
      Ts..., typename OptionalTraits<
                 std::remove_cvref_t<std::invoke_result_t<F>>>::value_type> {
    using R = std::remove_cvref_t<std::invoke_result_t<F>>;
    using T = typename OptionalTraits<R>::value_type;
    using Result = OptionalTupleT<Ts..., T>;

    // Previous operation failed.
    if (!*this) {
      return std::nullopt;
    }

    // Invoke the next operation.
    auto next = std::invoke(std::forward<F>(f));

    // Next operation failed.
    if (!next) {
      return std::nullopt;
    }

    // Append the new value.
    return Result(std::tuple_cat(std::move(*this).value(),
                                 std::tuple<T>{std::move(*next)}));
  }
};

template <typename F>
  requires CallableReturnsOptional<F>
auto OptionalTuple(F&& f) {
  using R = std::remove_cvref_t<std::invoke_result_t<F>>;
  using T = typename OptionalTraits<R>::value_type;

  using Result = OptionalTupleT<T>;

  auto result = std::invoke(std::forward<F>(f));

  if (!result) {
    return Result(std::nullopt);
  }

  return Result(std::tuple<T>{std::move(*result)});
}

}  // namespace MetaUtils26
