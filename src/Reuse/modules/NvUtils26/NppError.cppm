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

#include <nppdefs.h>
#include <expected>
#include <meta>
#include <string>
#include <variant>
#include <tuple>

export module NvUtils26:NppError;

export namespace NvUtils26 {

struct NppSuccess {};

struct NppWarning {
  std::string message;
};

using NppResult = std::variant<NppSuccess, NppWarning>;

inline std::string statusName(NppStatus status) {
  template for (constexpr auto e : std::define_static_array(
                    std::meta::enumerators_of(^^NppStatus))) {
    if (status == [:e:]) return std::string{std::meta::identifier_of(e)};
  }
  return "NppStatus " + std::to_string(static_cast<int>(status));
}

inline std::expected<NppResult, std::string> checkStatus(NppStatus status) {
  if (!status) return NppSuccess{};

  if (status < 0)
    return std::unexpected{statusName(status)};

  return {NppWarning{statusName(status)}};
}

inline std::expected<void, std::string> warningAsError(const NppResult result) {
  if (std::holds_alternative<NppSuccess>(result)) return {};
  return std::unexpected{std::get<NppWarning>(result).message};
}

}  // namespace NvUtils26
