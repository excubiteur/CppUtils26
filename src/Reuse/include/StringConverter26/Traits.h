#pragma once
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

#include <array>
#include <concepts>
#include <expected>
#include <memory>
#include <meta>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace StringConverter26
{

// Customisation point for leaf types. A specialisation provides
//   static std::expected<T, std::string> fromString(std::string_view);
//   static std::string toString(const T&);
// The text is a bare word (no whitespace , ; { } ( ) ") or word(...) with balanced parentheses.
// A specialisation takes priority over every built-in rule, including reflection.
template <typename T>
struct CustomConverter;

namespace concepts
{

consteval bool specialises(std::meta::info type, std::meta::info primary)
{
	type = std::meta::dealias(type);
	return std::meta::has_template_arguments(type) && std::meta::template_of(type) == primary;
}

template <typename T>
concept Customised = requires { sizeof(CustomConverter<T>); };

template <typename T>
concept Vector = specialises(^^T, ^^std::vector);
template <typename T>
concept Span = specialises(^^T, ^^std::span);
template <typename T>
concept Array = specialises(^^T, ^^std::array);
template <typename T>
concept Pair = specialises(^^T, ^^std::pair);
template <typename T>
concept Tuple = specialises(^^T, ^^std::tuple);
template <typename T>
concept Optional = specialises(^^T, ^^std::optional);
template <typename T>
concept Indirect = specialises(^^T, ^^std::indirect);
template <typename T>
concept Variant = specialises(^^T, ^^std::variant);

template <typename T>
concept PlainStruct
	= std::is_class_v<T> && std::is_aggregate_v<T> && ! Array<T> && ! std::ranges::range<T> && ! Customised<T>;

template <typename T>
concept Container = ! Customised<T>
	&& (Vector<T> || Array<T> || Pair<T> || Tuple<T> || Optional<T> || Variant<T> || Indirect<T> || PlainStruct<T>);

} // namespace concepts

namespace Private
{

template <typename T>
inline constexpr auto dataMembers
	= std::define_static_array(std::meta::nonstatic_data_members_of(^^T, std::meta::access_context::unchecked()));

template <typename E>
inline constexpr auto enumerators = std::define_static_array(std::meta::enumerators_of(^^E));

template <std::size_t N>
inline constexpr auto indices = std::define_static_array(std::views::iota(std::size_t { 0 }, N));

consteval std::string decimal(std::size_t n)
{
	std::string digits;
	do
		digits.insert(digits.begin(), static_cast<char>('0' + n % 10));
	while (n /= 10);
	return digits;
}

// Like display_string_of, but spells standard containers without their defaulted arguments.
consteval std::string composeName(std::meta::info type)
{
	type = std::meta::dealias(type);
	if (type == std::meta::dealias(^^std::string))
		return "std::string";

	if (std::meta::has_template_arguments(type))
	{
		const auto primary = std::meta::template_of(type);
		const auto arguments = std::meta::template_arguments_of(type);

		if (primary == ^^std::vector)
			return "std::vector<" + composeName(arguments[0]) + ">";
		if (primary == ^^std::indirect)
			return "std::indirect<" + composeName(arguments[0]) + ">";
		if (primary == ^^std::optional)
			return "std::optional<" + composeName(arguments[0]) + ">";
		if (primary == ^^std::span)
		{
			const auto extent = std::meta::extract<std::size_t>(arguments[1]);
			return "std::span<" + composeName(arguments[0])
				+ (extent == std::dynamic_extent ? "" : ", " + decimal(extent)) + ">";
		}
		if (primary == ^^std::array)
			return "std::array<" + composeName(arguments[0]) + ", "
				+ decimal(std::meta::extract<std::size_t>(arguments[1])) + ">";

		if (primary == ^^std::pair || primary == ^^std::tuple || primary == ^^std::variant)
		{
			std::string name = primary == ^^std::pair ? "std::pair<"
				: primary == ^^std::tuple             ? "std::tuple<"
													  : "std::variant<";
			for (std::size_t i = 0; i < arguments.size(); ++i)
				name += (i ? ", " : "") + composeName(arguments[i]);
			return name + ">";
		}
	}

	return std::string(std::meta::display_string_of(type));
}

} // namespace Private

template <typename T>
inline constexpr std::string_view typeName = std::define_static_string(Private::composeName(^^T));

} // namespace StringConverter26
