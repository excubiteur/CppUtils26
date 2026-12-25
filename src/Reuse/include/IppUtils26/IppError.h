#pragma once

#include <ipp/ippcore.h>

#include <expected>
#include <string>
#include <variant>

namespace IppUtils26 {

struct IppSuccess {};

struct IppWarning {
  std::string message;
};

using IppResult = std::variant<IppSuccess, IppWarning>;

// Negative statuses are errors, positive ones are warnings
inline std::expected<IppResult, std::string> checkStatus(IppStatus status) {
  if (status == ippStsNoErr) return IppSuccess{};

  if (status < 0)
    return std::unexpected{std::string{ippGetStatusString(status)}};

  return {IppWarning{std::string{ippGetStatusString(status)}}};
}

}  // namespace IppUtils26
