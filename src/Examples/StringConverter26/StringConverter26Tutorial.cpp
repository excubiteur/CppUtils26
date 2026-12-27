// StringConverter26 tutorial. Read it top to bottom, or run it and read the output.

#include <StringConverter26/StringConverter26.h>

#include <print>

namespace sc = StringConverter26;

// Plain aggregates and enums need no registration: names and types come from C++26 reflection.
struct Point
{
	int x = 0;
	int y = 0;
};

enum class Style
{
	Solid,
	Dashed
};

struct Path
{
	std::string label;
	std::vector<Point> points;
	Style style {};
	std::optional<double> width;
};

struct Circle
{
	Point centre;
	double radius = 0;
};

struct Layer
{
	std::string name;
	std::vector<std::variant<Path, Circle>> items;
};

struct Drawing
{
	std::array<Point, 2> bounds;
	std::vector<Layer> layers;
};

// RECURSIVE STRUCTURES ARE SUPPORTED: a Node holds optional Nodes, to any depth.
// std::optional<Node> cannot be a member of Node, because optional needs a complete type.
// C++26's std::indirect<Node> does not, and behaves as a Node held by value.
struct Node
{
	std::optional<std::indirect<Node>> left;
	std::optional<std::indirect<Node>> right;
};

// A type with its own notation. Specialise CustomConverter; reflection is then not used.
struct Colour
{
	unsigned r = 0, g = 0, b = 0;
};

template <>
struct StringConverter26::CustomConverter<Colour>
{
	// The text handed to you is one bare word, or word(...) with balanced parentheses.
	static std::expected<Colour, std::string> fromString(std::string_view text)
	{
		if (! text.starts_with("rgb(") || ! text.ends_with(')'))
			return std::unexpected("expected rgb(r, g, b)");
		// Let the library parse the inside: it is a tuple of three values.
		auto parts = sc::fromString<std::tuple<unsigned, unsigned, unsigned>>(text.substr(4, text.size() - 5));
		if (! parts)
			return std::unexpected(parts.error());
		const auto [r, g, b] = *parts;
		return Colour { r, g, b };
	}

	static std::string toString(const Colour& c) { return std::format("rgb({}, {}, {})", c.r, c.g, c.b); }
};

namespace
{

void section(std::string_view title, std::string_view commentary)
{
	std::println("\n== {} ==\n{}\n", title, commentary);
}

// Reads a value and prints it written back. fromString returns std::expected;
// value() throws if the tutorial ever feeds them something wrong.
template <typename T>
T show(std::string_view input)
{
	std::println("  read  {}", input);
	T value = sc::fromString<T>(input).value();
	std::println("  wrote {}", sc::toString(value));
	return value;
}

} // namespace

int main()
{
	section("1. Scalars",
		"fromString<T> and toString convert single values. Strings are quoted, and so\n"
		"are chars that would otherwise be punctuation. The whole input must be consumed.");
	show<int>("42");
	show<bool>("true");
	show<double>("2.5e3");
	show<std::string>(R"("a \"quoted\" word, with a comma")");
	show<Style>("Dashed");

	section("2. Containers",
		"Elements are separated by commas. A nested container takes braces, as in a C++\n"
		"initialiser. The outermost one does not.");
	show<std::vector<int>>("1, 2, 3");
	show<std::vector<std::vector<int>>>("{1, 2}, {}, {3}");
	show<std::pair<std::string, int>>(R"("answer", 42)");
	show<std::tuple<int, char, std::array<double, 2>>>("1, x, {0.5, 1.5}");

	section("3. Aggregates",
		"Fields are read in declaration order. A nested optional is {} when empty\n"
		"and {value} when set.");
	show<Point>("3, 4");
	const Path path = show<Path>(R"("outline", {{0, 0}, {10, 0}, {10, 5}}, Solid, {1.5})");
	std::println("  path.points[2].y = {}", path.points[2].y);

	section("4. Nesting",
		"A Drawing holds Layers, which hold variants of Path or Circle, which hold\n"
		"Points. A variant takes the first alternative that matches, in declaration\n"
		"order. Give alternatives different shapes: two structs with the same field\n"
		"types cannot be told apart.");
	const Drawing drawing = show<Drawing>(
		R"({{0, 0}, {100, 100}}, {{"ink", {{"edge", {{0, 0}, {1, 1}}, Dashed, {}}, {{5, 5}, 2}}}})");
	std::println("  second item is a Circle: {}", std::holds_alternative<Circle>(drawing.layers[0].items[1]));

	section("5. Recursive structures",
		"Node contains Nodes. A missing child is {}; a present one is wrapped in the\n"
		"optional's braces and then the Node's own, hence {{left, right}}.");
	std::println("  no children:");
	show<Node>("{}, {}");
	std::println("  one level:");
	show<Node>("{{{}, {}}}, {}");
	std::println("  two levels:");
	show<Node>("{{{}, {{{}, {}}}}}, {{{}, {}}}");
	std::println("  three levels:");
	const Node tree = show<Node>("{{{{{{{}, {}}}, {}}}, {}}}, {}");
	std::println("  left->left->left exists: {}", (*(*tree.left)->left)->left.has_value());

	section("6. Your own notation",
		"Colour has a CustomConverter specialisation and composes like any other type.");
	show<std::vector<Colour>>("rgb(255, 0, 0), rgb(0, 128, 255)");

	section("7. Errors",
		"Failures are values. The message gives the offset and the path to the field.");
	const std::string bad = R"({{0, 0}, {9, 9}}, {{"ink", {{{5, five}, 2}}}})";
	if (const auto result = sc::fromString<Drawing>(bad); ! result)
		std::println("{}", result.error());

	section("8. The parse tree",
		"parse<T> returns the value and a tree of what was read, with views into the\n"
		"input. An editor can use it to find the value under the cursor. Keep the\n"
		"input alive as long as the tree.");
	const std::string source = R"("outline", {{0, 0}, {10, 20}}, Solid, {})";
	const auto parsed = sc::parse<Path>(source).transform_error([](const auto& error) { return error.message; });
	// Lookups return std::optional<const ParseNode&>.
	if (const auto leaf = parsed.value().tree->leafAt(source.find("20")))
	{
		std::println("  under the cursor: {} ({})", leaf->parsedText(), leaf->typeName());
		for (auto node = leaf; node->parent(); node = node->parent())
			std::println("    {} of {}", node->componentName(), node->parent()->typeName());
	}

	section("9. Spans",
		"A span owns nothing. toString writes one like any list. To read, give fromString\n"
		"a span over your own storage; it returns the part it filled.");
	std::array<int, 8> buffer {};
	const std::span<int> filled = sc::fromString("10, 20, 30", std::span<int>(buffer)).value();
	std::println("  filled {} of {} slots", filled.size(), buffer.size());
	std::println("  wrote {}", sc::toString(filled));

	section("10. Another separator", "Pass ';' as a template argument in both directions.");
	const std::string text = sc::toString<';'>(Point { 1, 2 });
	std::println("  wrote {}", text);
	const Point back = sc::fromString<Point, ';'>(text).value();
	std::println("  read back x = {}, y = {}", back.x, back.y);
}
