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
#include <expected>
#include <functional>
#include <tuple>
#include <type_traits>
#include <utility>

export module MetaUtils26:ExpectedTuple;

export namespace MetaUtils26 {

// ============================================================
// ExpectedTuple
// ============================================================

template <typename T, typename E>
concept CallableReturnsExpected = requires(T&& f) {
  typename std::invoke_result_t<T>;
  requires std::same_as<std::remove_cvref_t<std::invoke_result_t<T>>,
                        std::expected<typename std::remove_cvref_t<
                                          std::invoke_result_t<T>>::value_type,
                                      E>>;
};

template <typename U>
struct ExpectedTraits;

template <typename T, typename E>
struct ExpectedTraits<std::expected<T, E>> {
  using value_type = T;
  using error_type = E;
};

template <typename E, typename... Ts>
class ExpectedTupleT : public std::expected<std::tuple<Ts...>, E> {
  using Base = std::expected<std::tuple<Ts...>, E>;

 public:
  using Base::Base;

  // A step returning std::expected<void, E> is evaluated and checked for an
  // error, but appends nothing.
  template <typename F>
    requires std::invocable<F> &&
             requires {
               typename ExpectedTraits<
                   std::remove_cvref_t<std::invoke_result_t<F>>>::value_type;
             } &&
             std::same_as<typename ExpectedTraits<std::remove_cvref_t<
                              std::invoke_result_t<F>>>::error_type,
                          E>
  auto Append(F&& f) && {
    using R = std::remove_cvref_t<std::invoke_result_t<F>>;
    using T = typename ExpectedTraits<R>::value_type;

    if constexpr (std::is_void_v<T>) {
      // Previous operation failed: keep its error.
      if (*this) {
        // Invoke the next operation.
        auto next = std::invoke(std::forward<F>(f));
        if (!next) {
          return ExpectedTupleT(std::unexpected(std::move(next).error()));
        }
      }
      return ExpectedTupleT(std::move(*this));
    } else {
      using Result = ExpectedTupleT<E, Ts..., T>;

      // Previous operation failed: propagate the error.
      if (!*this) {
        return Result(std::unexpected(std::move(*this).error()));
      }

      // Invoke the next operation.
      auto next = std::invoke(std::forward<F>(f));

      // Next operation failed.
      if (!next) {
        return Result(std::unexpected(std::move(next).error()));
      }

      // Both succeeded: append the new value.
      return Result(std::tuple_cat(std::move(*this).value(),
                                   std::tuple<T>{std::move(next).value()}));
    }
  }
};

template <typename F>
  requires std::invocable<F> && requires {
    typename ExpectedTraits<
        std::remove_cvref_t<std::invoke_result_t<F>>>::value_type;
  }
auto ExpectedTuple(F&& f) {
  using R = std::remove_cvref_t<std::invoke_result_t<F>>;
  using E = typename ExpectedTraits<R>::error_type;

  // Start empty; Append decides whether the first step contributes a value.
  return ExpectedTupleT<E>(std::tuple<>{}).Append(std::forward<F>(f));
}

}  // namespace MetaUtils26
