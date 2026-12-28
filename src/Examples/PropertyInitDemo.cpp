// Initialise a propertied object from text: StringConverter26 + MetaUtils26/Property.h
//
//   name = value; name = value; ...
//
// Property.h says which properties exist and how to get and set them.
// StringConverter26 turns each value's text into the property's C++ type.
// Nothing is registered twice: there is no name table and no per-class parser.

#include <StringConverter26/StringConverter26.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <charconv>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>
#include <cstddef>
#include <type_traits>
#include <ranges>

import MetaUtils26;

namespace sc = StringConverter26;
using MetaUtils26::Getter;
using MetaUtils26::GetterSetter;
using MetaUtils26::Setter;
using MetaUtils26::SetterOnly;

// ===========================================================================
// 1. Value types: plain C++, no registration
// ===========================================================================

enum class Phase { InitialState, Running, Stopped };

struct Status
{
	int code = 0;
	std::string text;
};

struct State
{
	Phase phase {};
	int retries = 0;
	Status status;
};

struct Point
{
	int x = 0;
	int y = 0;
};

struct Circle
{
	Point centre;
	double radius = 0;
};

struct Rect
{
	Point from;
	Point to;
};

// The first alternative that matches wins. Anything that is not a Circle or a
// Rect falls through to the polygon.
using Shape = std::variant<Circle, Rect, std::vector<Point>>;

// Recursion through a vector
struct Menu
{
	std::string title;
	std::vector<Menu> children;
};

// Recursion through optional children
struct Node
{
	int value = 0;
	std::optional<std::indirect<Node>> left;
	std::optional<std::indirect<Node>> right;
};

// ===========================================================================
// 2. Custom notations
// ===========================================================================

struct Colour
{
	unsigned r = 0, g = 0, b = 0;
};

template <>
struct StringConverter26::CustomConverter<Colour>
{
	static std::expected<Colour, std::string> fromString(std::string_view text)
	{
		if (! text.starts_with("rgb(") || ! text.ends_with(')'))
			return std::unexpected("expected rgb(r, g, b)");

		// The inside is just a tuple, so the library can read it
		return sc::fromString<std::tuple<unsigned, unsigned, unsigned>>(text.substr(4, text.size() - 5))
			.transform([](const auto& t) {
				const auto [r, g, b] = t;
				return Colour { r, g, b };
			});
	}

	static std::string toString(const Colour& c) { return std::format("rgb({}, {}, {})", c.r, c.g, c.b); }
};

// A type you don't own can be given a notation too: 250ms, 3s
template <>
struct StringConverter26::CustomConverter<std::chrono::milliseconds>
{
	static std::expected<std::chrono::milliseconds, std::string> fromString(std::string_view text)
	{
		long long count = 0;
		const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), count);
		const std::string_view unit(end, text.data() + text.size());

		if (ec == std::errc {} && unit == "ms")
			return std::chrono::milliseconds(count);
		if (ec == std::errc {} && unit == "s")
			return std::chrono::seconds(count);
		return std::unexpected("expected <n>ms or <n>s");
	}

	static std::string toString(std::chrono::milliseconds d) { return std::format("{}ms", d.count()); }
};

// ===========================================================================
// 3. The propertied object
// ===========================================================================

// PropertyInfo: compile-time metadata carried by the annotation
struct Range
{
	double min;
	double max;
};

class Widget
{
public:
	// Function properties, paired by name. The setter may reject a value.
	[[= Getter<"port">]] int port() const { return m_port; }

	[[= Setter<"port">]] std::expected<void, std::string> setPort(int port)
	{
		if (port < 1024 || port > 65535)
			return std::unexpected(std::format("port {} is not in [1024, 65535]", port));
		m_port = port;
		return {};
	}

	// Write-only: can be loaded, is never dumped
	[[= SetterOnly<"token">]] void setToken(const std::string& token) { m_tokenHash = std::hash<std::string> {}(token); }

	// Read-only, computed
	[[= Getter<"summary">]] std::string summary() const
	{
		return std::format("{} shape(s), port {}, token {}", m_shapes.size(), m_port, m_tokenHash ? "set" : "unset");
	}

private:
	// Private data members can be properties
	[[= GetterSetter<"prop1">]] bool m_enabled = false;
	[[= GetterSetter<"prop2">]] State m_state;
	[[= GetterSetter<"prop3">]] std::vector<Shape> m_shapes;
	[[= GetterSetter<"palette">]] std::vector<Colour> m_palette;
	[[= GetterSetter<"timeout">]] std::chrono::milliseconds m_timeout { 1000 };
	[[= GetterSetter<"menu">]] Menu m_menu;
	[[= GetterSetter<"tree">]] Node m_tree;
	[[= GetterSetter<"mixed">]] std::tuple<char, std::array<double, 3>, std::pair<std::string, int>> m_mixed {};
	[[= GetterSetter<"width">]] std::optional<double> m_width;
	[[= GetterSetter<"workers", Range { 1, 64 }>]] int m_workers = 4;

