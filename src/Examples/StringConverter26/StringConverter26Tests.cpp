#include <StringConverter26/StringConverter26.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <print>
#include <source_location>

using namespace StringConverter26;

static int failures = 0;
static int checks = 0;

void check(bool ok, std::source_location where = std::source_location::current())
{
	++checks;
	if (! ok)
	{
		++failures;
		std::println("FAIL {}:{}", where.file_name(), where.line());
	}
}

enum class Colour
{
	Red,
	Green
};

struct Point
{
	int x = 0;
	int y = 0;
	bool operator==(const Point&) const = default;
};

struct Shape
{
	std::string name;
	std::vector<Point> points;
	Colour colour {};
	std::optional<double> scale;
	bool operator==(const Shape&) const = default;
};

struct Single
{
	std::string s;
	bool operator==(const Single&) const = default;
};

struct Version
{
	int major = 0;
	int minor = 0;
	bool operator==(const Version&) const = default;
};

template <>
struct StringConverter26::CustomConverter<Version>
{
	static std::expected<Version, std::string> fromString(std::string_view s)
	{
		if (! s.starts_with("v(") || ! s.ends_with(')'))
			return std::unexpected("bad version");
		return StringConverter26::fromString<std::pair<int, int>>(s.substr(2, s.size() - 3))
			.transform([](auto p) { return Version { p.first, p.second }; });
	}

	static std::string toString(const Version& v) { return std::format("v({}, {})", v.major, v.minor); }
};

template <typename T>
void roundTrip(std::string_view expected, const T& value,
	std::source_location where = std::source_location::current())
{
	const auto text = toString(value);
	check(text == expected, where);
	const auto back = fromString<T>(expected);
	check(back && *back == value, where);
}

template <typename T>
bool rejects(std::string_view s)
{
	return ! fromString<T>(s);
}

void scalars()
{
	roundTrip("42", 42);
	roundTrip("true", true);
	roundTrip("a", 'a');
	roundTrip("' '", ' ');
	roundTrip("','", ',');
	roundTrip("';'", ';');
	roundTrip("'''", '\'');
	roundTrip("-128", std::int8_t { -128 });
	roundTrip("255", std::uint8_t { 255 });
	roundTrip("-9223372036854775808", std::numeric_limits<std::int64_t>::min());
	roundTrip("18446744073709551615", std::numeric_limits<std::uint64_t>::max());
	roundTrip("0.1", 0.1);
	roundTrip("1.5", 1.5f);
	roundTrip("2.25", 2.25L);
	roundTrip("Green", Colour::Green);
	roundTrip(R"("say \"hi\" \\ bye")", std::string("say \"hi\" \\ bye"));
	roundTrip("\"  Việt Nam à côté  \"", std::string("  Việt Nam à côté  "));
	roundTrip("\"\"", std::string());
	roundTrip("v(1, 2)", Version { 1, 2 });

	check(fromString<int>("  +7  ") == 7);
	check(fromString<int>("-7") == -7);
	check(std::isinf(fromString<double>("inf").value_or(0)));
	check(fromString<bool>("0") == false);
	check(rejects<int>(""));
	check(rejects<int>("+-7"));
	check(rejects<int>("1.5"));
	check(rejects<int>("1 2"));
	check(rejects<std::int8_t>("128"));
	check(rejects<std::uint32_t>("-1"));
	check(rejects<std::uint32_t>("4294967296"));
	check(rejects<double>("1e99999"));
	check(rejects<bool>("yes"));
	check(rejects<Colour>("Blue"));
	check(rejects<std::string>("bare"));
	check(rejects<std::string>("\"open"));
	check(rejects<Version>("v(1, 2"));
	// toString cannot fail. An unnamed value comes out as a number that does not read back.
	check(toString(static_cast<Colour>(99)) == "99");
	check(rejects<Colour>("99"));
}

