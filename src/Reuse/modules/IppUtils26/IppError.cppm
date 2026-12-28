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

#include <ipp/ippcore.h>
#include <expected>
#include <string>
#include <variant>
#include <ipp/ippdefs.h>

export module IppUtils26:IppError;

export namespace IppUtils26 {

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
