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

#include "Parse.h"

namespace StringConverter26
{

namespace Private
{

template <typename E>
std::optional<std::string_view> enumName(E value)
{
	template for (constexpr std::meta::info e : enumerators<E>)
		if (value == [:e:])
			return std::meta::identifier_of(e);
	return std::nullopt;
}

template <typename T>
void write(std::string& out, const T& value, bool top, char separator)
{
	if constexpr (Customised<T>)
		out += CustomConverter<T>::toString(value);
	else if constexpr (std::same_as<T, std::string>)
	{
		out += '"';
		for (char c : value)
		{
			if (c == '"' || c == '\\')
				out += '\\';
			out += c;
		}
		out += '"';
	}
	else if constexpr (std::same_as<T, bool>)
		out += value ? "true" : "false";
	else if constexpr (std::same_as<T, char>)
	{
		if (std::string_view(" \t\r\n\f\v,;{}'").contains(value))
			out += std::format("'{}'", value);
		else
			out += value;
	}
	else if constexpr (std::is_enum_v<T>)
	{
		const auto name = enumName(value);
		// A value with no enumerator is written as its number, which fromString rejects.
		if (name)
			out += *name;
		else
			out += std::format("{}", +std::to_underlying(value));
	}
	else if constexpr (std::is_arithmetic_v<T>)
		out += std::format("{}", value);
	else if constexpr (Indirect<T>)
		write(out, *value, top, separator);
	else if constexpr (Variant<T>)
	{
		// Alternatives are never "top level": containers keep their braces.
		std::visit([&](const auto& v) { write(out, v, false, separator); }, value);
	}
	else
	{
		static_assert(Container<T> || Span<T>,
			std::string("Unsupported type, specialise CustomConverter for ") + std::string(typeName<T>));

		bool first = true;
		auto element = [&](const auto& e) {
			if (! std::exchange(first, false))
			{
				out += separator;
				out += ' ';
			}
			write(out, e, false, separator);
		};

		if (! top)
			out += '{';

		if constexpr (Vector<T> || Span<T>)
			for (const auto& e : value)
				element(static_cast<const T::value_type&>(e)); // the cast handles vector<bool>
		else if constexpr (Optional<T>)
		{
			if (value)
				element(*value);
		}
		else
		{
			const auto& [... elements] = value;
			(element(elements), ...);
		}

		if (! top)
			out += '}';
	}
}

} // namespace Private

template <char Separator = ',', typename T>
std::string toString(const T& value)
{
	static_assert(Separator == ',' || Separator == ';', "The separator must be ',' or ';'");

	std::string out;
	Private::write(out, value, true, Separator);
	return out;
}

template <typename T, char Separator = ',', std::size_t MaxDepth = defaultMaxDepth>
std::expected<T, std::string> fromString(std::string_view input)
{
	return parse<T, Separator, MaxDepth>(input)
		.transform([](Parsed<T>&& parsed) { return std::move(parsed.value); })
		.transform_error([](ParseError&& error) { return std::move(error.message); });
}

// Reads a list into storage you own. A fixed extent needs exactly that many elements; a dynamic one
// takes up to out.size(). Returns the part that was filled. On failure, out is left untouched.
template <char Separator = ',', std::size_t MaxDepth = defaultMaxDepth, typename T, std::size_t Extent>
	requires(! std::is_const_v<T>)
std::expected<std::span<T>, std::string> fromString(std::string_view input, std::span<T, Extent> out)
{
	auto parsed = fromString<std::vector<std::remove_cv_t<T>>, Separator, MaxDepth>(input);
	if (! parsed)
		return std::unexpected(std::move(parsed.error()));

	const auto count = parsed->size();
	if (count > out.size() || (Extent != std::dynamic_extent && count != out.size()))
		return std::unexpected(std::format("Expected {}{} elements, got {}",
			Extent == std::dynamic_extent ? "at most " : "", out.size(), count));

	std::ranges::move(*parsed, out.begin());
	return std::span<T>(out.first(count));
}

} // namespace StringConverter26