void containers()
{
	using V = std::vector<int>;
	roundTrip("", V {});
	roundTrip("1, 2, 3", V { 1, 2, 3 });
	roundTrip("{1}, {}, {2, 3}", std::vector<V> { { 1 }, {}, { 2, 3 } });
	roundTrip("{{1}}, {{2}}", std::vector<std::vector<V>> { { { 1 } }, { { 2 } } });
	roundTrip("true, false", std::vector<bool> { true, false });
	roundTrip("1, 2, 3", std::array<int, 3> { 1, 2, 3 });
	roundTrip("1", std::array<int, 1> { 1 });
	roundTrip("1, \"a,}\"", std::pair<int, std::string> { 1, "a,}" });
	roundTrip("1, {2}, '}'", std::tuple<int, V, char> { 1, { 2 }, '}' });
	roundTrip("v(1, 2), v(3, 4)", std::vector<Version> { { 1, 2 }, { 3, 4 } });

	roundTrip("", std::optional<int> {});
	roundTrip("5", std::optional<int> { 5 });
	roundTrip("{}", std::optional<V> { V {} });
	roundTrip("{}", std::optional<std::optional<int>> { std::optional<int> {} });
	roundTrip("{1}, {}", std::vector<std::optional<int>> { 1, {} });

	check(fromString<V>(" 1 ,\n 2 ") == V { 1, 2 });
	check(fromString<V>("1,2") == V { 1, 2 });
	check(rejects<V>("1,"));
	check(rejects<V>(",1"));
	check(rejects<V>("1; 2"));
	check(rejects<V>("{1, 2}"));
	check(rejects<std::vector<V>>("{1,}"));
	check(rejects<std::array<int, 2>>("1"));
	check(rejects<std::array<int, 2>>("1,,2"));
	check(rejects<std::array<int, 2>>("1, 2, 3"));

	// Large arrays compile to the same single repetition as small ones.
	std::array<int, 1000> big {};
	for (int i = 0; auto& element : big)
		element = i++;
	check(fromString<std::array<int, 1000>>(toString(big)) == big);
	check(rejects<std::array<int, 1000>>("1, 2"));

	// The other separator, chosen at compile time.
	const std::vector<Point> points { { 1, 2 }, { 3, 4 } };
	check(toString<';'>(points) == "{1; 2}; {3; 4}");
	check(fromString<std::vector<Point>, ';'>("{1; 2}; {3; 4}") == points);
	check(! fromString<std::vector<Point>, ';'>("{1, 2}"));
}

// Aggregates nested up to five levels: Fleet, Robot, Arm, Joint, Vec3 / Limits.
struct Vec3
{
	double x = 0, y = 0, z = 0;
	bool operator==(const Vec3&) const = default;
};

struct Limits
{
	double low = 0, high = 0;
	bool operator==(const Limits&) const = default;
};

struct Joint
{
	std::string name;
	Vec3 origin;
	std::optional<Limits> limits;
	bool operator==(const Joint&) const = default;
};

struct Gripper
{
	double width = 0;
	bool operator==(const Gripper&) const = default;
};

struct Camera
{
	int columns = 0, rows = 0;
	bool operator==(const Camera&) const = default;
};

struct Arm
{
	std::vector<Joint> joints;
	std::variant<Gripper, Camera> tool;
	bool operator==(const Arm&) const = default;
};

struct Robot
{
	std::string id;
	std::array<Arm, 2> arms;
	std::pair<Vec3, Vec3> bounds;
	bool operator==(const Robot&) const = default;
};

struct Fleet
{
	std::vector<Robot> robots;
	std::tuple<Version, std::vector<Colour>> meta;
	bool operator==(const Fleet&) const = default;
};

