#pragma once

#include <nppdefs.h>

#include <expected>
#include <magic_enum/magic_enum.hpp>
#include <string>
#include <variant>

namespace NvUtils26 {

struct NppSuccess {};

struct NppWarning {
  std::string message;
};

using NppResult = std::variant<NppSuccess, NppWarning>;

inline std::expected<NppResult, std::string> checkStatus(NppStatus status) {
  if (!status) return NppSuccess{};

  if (status < 0)
    return std::unexpected{std::string{magic_enum::enum_name(status)}};

  return {NppWarning{std::string{magic_enum::enum_name(status)}}};
}

inline std::expected<void, std::string> warningAsError(const NppResult result) {
  if (std::holds_alternative<NppSuccess>(result)) return {};
  return std::unexpected{std::get<NppWarning>(result).message};
}

}  // namespace NvUtils26