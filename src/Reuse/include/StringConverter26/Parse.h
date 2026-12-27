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

#include "ParseTree.h"

#include <boost/parser/parser.hpp>

#include <algorithm>
#include <charconv>
#include <format>

namespace StringConverter26
{

template <typename T>
struct Parsed
{
	T value;
	std::unique_ptr<ParseNode> tree;
};

struct ParseError
{
	std::string message;
	std::size_t offset = 0;
	std::unique_ptr<ParseNode> tree;
};

namespace Private
{

namespace bp = boost::parser;
using namespace Concepts;

inline constexpr std::string_view whitespace = " \t\r\n\f\v";

template <typename T>
consteval std::size_t memberCount()
{
	if constexpr (PlainStruct<T>)
		return dataMembers<T>.size();
	else if constexpr (requires { std::tuple_size<T>::value; })
		return std::tuple_size_v<T>;
	else
		return 0;
}

// What the children of a T are called. Empty for vectors, whose children are numbered.
template <typename T>
consteval auto makeChildNames()
{
	if constexpr (Variant<T>)
		return []<std::size_t... I>(std::index_sequence<I...>) {
			return std::array { typeName<std::variant_alternative_t<I, T>>... };
		}(std::make_index_sequence<std::variant_size_v<T>> {});
	else if constexpr (Optional<T>)
		return std::array<std::string_view, 1> { "" };
	else if constexpr (Pair<T>)
		return std::array<std::string_view, 2> { "first", "second" };
	else if constexpr (Array<T>)
		return std::array<std::string_view, 0> {};
	else
		return []<std::size_t... I>(std::index_sequence<I...>) {
			if constexpr (PlainStruct<T>)
				return std::array<std::string_view, sizeof...(I)> { std::meta::identifier_of(dataMembers<T>[I])... };
			else
				return std::array<std::string_view, sizeof...(I)> { std::define_static_string(decimal(I))... };
		}(std::make_index_sequence<Container<T> ? memberCount<T>() : 0> {});
}

template <typename T>
inline constexpr auto childNames = makeChildNames<T>();

// Builds the parse tree as the grammar runs. It is the grammar's Boost.Parser "globals".
class Tree
{
public:
	Tree(std::string_view input, std::size_t maxDepth) :
		m_input(input),
		m_maxDepth(maxDepth)
	{
	}

	// False once the input has nested too deeply. It stays false, so that backtracking
	// does not retry every other alternative on the way out.
	bool admits(std::size_t at)
	{
		if (! m_tooDeepAt && m_depth == m_maxDepth)
			m_tooDeepAt = at;
		return ! m_tooDeepAt;
	}

	std::optional<std::size_t> tooDeepAt() const { return m_tooDeepAt; }

	// A CustomConverter's explanation of why it refused the text at this position.
	struct Rejection
	{
		std::size_t at;
		std::string_view typeName;
		std::string reason;
	};

	// Only the furthest one is kept, the first of equals. It is held here rather than in the
	// node, because close() erases a failed element from a list that is otherwise valid.
	void reject(std::size_t at, std::string reason)
	{
		if (! m_rejection || at > m_rejection->at)
			m_rejection = Rejection { at, m_current->m_typeName, std::move(reason) };
	}

	const std::optional<Rejection>& rejection() const { return m_rejection; }

	template <typename T>
	void open(std::size_t at)
	{
		at = std::min(m_input.find_first_not_of(whitespace, at), m_input.size());

		std::string name;
		if (m_current)
		{
			// Children are attempted in order, so their count gives the field, element or alternative.
			const auto index = m_current->m_children.size();
			const auto names = m_current->m_childNames;
			name = names.empty() ? std::to_string(index) : std::string(names[index]);
		}

		auto node = std::make_unique<ParseNode>(ParseNode::Key {}, std::move(name), typeName<T>, typeid(T));
		node->m_isEnum = std::is_enum_v<T>;
		node->m_isContainer = Container<T>;
		node->m_begin = at;
		node->m_reach = at;
		node->m_childNames = childNames<T>;

		++m_depth;
		ParseNode& opened = *node;
		if (m_current)
		{
			opened.m_parent = m_current;
			m_current->m_children.push_back(std::move(node));
		}
		else
			m_root = std::move(node);
		m_current = opened;
	}