void nestedAggregates()
{
	const Joint shoulder { "shoulder", { 0, 0, 1 }, Limits { -90, 90 } };
	const Joint wrist { "wrist", { 0, 0.5, 1 }, std::nullopt };
	const std::string shoulderText = "{\"shoulder\", {0, 0, 1}, {{-90, 90}}}";
	const std::string wristText = "{\"wrist\", {0, 0.5, 1}, {}}";

	// Aggregate inside an aggregate, and an optional one.
	roundTrip("\"wrist\", {0, 0.5, 1}, {}", wrist);

	// Aggregates in a vector and in a variant.
	const Arm left { { shoulder, wrist }, Gripper { 0.1 } };
	const Arm right { {}, Camera { 640, 480 } };
	const std::string joints = "{" + shoulderText + ", " + wristText + "}";
	roundTrip(joints + ", {0.1}", left);
	roundTrip("{}, {640, 480}", right);

	// Aggregates in an array and a pair.
	const Robot robot { "r1", { left, right }, { { -1, -1, 0 }, { 1, 1, 2 } } };
	const std::string robotText
		= "\"r1\", {{" + joints + ", {0.1}}, {{}, {640, 480}}}, {{-1, -1, 0}, {1, 1, 2}}";
	roundTrip(robotText, robot);

	// Vector of all of the above, beside a tuple.
	const Fleet fleet { { robot, robot }, { Version { 2, 1 }, { Colour::Red, Colour::Green } } };
	const std::string fleetText = "{{" + robotText + "}, {" + robotText + "}}, {v(2, 1), {Red, Green}}";
	roundTrip(fleetText, fleet);

	// An error deep down reports the whole path.
	std::string broken = fleetText;
	broken.replace(broken.find("480"), 3, "tall");
	const auto result = fromString<Fleet>(broken);
	check(! result);
	for (std::string_view step : { "in rows of Camera", "in tool of Arm", "in 1 of std::array<Arm, 2>",
			 "in arms of Robot", "in 0 of std::vector<Robot>", "in robots of Fleet" })
		check(! result && result.error().contains(step));

	// Gripper and Camera both fail on the first token here, so the error names the variant.
	const auto unclear = parse<Arm>("{}, {wide}");
	check(! unclear && unclear.error().tree->errorNode()->typeName() == "std::variant<Gripper, Camera>");
}

enum class Wide : long
{
	Far = 100000
};

template <typename T>
struct Box
{
	T content;
	bool operator==(const Box&) const = default;
};

void reflection()
{
	// No registration and no value range: enumerators come from the compiler.
	roundTrip("Far", Wide::Far);
	roundTrip("{Far}, {{1}}", std::pair { Box { Wide::Far }, Box { std::vector { 1 } } });
	static_assert(typeName<std::vector<std::array<int, 12>>> == "std::vector<std::array<int, 12>>");
	static_assert(typeName<std::variant<std::string, std::pair<int, bool>>>
		== "std::variant<std::string, std::pair<int, bool>>");
}

struct Tree
{
	std::string name;
	std::vector<Tree> children;
	bool operator==(const Tree&) const = default;
};

// Rules can refer to themselves, so recursive types work.
void recursion()
{
	const Tree leaf { "c", {} };
	roundTrip("\"a\", {{\"b\", {{\"c\", {}}}}, {\"c\", {}}}", Tree { "a", { Tree { "b", { leaf } }, leaf } });

	const auto bad = fromString<Tree>("\"a\", {{\"b\", {{oops, {}}}}}");
	check(! bad && bad.error().contains("in name of Tree"));
}

struct Record
{
	int a, b, c;
	std::string d;
	double e, f;
	bool g, h;
	int i, j, k;
	std::vector<int> l;
	int m, n, o, p;
	bool operator==(const Record&) const = default;
};

void wideStructs()
{
	roundTrip("1, 2, 3, \"d\", 5, 6, true, false, 9, 10, 11, {12}, 13, 14, 15, 16",
		Record { 1, 2, 3, "d", 5, 6, true, false, 9, 10, 11, { 12 }, 13, 14, 15, 16 });
}