	int m_port = 8080;
	std::size_t m_tokenHash = 0;
};

// ===========================================================================
// 4. Generic machinery: works for ANY annotated class
// ===========================================================================

// A name and value as views into the config, so error offsets map back to it
struct Assignment
{
	std::string_view name;
	std::string_view value;
};

std::string_view trim(std::string_view s)
{
	constexpr std::string_view space = " \t\r\n";
	const auto first = s.find_first_not_of(space);
	if (first == std::string_view::npos)
		return s.substr(s.size());
	return s.substr(first, s.find_last_not_of(space) - first + 1);
}

// Split at ';' outside quotes, braces and parentheses
std::vector<Assignment> split(std::string_view config)
{
	std::vector<Assignment> result;
	std::size_t start = 0;
	int depth = 0;
	bool quoted = false;

	auto emit = [&](std::size_t end) {
		const auto statement = trim(config.substr(start, end - start));
		if (statement.empty())
			return;
		const auto equals = statement.find('=');
		if (equals == std::string_view::npos)
			result.push_back({ statement, {} }); // reported by load()
		else
			result.push_back({ trim(statement.substr(0, equals)), trim(statement.substr(equals + 1)) });
	};

	for (std::size_t i = 0; i < config.size(); ++i)
	{
		const char c = config[i];
		if (quoted)
		{
			if (c == '\\')
				++i;
			else if (c == '"')
				quoted = false;
		}
		else if (c == '\'' && i + 2 < config.size() && config[i + 2] == '\'')
			i += 2; // a quoted char such as ';'
		else if (c == '"')
			quoted = true;
		else if (c == '{' || c == '(')
			++depth;
		else if (c == '}' || c == ')')
			--depth;
		else if (c == ';' && depth == 0)
		{
			emit(i);
			start = i + 1;
		}
	}
	emit(config.size());
	return result;
}

// Runtime name -> compile-time property
template <typename T, typename F>
bool withProperty(std::string_view name, F&& f)
{
	bool found = false;
	MetaUtils26::Properties<T>::DoForEach([&]<typename P>(P property) {
		if (! found && name == P::Name)
		{
			found = true;
			f(property);
		}
	});
	return found;
}

std::string location(std::string_view config, std::size_t offset)
{
	const auto before = config.substr(0, offset);
	const auto line = std::ranges::count(before, '\n') + 1;
	const auto newline = before.rfind('\n');
	const auto column = newline == std::string_view::npos ? offset + 1 : offset - newline;
	return std::format("line {}, column {}", line, column);
}

// All or nothing: the object changes only if every assignment succeeds.
// Returns every problem found, not just the first.
template <typename T>
std::vector<std::string> load(T& object, std::string_view config)
{
	T staged = object;
	std::vector<std::string> errors;
	std::vector<std::string_view> seen;

	for (const auto [name, text] : split(config))
	{
		auto fail = [&](std::string_view why, std::size_t offset = 0) {
			const auto at = static_cast<std::size_t>(text.data() ? text.data() - config.data() : name.data() - config.data());
			errors.push_back(std::format("{}: {}: {}", location(config, at + offset), name, why));
		};

		if (! text.data())
		{
			fail("expected name = value");
			continue;
		}
		if (std::ranges::contains(seen, name))
		{
			fail("assigned twice");
			continue;
		}
		seen.push_back(name);

		const bool known = withProperty<T>(name, [&]<typename P>(P) {
			using Def = typename P::Def;
			using Value = typename Def::type;

			if constexpr (! Def::writable)
				fail("is read-only");
			else
			{
				auto parsed = sc::parse<Value>(text);
				if (! parsed)
				{
					// parsed.error().offset is relative to this value's text
					fail(parsed.error().message, parsed.error().offset);
					return;
				}

				if constexpr (requires { P::info.min; P::info.max; })
				{
					if (parsed->value < P::info.min || parsed->value > P::info.max)
					{
						fail(std::format("{} is not in [{}, {}]", parsed->value, P::info.min, P::info.max));
						return;
					}
				}

				if constexpr (std::is_void_v<decltype(Def::set(staged, std::move(parsed->value)))>)
					Def::set(staged, std::move(parsed->value));
				else if (const auto accepted = Def::set(staged, std::move(parsed->value)); ! accepted)
					fail(accepted.error());
			}
		});

		if (! known)
			fail("no such property");
	}

	if (errors.empty())
		object = std::move(staged);
	return errors;
}