	std::size_t childCount() const { return m_current->m_children.size(); }

	// A token has been matched up to here.
	void mark(std::size_t at) { m_current->m_reach = std::max(m_current->m_reach, at); }

	void close(bool valid, std::size_t at)
	{
		ParseNode& node = *m_current;
		node.m_valid = valid;
		node.m_text = m_input.substr(node.m_begin);

		if (valid)
		{
			mark(at);
			const auto text = m_input.substr(node.m_begin, at - node.m_begin);
			const auto last = text.find_last_not_of(whitespace);
			node.m_text = text.substr(0, last == std::string_view::npos ? 0 : last + 1);
			// Failed attempts (earlier variant alternatives) are not part of the result.
			std::erase_if(node.m_children, [](const auto& c) { return ! c->m_valid; });
		}

		--m_depth;
		m_current = node.m_parent;
		if (m_current)
			mark(node.m_reach);
	}

	std::size_t offset(auto position) const
	{
		return static_cast<std::size_t>(std::to_address(position) - m_input.data());
	}

	// For a root whose value matched but left input over.
	void invalidateRoot()
	{
		m_root->m_valid = false;
		m_root->m_text = m_input.substr(m_root->m_begin);
	}

	std::unique_ptr<ParseNode> release() { return std::move(m_root); }

private:
	std::string_view m_input;
	std::unique_ptr<ParseNode> m_root;
	std::optional<ParseNode&> m_current;
	std::size_t m_maxDepth;
	std::size_t m_depth = 0;
	std::optional<std::size_t> m_tooDeepAt;
	std::optional<Rejection> m_rejection;
};

// ---- Rules: one per type, defined by grammar<T, Separator, Top>() ----

// Top: the outermost value, which is written without braces.
template <typename T, char Separator, bool Top>
struct Tag
{
};

template <typename T, char Separator, bool Top = false>
inline constexpr bp::rule<Tag<T, Separator, Top>, T> rule { typeName<T>.data() };

inline constexpr auto mark = [](auto& context) {
	Tree& tree = bp::_globals(context);
	tree.mark(tree.offset(bp::_where(context).begin()));
};

inline auto punct(char c) { return bp::lit(c) >> bp::eps[mark]; }

// ---- Leaves ----

inline constexpr auto spaces() { return bp::char_(" \t\r\n\f\v"); }

inline constexpr auto quoted()
{
	return bp::lit('"') >> *((bp::lit('\\') >> bp::char_("\\\"")) | (bp::char_ - '"')) >> bp::lit('"');
}

inline auto word() { return +(bp::char_ - bp::char_(" \t\r\n\f\v,;{}()\"")); }

// Balanced parentheses, for custom notations: group = '(' (string | group | other)* ')'
struct GroupTag
{
};
inline constexpr bp::rule<GroupTag> group = "parenthesised group";
inline constexpr auto group_def
	= '(' >> *(bp::omit[quoted()] | group | bp::omit[bp::char_ - bp::char_("()\"")]) >> ')';
BOOST_PARSER_DEFINE_RULES(group);

// A scalar must be followed by a separator, so that e.g. int does not accept the "1" of "1.5".
template <char Separator, typename Parser>
auto token(Parser parser)
{
	return bp::lexeme[parser >> &(spaces() | bp::lit('}') | bp::lit(Separator) | bp::eoi)];
}

// Sets the rule's value from the matched text, or fails.
template <typename Convert>
auto converting(Convert convert)
{
	return [convert](auto& context) {
		const auto& range = bp::_attr(context);
		if (auto value = convert(std::string_view(range.begin(), range.end())))
			bp::_val(context) = std::move(*value);
		else
			bp::_pass(context) = false;
	};
}

template <typename T, char Separator>
auto scalar()
{
	if constexpr (Customised<T>)
	{
		static_assert(
			requires(std::string_view s, const T& v) {
				{ CustomConverter<T>::fromString(s) } -> std::same_as<std::expected<T, std::string>>;
				{ CustomConverter<T>::toString(v) } -> std::convertible_to<std::string>;
			},
			std::string("Wrong CustomConverter signature for ") + std::string(typeName<T>));

		const auto convert = [](auto& context) {
			const auto& range = bp::_attr(context);
			if (auto value = CustomConverter<T>::fromString(std::string_view(range.begin(), range.end())))
				bp::_val(context) = std::move(*value);
			else
			{
				Tree& tree = bp::_globals(context);
				tree.reject(tree.offset(range.begin()), std::move(value.error()));
				bp::_pass(context) = false;
			}
		};
		return token<Separator>(bp::raw[word() >> -(*spaces() >> group)][convert]);
	}
	else if constexpr (std::same_as<T, std::string>)
		return token<Separator>(quoted());
	else if constexpr (std::same_as<T, bool>)
	{
		const auto convert = [](std::string_view s) -> std::optional<bool> {
			if (s == "true" || s == "1")
				return true;
			if (s == "false" || s == "0")
				return false;
			return std::nullopt;
		};
		return token<Separator>(bp::raw[word()][converting(convert)]);
	}
	else if constexpr (std::same_as<T, char>)
		return token<Separator>(
			(bp::lit('\'') >> bp::char_ >> bp::lit('\'')) | (bp::char_ - bp::char_(" \t\r\n\f\v,;{}")));
	else if constexpr (std::is_enum_v<T>)
	{
		const auto convert = [](std::string_view s) -> std::optional<T> {
			template for (constexpr std::meta::info e : enumerators<T>)
				if (s == std::meta::identifier_of(e))
					return [:e:];
			return std::nullopt;
		};
		return token<Separator>(bp::raw[word()][converting(convert)]);
	}
	else if constexpr (std::signed_integral<T>)
		// Boost.Parser does not accept a leading '+', which C++ does.
		return token<Separator>(-(bp::lit('+') >> !bp::lit('-')) >> bp::parser_interface<bp::int_parser<T>> {});
	else if constexpr (std::unsigned_integral<T>)
		return token<Separator>(bp::parser_interface<bp::uint_parser<T>> {});
	else if constexpr (std::floating_point<T>)
	{
		const auto convert = [](std::string_view s) -> std::optional<T> {
			if (s.starts_with('+') && ! s.starts_with("+-"))
				s.remove_prefix(1);
			T number {};
			const auto [last, ec] = std::from_chars(s.begin(), s.end(), number);
			if (ec != std::errc {} || last != s.end())
				return std::nullopt;
			return number;
		};
		return token<Separator>(bp::raw[word()][converting(convert)]);
	}
	else if constexpr (Span<T>)
		static_assert(false,
			"std::span does not own its elements: read into your own storage with fromString(text, span)");
	else
		static_assert(false,
			std::string("Unsupported type, specialise CustomConverter for ") + std::string(typeName<T>));
}

// ---- Composites ----

template <std::size_t I, typename T>
auto& member(T& object)
{
	if constexpr (PlainStruct<T>)
		return object.[:dataMembers<T>[I]:];
	else
	{
		auto& [... elements] = object;
		return elements...[I];
	}
}

// Parses the I-th member and stores it in the value being built.
template <typename T, char Separator, std::size_t I>
auto field()
{
	using M = std::remove_cvref_t<decltype(member<I>(std::declval<T&>()))>;
	return rule<M, Separator>[([](auto& context) { member<I>(bp::_val(context)) = std::move(bp::_attr(context)); })];
}

// The fields [First, Last), split in halves: Boost.Parser's flat sequences get very expensive to
// compile as they grow.
template <typename T, char Separator, std::size_t First, std::size_t Last>
auto fieldRange()
{
	if constexpr (Last - First == 1)
		return field<T, Separator, First>();
	else
	{
		constexpr std::size_t Middle = First + (Last - First) / 2;
		return bp::omit[fieldRange<T, Separator, First, Middle>()] >> punct(Separator)
			>> bp::omit[fieldRange<T, Separator, Middle, Last>()];
	}
}

// field , field , ...
template <typename T, char Separator>
auto fields()
{
	static_assert(memberCount<T>() > 0, "Empty structs and tuples are not supported");
	if constexpr (PlainStruct<T>)
		static_assert(std::meta::bases_of(^^T, std::meta::access_context::unchecked()).empty(),
			"Aggregates with base classes are not supported");

	return fieldRange<T, Separator, 0, memberCount<T>()>();
}

template <typename T, char Separator, std::size_t I>
auto alternative()
{
	return rule<std::variant_alternative_t<I, T>, Separator>[([](auto& context) {
		bp::_val(context).template emplace<I>(std::move(bp::_attr(context)));
	})];
}

// alternative | alternative | ...   The first to match wins.
template <typename T, char Separator>
auto alternatives()
{
	return []<std::size_t... I>(std::index_sequence<I...>) {
		return (alternative<T, Separator, 0>() | ... | alternative<T, Separator, I + 1>());
	}(std::make_index_sequence<std::variant_size_v<T> - 1> {});
}

// element , element , ...
template <typename T, char Separator>
auto elements()
{
	const auto append = [](auto& context) { bp::_val(context).push_back(std::move(bp::_attr(context))); };
	const auto element = rule<typename T::value_type, Separator>[append];
	return element >> *(punct(Separator) >> element);
}

// element , element , ... exactly N times. One parser whatever N is.
template <typename T, char Separator>
auto arrayElements()
{
	static_assert(std::tuple_size_v<T> > 0, "Empty arrays are not supported");

	// The elements attempted so far are the array node's children.
	const auto store = [](auto& context) {
		bp::_val(context)[bp::_globals(context).childCount() - 1] = std::move(bp::_attr(context));
	};
	const auto element = rule<typename T::value_type, Separator>[store];
	return element >> bp::repeat(std::tuple_size_v<T> - 1)[punct(Separator) >> element];
}

template <typename T, char Separator>
auto engaged()
{
	return rule<typename T::value_type, Separator>[([](auto& context) {
		bp::_val(context).emplace(std::move(bp::_attr(context)));
	})];
}

// '{' inner '}', except at the top level.
template <bool Top, typename Inner>
auto braced(Inner inner)
{
	if constexpr (Top)
		return inner;
	else
		return punct('{') >> inner >> punct('}');
}

// Succeeds, consuming nothing, where an empty list or optional would be.
template <bool Top>
auto atClose()
{
	if constexpr (Top)
		return &bp::eoi;
	else
		return &bp::lit('}');
}

// ---- The grammar ----

template <typename T, char Separator, bool Top>
auto grammar()
{
	if constexpr (Indirect<T>)
	{
		// std::indirect<V> reads exactly as V does.
		return rule<typename T::value_type, Separator, Top>[([](auto& context) {
			*bp::_val(context) = std::move(bp::_attr(context));
		})];
	}
	else if constexpr (! Container<T>)
		return scalar<T, Separator>() >> bp::eps[mark];
	else if constexpr (Variant<T>)
		return alternatives<T, Separator>();
	else if constexpr (Vector<T>)
		return braced<Top>(atClose<Top>() | elements<T, Separator>());
	else if constexpr (Array<T>)
		return braced<Top>(arrayElements<T, Separator>());
	else if constexpr (Optional<T>)
		return braced<Top>(atClose<Top>() | engaged<T, Separator>());
	else
		return braced<Top>(fields<T, Separator>());
}

// What BOOST_PARSER_DEFINE_RULES would generate, once for every type. Boost.Parser finds these
// by argument-dependent lookup on the tag. Opening and closing a parse tree node around the
// grammar here does the work of X3's on_success and on_error.
template <typename T, char Separator, bool Top, typename Iter, typename Sentinel, typename Context, typename Skip>
T parse_rule(Tag<T, Separator, Top>*, Iter& first, Sentinel last, const Context& context, const Skip& skip,
	bp::detail::flags flags, bool& success, bool& dontAssign)
{
	Tree& tree = *context.globals_;
	// std::indirect has no node of its own: the value it holds appears in its place.
	if constexpr (! Indirect<T>)
	{
		if (! tree.admits(tree.offset(first)))
		{
			success = false;
			dontAssign = true;
			return T();
		}
		tree.open<T>(tree.offset(first));
	}

	const auto parser = grammar<T, Separator, Top>();
	T value {};
	// The semantic actions write the value of a composite. Only scalars have an attribute.
	if constexpr (bp::detail::is_nope_v<decltype(parser(first, last, context, skip, flags, success))>)
	{
		dontAssign = true;
		parser(first, last, context, skip, flags, success);
	}
	else
		value = T(parser(first, last, context, skip, flags, success));

	if constexpr (! Indirect<T>)
		tree.close(success, tree.offset(first));
	return value;
}

template <typename T, char Separator, bool Top, typename Iter, typename Sentinel, typename Context, typename Skip,
	typename Attribute>
void parse_rule(Tag<T, Separator, Top>* tag, Iter& first, Sentinel last, const Context& context, const Skip& skip,
	bp::detail::flags flags, bool& success, bool& dontAssign, Attribute& value)
{
	bool unassigned = false;
	T result = parse_rule(tag, first, last, context, skip, flags, success, unassigned);
	if (! unassigned)
		value = std::move(result);
	dontAssign = unassigned;
}

} // namespace Private

// The parser recurses once per level of nesting. The limit keeps hostile input to a recursive type
// from overflowing the stack; lower it for threads with small stacks.
inline constexpr std::size_t defaultMaxDepth = 256;

// Separator is ',' as in a C++ braced initialiser; ';' is the other choice.
template <typename T, char Separator = ',', std::size_t MaxDepth = defaultMaxDepth>
std::expected<Parsed<T>, ParseError> parse(std::string_view input)
{
	static_assert(Separator == ',' || Separator == ';', "The separator must be ',' or ';'");
	static_assert(MaxDepth > 0, "The value itself is one level");
	namespace bp = boost::parser;

	if (input.empty())
		input = "";

	Private::Tree tree(input, MaxDepth);
	std::optional<T> result;

	const auto store = [&result](auto& context) { result.emplace(std::move(bp::_attr(context))); };
	const auto start = Private::rule<T, Separator, true>[store] >> bp::eoi;

	// bp::parse instantiates the whole grammar twice, with and without tracing, because tracing is
	// a runtime argument. Asking for the untraced one halves the compiler's work and memory.
	auto first = input.begin();
	const auto last = input.end();
	const auto grammar = bp::with_globals(start, tree);
	const bool complete = bp::detail::skip_parse_impl<false>(
							  first, last, grammar, Private::spaces(), grammar.error_handler_)
		&& first == last && result;
	if (complete)
		return Parsed<T> { std::move(*result), tree.release() };

	tree.invalidateRoot();
	auto root = tree.release();

	if (const auto at = tree.tooDeepAt())
		return std::unexpected(ParseError {
			std::format("Input nested deeper than {} levels at offset {}", MaxDepth, *at), *at, std::move(root) });

	const ParseNode& failed = *root->errorNode();
	const auto offset = failed.reach();
	const auto found = input.substr(std::min(offset, input.size()), 24);
	auto message = std::format("Error parsing {} at offset {} ({})", failed.typeName(), offset,
		found.empty() ? std::string("end of input") : std::format("'{}'", found));
	for (ParseNode::Ref n = failed; n->parent(); n = n->parent())
		message += std::format("\n  in {} of {}", n->componentName(), n->parent()->typeName());

	// A rejection short of the failure was backtracked over and is not the cause.
	if (const auto& rejection = tree.rejection(); rejection && rejection->at >= offset)
		message += std::format("\n  {} rejected it: {}", rejection->typeName, rejection->reason);

	return std::unexpected(ParseError { std::move(message), offset, std::move(root) });
}

} // namespace StringConverter26