struct Reading
{
	std::string_view::size_type count;
	std::span<const int> samples;
};

void spans()
{
	const std::array<int, 3> source { 1, 2, 3 };
	check(toString(std::span(source)) == "1, 2, 3");
	check(toString(std::span<const int> {}) == "");
	check(toString(Reading { 3, source }) == "3, {1, 2, 3}");
	check(toString(std::vector { std::span<const int>(source).first(1), std::span<const int>(source).last(2) })
		== "{1}, {2, 3}");

	std::array<int, 4> buffer { 9, 9, 9, 9 };
	const auto filled = fromString("1, 2", std::span<int>(buffer));
	check(filled && filled->size() == 2 && filled->data() == buffer.data());
	check(buffer == std::array { 1, 2, 9, 9 });

	check(! fromString("1, 2, 3, 4, 5", std::span<int>(buffer)));
	check(! fromString("1, x", std::span<int>(buffer)));
	check(! fromString("1, 2", std::span(buffer))); // fixed extent: exactly four
	check(buffer == std::array { 1, 2, 9, 9 });
	check(fromString<';'>("4; 3; 2; 1", std::span(buffer)).has_value());
	check(buffer == std::array { 4, 3, 2, 1 });

	static_assert(typeName<std::span<int>> == "std::span<int>");
	static_assert(typeName<std::span<const int, 4>> == "std::span<const int, 4>");
}

struct Branch
{
	std::variant<std::vector<Branch>, std::array<std::vector<Branch>, 2>> next;
};

void depthLimit()
{
	// Each Tree is two levels: the struct and its vector.
	const auto nested = [](std::size_t braces) { return std::string(braces, '{') + std::string(braces, '}'); };
	check(fromString<Tree>("\"a\", {}").has_value());

	using Lists = std::vector<std::vector<int>>;
	check(fromString<Lists, ',', 3>("{1}").has_value());
	check(! fromString<Lists, ',', 2>("{1}"));

	std::string hostile;
	for (int i = 0; i < 100000; ++i)
		hostile += "\"n\", {{";
	const auto result = parse<Tree>(hostile);
	check(! result && result.error().message.contains("nested deeper than 256 levels"));

	// Two recursive alternatives must not multiply the work when the limit is hit.
	const auto branching = fromString<Branch>(nested(100000));
	check(! branching && branching.error().contains("nested deeper"));
}

// RECURSIVE STRUCTURES ARE SUPPORTED: a Node holds optional Nodes, to any depth.
// std::optional<Node> cannot be a member of Node, because optional needs a complete type.
// C++26's std::indirect<Node> does not, and behaves as a Node held by value.
struct Node
{
	std::optional<std::indirect<Node>> left;
	std::optional<std::indirect<Node>> right;
	bool operator==(const Node&) const = default;
};

void binaryTree()
{
	// No children
	const Node leaf;
	roundTrip("{}, {}", leaf);

	// One level: one side, the other, both
	roundTrip("{{{}, {}}}, {}", Node { std::indirect(leaf), std::nullopt });
	roundTrip("{}, {{{}, {}}}", Node { std::nullopt, std::indirect(leaf) });
	roundTrip("{{{}, {}}}, {{{}, {}}}", Node { std::indirect(leaf), std::indirect(leaf) });

	// Two and three levels, unbalanced
	const Node two { std::indirect(Node { std::nullopt, std::indirect(leaf) }), std::nullopt };
	roundTrip("{{{}, {{{}, {}}}}}, {}", two);
	roundTrip("{{{{{}, {{{}, {}}}}}, {}}}, {{{}, {}}}", Node { std::indirect(two), std::indirect(leaf) });

	// The tree shows Nodes and optionals; std::indirect does not add a level.
	const std::string text = "{{{}, {}}}, {}";
	const auto parsed = parse<Node>(text);
	check(parsed.has_value());
	if (parsed)
	{
		const ParseNode& left = *parsed->tree->children().begin();
		const ParseNode& child = *left.children().begin();
		check(child.typeIs<Node>() && child.parsedText() == "{{}, {}}");
	}

	const auto bad = fromString<Node>("{{{}, {{oops}}}}, {}");
	check(! bad && bad.error().contains("of Node"));
}