// The inverse of load(): every property that can be both read and written
template <typename T>
std::string save(const T& object)
{
	std::string out;
	MetaUtils26::Properties<T>::DoForEach([&]<typename P>(P) {
		using Def = typename P::Def;
		if constexpr (Def::readable && Def::writable)
			out += std::format("{} = {};\n", P::Name, sc::toString(Def::get(object)));
	});
	return out;
}

// A self-describing schema, straight from the annotations
template <typename T>
void describe()
{
	MetaUtils26::Properties<T>::DoForEach([]<typename P>(P) {
		using Def = typename P::Def;
		std::print("  {:8} {}{}  {}", P::Name, Def::readable ? 'r' : '-', Def::writable ? 'w' : '-',
			sc::typeName<typename Def::type>);
		if constexpr (requires { P::info.min; P::info.max; })
			std::print("  [{}, {}]", P::info.min, P::info.max);
		std::println("");
	});
}

void printTree(const sc::ParseNode& node, int depth = 0)
{
	std::println("  {:{}}{} : {} = {}", "", depth * 2,
		node.componentName().empty() ? std::string_view("value") : node.componentName(),
		node.typeName(), node.parsedText());
	for (const sc::ParseNode& child : node.children())
		printTree(child, depth + 1);
}

// What is under the cursor? (hover text for a config editor)
template <typename T>
void explain(std::string_view config, std::size_t cursor)
{
	for (const auto [name, text] : split(config))
	{
		if (! text.data())
			continue;
		const auto begin = static_cast<std::size_t>(text.data() - config.data());
		if (cursor < begin || cursor >= begin + text.size())
			continue;

		withProperty<T>(name, [&]<typename P>(P) {
			const auto parsed = sc::parse<typename P::Def::type>(text);
			if (! parsed)
				return;
			if (const auto leaf = parsed->tree->leafAt(cursor - begin))
			{
				std::println("  {} is a {}", leaf->parsedText(), leaf->typeName());
				for (auto node = leaf; node->parent(); node = node->parent())
					std::println("    {} of {}", node->componentName(), node->parent()->typeName());
				std::println("      in property {}", name);
			}
		});
	}
}

// ===========================================================================
// 5. Show it off
// ===========================================================================

constexpr std::string_view config = R"cfg(
prop1 = true;
prop2 = InitialState, 0, { 10, "OK"};
prop3 = {{0, 0}, 2.5},
        {{1, 1}, {4, 4}},
        {{0, 0}, {5, 0}, {5, 5}};
palette = rgb(255, 0, 0), rgb(0, 128, 255);
timeout = 3s;
menu = "File", {{"Open", {}}, {"Recent; {old}", {{"a.txt", {}}}}};
tree = 1, {{2, {}, {}}}, {{3, {{4, {}, {}}}, {}}};
mixed = ';', {0.5, 1.5, 2.5}, {"answer", 42};
width = 1.25;
workers = 16;
port = 9000;
token = "s3cret; not dumped"
)cfg";

int main()
{
	std::println("== Schema ==");
	describe<Widget>();

	Widget widget;
	std::println("\n== Load ==");
	const auto errors = load(widget, config);
	for (const auto& error : errors)
		std::println("{}", error);
	if (! errors.empty())
		return 1;
	std::println("{}", save(widget));
	std::println("summary: {}", widget.summary());

	std::println("\n== Round trip ==");
	const std::string saved = save(widget);
	Widget copy;
	const bool same = load(copy, saved).empty() && save(copy) == saved;
	std::println("  save -> load -> save is {}", same ? "identical" : "DIFFERENT");

	std::println("\n== Partial update: empty optional and empty list ==");
	for (const auto& error : load(copy, "width = ; palette = ;"))
		std::println("{}", error);
	std::println("{}", save(copy));

	std::println("== Bad input: all reported, nothing applied ==");
	constexpr std::string_view bad = R"cfg(
prop1 = false;
prop2 = Running, 1, {200, Oops};
prop3 = {{0, 0}, five};
timeout = 3h;
workers = 1000;
port = 80;
summary = "x";
colour = 1;
prop1 = true;
)cfg";
	for (const auto& error : load(widget, bad))
		std::println("{}\n", error);
	std::println("  widget unchanged: {}", save(widget) == saved);

	std::println("\n== Under the cursor ==");
	explain<Widget>(config, config.find("\"OK\""));
	explain<Widget>(config, config.find("2.5}"));

	std::println("\n== Parse tree of prop2 ==");
	if (const auto parsed = sc::parse<State>(R"(InitialState, 0, { 10, "OK"})"))
		printTree(*parsed->tree);

	return same ? 0 : 1;
}