void structs()
{
	roundTrip("\"tri\", {{0, 0}, {1, 0}}, Green, {2.5}", Shape { "tri", { { 0, 0 }, { 1, 0 } }, Colour::Green, 2.5 });
	roundTrip("\"\", {}, Red, {}", Shape { "", {}, Colour::Red, std::nullopt });
	roundTrip("\"x\"", Single { "x" });
}

void variants()
{
	using N = std::variant<int, double>;
	roundTrip("1", N { 1 });
	roundTrip("1.5", N { 1.5 });

	using S = std::variant<std::string, Single>;
	roundTrip("\"blah\"", S { "blah" });
	roundTrip("{\"blah\"}", S { Single { "blah" } });

	// Same bracket syntax: arity separates them, then declaration order.
	using C = std::variant<std::pair<int, int>, std::vector<int>>;
	roundTrip("{1, 2}", C { std::pair { 1, 2 } });
	roundTrip("{1, 2, 3}", C { std::vector { 1, 2, 3 } });

	using Mixed = std::vector<std::variant<int, std::string, Point>>;
	roundTrip("1, \"two\", {3, 4}", Mixed { 1, "two", Point { 3, 4 } });

	check(rejects<N>("x"));
}

void tree()
{
	const std::string input = "\"tri\", {{0,0}, {1,2}}, Green, {}";
	auto ok = parse<Shape>(input);
	check(ok.has_value());
	if (! ok)
		return;

	const ParseNode& root = *ok->tree;
	check(root.isValid() && root.typeIs<Shape>() && root.isGeneralizedContainer());
	check(! root.parent() && ! root.errorNode());
	check(root.parsedText() == input);
	check(std::ranges::distance(root.children()) == 4);

	const auto leaf = root.leafAt(input.find('2'));
	check(leaf && leaf->componentName() == "y" && leaf->parsedText() == "2");
	check(leaf && leaf->parent()->componentName() == "1" && leaf->parent()->parent()->componentName() == "points");
	check(! root.leafAt(input.find(',')));

	const auto colour = std::ranges::next(root.children().begin(), 2);
	check((*colour).isEnum() && (*colour).parsedText() == "Green");

	// Backtracked variant alternatives are pruned.
	auto v = parse<std::variant<int, double>>("1.5");
	check(v && std::ranges::distance(v->tree->children()) == 1);
}

void diagnostics()
{
	const std::string input = "\"tri\", {{0,0}, {1,oops}}, Green, {}";
	auto bad = parse<Shape>(input);
	check(! bad);
	if (bad)
		return;

	const auto node = bad.error().tree->errorNode();
	check(node && node->componentName() == "y" && node->typeIs<int>());
	check(bad.error().offset == input.find("oops"));
	check(bad.error().message.contains("in y of Point"));
	check(bad.error().message.contains("in 1 of std::vector<Point>"));
	check(bad.error().message.contains("in points of Shape"));

	auto trailing = parse<Point>("1, 2 junk");
	check(! trailing && trailing.error().offset == 5);

	auto variant = parse<std::variant<int, Point>>("{1,x}");
	check(! variant && variant.error().tree->errorNode()->componentName() == "y");

	check(! parse<Shape>(std::string_view {}));
}

int main()
{
	scalars();
	containers();
	structs();
	binaryTree();
	depthLimit();
	spans();
	wideStructs();
	recursion();
	reflection();
	nestedAggregates();
	variants();
	tree();
	diagnostics();
	std::println("{} checks, {} failures", checks, failures);
	return failures != 0;
}
