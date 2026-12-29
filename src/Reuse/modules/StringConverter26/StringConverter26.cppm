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

export module StringConverter26;

import std;
import MetaUtils26;

export namespace StringConverter26 {

// Customisation point for leaf types. A specialisation provides
//   static std::expected<T, std::string> fromString(std::string_view);
//   static std::string toString(const T&);
// The text is a bare word (no whitespace , ; { } ( ) ") or word(...) with
// balanced parentheses. A specialisation takes priority over every built-in
// rule, including reflection.
template <typename T>
struct CustomConverter;

namespace Concepts {

using MetaUtils26::Specializes;

template <typename T>
concept Customised = requires { sizeof(CustomConverter<T>); };

template <typename T>
concept Vector = Specializes(^^T, ^^std::vector);
template <typename T>
concept Span = Specializes(^^T, ^^std::span);
template <typename T>
concept Array = Specializes(^^T, ^^std::array);
template <typename T>
concept Pair = Specializes(^^T, ^^std::pair);
template <typename T>
concept Tuple = Specializes(^^T, ^^std::tuple);
template <typename T>
concept Optional = Specializes(^^T, ^^std::optional);
template <typename T>
concept Indirect = Specializes(^^T, ^^std::indirect);
template <typename T>
concept Variant = Specializes(^^T, ^^std::variant);

template <typename T>
concept PlainStruct = std::is_class_v<T> && std::is_aggregate_v<T> &&
                      !Array<T> && !std::ranges::range<T> && !Customised<T>;

template <typename T>
concept Container = !Customised<T> && (Vector<T> || Array<T> || Pair<T> ||
                                       Tuple<T> || Optional<T> || Variant<T> ||
                                       Indirect<T> || PlainStruct<T>);

}  // namespace Concepts

}  // namespace StringConverter26

// Not exported: invisible to importers.
namespace StringConverter26::Private {

template <typename T>
inline constexpr auto dataMembers =
    std::define_static_array(std::meta::nonstatic_data_members_of(
        ^^T, std::meta::access_context::unchecked()));

template <typename E>
inline constexpr auto enumerators =
    std::define_static_array(std::meta::enumerators_of(^^E));

template <std::size_t N>
inline constexpr auto indices =
    std::define_static_array(std::views::iota(std::size_t{0}, N));

consteval std::string decimal(std::size_t n) {
  std::string digits;
  do digits.insert(digits.begin(), static_cast<char>('0' + n % 10));
  while (n /= 10);
  return digits;
}

// Like display_string_of, but spells standard containers without their
// defaulted arguments.
consteval std::string composeName(std::meta::info type) {
  type = std::meta::dealias(type);
  if (type == std::meta::dealias(^^std::string)) return "std::string";

  if (std::meta::has_template_arguments(type)) {
    const auto primary = std::meta::template_of(type);
    const auto arguments = std::meta::template_arguments_of(type);

    if (primary == ^^std::vector)
      return "std::vector<" + composeName(arguments[0]) + ">";
    if (primary == ^^std::indirect)
      return "std::indirect<" + composeName(arguments[0]) + ">";
    if (primary == ^^std::optional)
      return "std::optional<" + composeName(arguments[0]) + ">";
    if (primary == ^^std::span) {
      const auto extent = std::meta::extract<std::size_t>(arguments[1]);
      return "std::span<" + composeName(arguments[0]) +
             (extent == std::dynamic_extent ? "" : ", " + decimal(extent)) +
             ">";
    }
    if (primary == ^^std::array)
      return "std::array<" + composeName(arguments[0]) + ", " +
             decimal(std::meta::extract<std::size_t>(arguments[1])) + ">";

    if (primary == ^^std::pair || primary == ^^std::tuple ||
        primary == ^^std::variant) {
      std::string name = primary == ^^std::pair    ? "std::pair<"
                         : primary == ^^std::tuple ? "std::tuple<"
                                                   : "std::variant<";
      for (std::size_t i = 0; i < arguments.size(); ++i)
        name += (i ? ", " : "") + composeName(arguments[i]);
      return name + ">";
    }
  }

  return std::string(std::meta::display_string_of(type));
}

}  // namespace StringConverter26::Private

export namespace StringConverter26 {

template <typename T>
inline constexpr std::string_view typeName =
    std::define_static_string(Private::composeName(^^T));

}  // namespace StringConverter26

namespace StringConverter26::Private {
class Tree;
}

export namespace StringConverter26 {

// One node per value the parser attempted. The text views point into the parsed
// input, so the input must outlive the tree.
class ParseNode {
  struct Key {};

 public:
  using Ref = std::optional<const ParseNode&>;

  ParseNode(Key, std::string componentName, std::string_view typeName,
            std::type_index type)
      : m_componentName(std::move(componentName)),
        m_typeName(typeName),
        m_type(type) {}

  ParseNode(const ParseNode&) = delete;
  ParseNode& operator=(const ParseNode&) = delete;

  // Field name, "first"/"second", index, or variant alternative type. Empty for
  // the root.
  std::string_view componentName() const { return m_componentName; }
  std::string_view typeName() const { return m_typeName; }

  template <typename T>
  bool typeIs() const {
    return m_type == std::type_index(typeid(T));
  }

  bool isBool() const { return typeIs<bool>(); }
  bool isEnum() const { return m_isEnum; }
  bool isGeneralizedContainer() const { return m_isContainer; }
  bool isValid() const { return m_valid; }

  // Valid node: exactly its text. Failed node: everything from where it
  // started.
  std::string_view parsedText() const { return m_text; }

  // Position of parsedText() in the input.
  std::size_t begin() const { return m_begin; }

  // Position of the furthest token matched inside this node.
  std::size_t reach() const { return m_reach; }

  Ref parent() const {
    return m_parent.transform(
        [](ParseNode& p) -> const ParseNode& { return p; });
  }

  auto children() const {
    return m_children |
           std::views::transform(
               [](const auto& p) -> const ParseNode& { return *p; });
  }

  // The deepest failed node, following the branch that consumed the most input.
  // If several variant alternatives got equally far, that is the variant
  // itself: none is a better guess.
  Ref errorNode() const {
    if (m_valid) return std::nullopt;

    Ref best;
    bool tied = false;
    for (const ParseNode& child : children()) {
      if (child.m_valid) continue;
      if (!best || child.m_reach > best->m_reach) {
        best = child;
        tied = false;
      } else if (child.m_reach == best->m_reach)
        tied = true;
    }

    if (best && !tied) return best->errorNode();
    return *this;
  }

  // The leaf whose text covers this position of the input.
  Ref leafAt(std::size_t position) const {
    if (position < m_begin || position >= m_begin + m_text.size())
      return std::nullopt;

    if (m_children.empty()) return *this;

    for (const ParseNode& child : children())
      if (const Ref leaf = child.leafAt(position)) return leaf;

    return std::nullopt;
  }

 private:
  friend class Private::Tree;

  std::string m_componentName;
  std::string_view m_typeName;
  std::type_index m_type;
  bool m_isEnum = false;
  bool m_isContainer = false;
  bool m_valid = false;
  std::string_view m_text;
  std::span<const std::string_view> m_childNames;
  std::size_t m_begin = 0;
  std::size_t m_reach = 0;
  std::optional<ParseNode&> m_parent;
  std::vector<std::unique_ptr<ParseNode>> m_children;
};

}  // namespace StringConverter26

export namespace StringConverter26 {

template <typename T>
struct Parsed {
  T value;
  std::unique_ptr<ParseNode> tree;
};

struct ParseError {
  std::string message;
  std::size_t offset = 0;
  std::unique_ptr<ParseNode> tree;
};

}  // namespace StringConverter26

// Not exported: invisible to importers.
namespace StringConverter26::Private {

using namespace Concepts;

inline constexpr std::string_view whitespace = " \t\r\n\f\v";

template <typename T>
consteval std::size_t memberCount() {
  if constexpr (PlainStruct<T>)
    return dataMembers<T>.size();
  else if constexpr (requires { std::tuple_size<T>::value; })
    return std::tuple_size_v<T>;
  else
    return 0;
}

// What the children of a T are called. Empty for vectors, whose children are
// numbered.
template <typename T>
consteval auto makeChildNames() {
  if constexpr (Variant<T>)
    return []<std::size_t... I>(std::index_sequence<I...>) {
      return std::array{typeName<std::variant_alternative_t<I, T>>...};
    }(std::make_index_sequence<std::variant_size_v<T>>{});
  else if constexpr (Optional<T>)
    return std::array<std::string_view, 1>{""};
  else if constexpr (Pair<T>)
    return std::array<std::string_view, 2>{"first", "second"};
  else if constexpr (Array<T>)
    return std::array<std::string_view, 0>{};
  else
    return []<std::size_t... I>(std::index_sequence<I...>) {
      if constexpr (PlainStruct<T>)
        return std::array<std::string_view, sizeof...(I)>{
            std::meta::identifier_of(dataMembers<T>[I])...};
      else
        return std::array<std::string_view, sizeof...(I)>{
            std::define_static_string(decimal(I))...};
    }(std::make_index_sequence<Container<T> ? memberCount<T>() : 0>{});
}

template <typename T>
inline constexpr auto childNames = makeChildNames<T>();

// Builds the parse tree as the grammar runs. It is the grammar's Boost.Parser
// "globals".
class Tree {
 public:
  Tree(std::string_view input, std::size_t maxDepth)
      : m_input(input), m_maxDepth(maxDepth) {}

  // False once the input has nested too deeply. It stays false, so that
  // backtracking does not retry every other alternative on the way out.
  bool admits(std::size_t at) {
    if (!m_tooDeepAt && m_depth == m_maxDepth) m_tooDeepAt = at;
    return !m_tooDeepAt;
  }

  std::optional<std::size_t> tooDeepAt() const { return m_tooDeepAt; }

  // A CustomConverter's explanation of why it refused the text at this
  // position.
  struct Rejection {
    std::size_t at;
    std::string_view typeName;
    std::string reason;
  };

  // Only the furthest one is kept, the first of equals. It is held here rather
  // than in the node, because close() erases a failed element from a list that
  // is otherwise valid.
  void reject(std::size_t at, std::string reason) {
    if (!m_rejection || at > m_rejection->at)
      m_rejection = Rejection{at, m_current->m_typeName, std::move(reason)};
  }

  const std::optional<Rejection>& rejection() const { return m_rejection; }

  template <typename T>
  void open(std::size_t at) {
    at = std::min(m_input.find_first_not_of(whitespace, at), m_input.size());

    std::string name;
    if (m_current) {
      // Children are attempted in order, so their count gives the field,
      // element or alternative.
      const auto index = m_current->m_children.size();
      const auto names = m_current->m_childNames;
      name = names.empty() ? std::to_string(index) : std::string(names[index]);
    }

    auto node = std::make_unique<ParseNode>(ParseNode::Key{}, std::move(name),
                                            typeName<T>, typeid(T));
    node->m_isEnum = std::is_enum_v<T>;
    node->m_isContainer = Container<T>;
    node->m_begin = at;
    node->m_reach = at;
    node->m_childNames = childNames<T>;

    ++m_depth;
    ParseNode& opened = *node;
    if (m_current) {
      opened.m_parent = m_current;
      m_current->m_children.push_back(std::move(node));
    } else
      m_root = std::move(node);
    m_current = opened;
  }

  std::size_t childCount() const { return m_current->m_children.size(); }

  // A token has been matched up to here.
  void mark(std::size_t at) {
    m_current->m_reach = std::max(m_current->m_reach, at);
  }

  void close(bool valid, std::size_t at) {
    ParseNode& node = *m_current;
    node.m_valid = valid;
    node.m_text = m_input.substr(node.m_begin);

    if (valid) {
      mark(at);
      const auto text = m_input.substr(node.m_begin, at - node.m_begin);
      const auto last = text.find_last_not_of(whitespace);
      node.m_text =
          text.substr(0, last == std::string_view::npos ? 0 : last + 1);
      // Failed attempts (earlier variant alternatives) are not part of the
      // result.
      std::erase_if(node.m_children, [](const auto& c) { return !c->m_valid; });
    }

    --m_depth;
    m_current = node.m_parent;
    if (m_current) mark(node.m_reach);
  }

  // For a root whose value matched but left input over.
  void invalidateRoot() {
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

// ---- Lexing: each function advances `at` only on success ----

inline bool isSpace(char c) { return whitespace.contains(c); }

inline std::size_t skipSpaces(std::string_view in, std::size_t at) {
  while (at < in.size() && isSpace(in[at])) ++at;
  return at;
}

inline bool isWordChar(char c) {
  return !isSpace(c) && !std::string_view(",;{}()\"").contains(c);
}

// A punctuation character and the space around it.
inline bool punct(Tree& tree, std::string_view in, std::size_t& at, char c) {
  const auto found = skipSpaces(in, at);
  if (found == in.size() || in[found] != c) return false;
  at = skipSpaces(in, found + 1);
  tree.mark(at);
  return true;
}

inline bool word(std::string_view in, std::size_t& at) {
  auto end = at;
  while (end < in.size() && isWordChar(in[end])) ++end;
  return std::exchange(at, end) != end;
}

// "..." with \\ and \" escapes. Appends the content to out, if given.
inline bool quoted(std::string_view in, std::size_t& at,
                   std::string* out = nullptr) {
  if (at >= in.size() || in[at] != '"') return false;
  for (auto i = at + 1; i < in.size(); ++i) {
    if (in[i] == '"') {
      at = i + 1;
      return true;
    }
    if (in[i] == '\\' && i + 1 < in.size() &&
        (in[i + 1] == '\\' || in[i + 1] == '"'))
      ++i;
    if (out) *out += in[i];
  }
  return false;
}

// Balanced parentheses, for custom notations. Counts rather than recurses.
inline bool group(std::string_view in, std::size_t& at) {
  if (at >= in.size() || in[at] != '(') return false;
  std::size_t depth = 0;
  for (auto i = at; i < in.size();) {
    if (in[i] == '"') {
      if (!quoted(in, i)) return false;
      continue;
    }
    if (in[i] == '(')
      ++depth;
    else if (in[i] == ')' && --depth == 0) {
      at = i + 1;
      return true;
    }
    ++i;
  }
  return false;
}

// ---- Leaves ----

template <typename T>
bool number(std::string_view text, std::size_t& consumed, T& value) {
  const auto [last, ec] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  consumed = static_cast<std::size_t>(last - text.data());
  return ec == std::errc{};
}

// Reads one scalar starting at `at`, which is not whitespace.
template <typename T>
bool scalar(Tree& tree, std::string_view in, std::size_t& at, T& value) {
  const auto begin = at;
  if constexpr (Customised<T>) {
    static_assert(
        requires(std::string_view s, const T& v) {
          {
            CustomConverter<T>::fromString(s)
          } -> std::same_as<std::expected<T, std::string>>;
          {
            CustomConverter<T>::toString(v)
          } -> std::convertible_to<std::string>;
        }, std::string("Wrong CustomConverter signature for ") +
               std::string(typeName<T>));

    if (!word(in, at)) return false;
    if (auto end = skipSpaces(in, at); group(in, end)) at = end;
    auto converted =
        CustomConverter<T>::fromString(in.substr(begin, at - begin));
    if (!converted) {
      tree.reject(begin, std::move(converted.error()));
      return false;
    }
    value = std::move(*converted);
    return true;
  } else if constexpr (std::same_as<T, std::string>)
    return quoted(in, at, &value);
  else if constexpr (std::same_as<T, char>) {
    if (at + 2 < in.size() && in[at] == '\'' && in[at + 2] == '\'') {
      value = in[at + 1];
      at += 3;
      return true;
    }
    if (at >= in.size() || isSpace(in[at]) ||
        std::string_view(",;{}").contains(in[at]))
      return false;
    value = in[at++];
    return true;
  } else if constexpr (std::signed_integral<T> || std::unsigned_integral<T>) {
    if constexpr (std::same_as<T, bool>) {
      if (!word(in, at)) return false;
      const auto text = in.substr(begin, at - begin);
      value = text == "true" || text == "1";
      return value || text == "false" || text == "0";
    } else {
      // from_chars does not accept a leading '+', which C++ does.
      if constexpr (std::signed_integral<T>)
        if (in.substr(at).starts_with('+') && !in.substr(at).starts_with("+-"))
          ++at;
      std::size_t consumed = 0;
      if (!number(in.substr(at), consumed, value)) return false;
      at += consumed;
      return true;
    }
  } else if constexpr (std::is_enum_v<T>) {
    if (!word(in, at)) return false;
    const auto text = in.substr(begin, at - begin);
    template for (constexpr std::meta::info e :
                  enumerators<T>) if (text == std::meta::identifier_of(e)) {
      value = [:e:];
      return true;
    }
    return false;
  } else if constexpr (std::floating_point<T>) {
    if (!word(in, at)) return false;
    auto text = in.substr(begin, at - begin);
    if (text.starts_with('+') && !text.starts_with("+-")) text.remove_prefix(1);
    std::size_t consumed = 0;
    return number(text, consumed, value) && consumed == text.size();
  } else if constexpr (Span<T>)
    static_assert(false,
                  "std::span does not own its elements: read into your own "
                  "storage with fromString(text, span)");
  else
    static_assert(
        false,
        std::string("Unsupported type, specialise CustomConverter for ") +
            std::string(typeName<T>));
}

// ---- Composites ----

template <std::size_t I, typename T>
auto& member(T& object) {
  if constexpr (PlainStruct<T>)
    return object.[:dataMembers<T>[I]:];
  else {
    auto& [... elements] = object;
    return elements...[I];
  }
}

// Parses a T at `at` into value, under its own parse tree node. Top: the
// outermost value, which is written without braces.
template <typename T, char Separator, bool Top = false>
bool read(Tree& tree, std::string_view in, std::size_t& at, T& value);

// element , element , ...   [First, Last) of the members, all or nothing.
template <typename T, char Separator>
bool fields(Tree& tree, std::string_view in, std::size_t& at, T& value) {
  static_assert(memberCount<T>() > 0,
                "Empty structs and tuples are not supported");
  if constexpr (PlainStruct<T>)
    static_assert(
        std::meta::bases_of(^^T, std::meta::access_context::unchecked())
            .empty(),
        "Aggregates with base classes are not supported");

  return [&]<std::size_t... I>(std::index_sequence<I...>) {
    return ([&] {
      if (I != 0 && !punct(tree, in, at, Separator)) return false;
      std::remove_cvref_t<decltype(member<I>(value))> parsed{};
      if (!read<decltype(parsed), Separator>(tree, in, at, parsed))
        return false;
      member<I>(value) = std::move(parsed);
      return true;
    }() && ...);
  }(std::make_index_sequence<memberCount<T>()>{});
}

// alternative | alternative | ...   The first to match wins.
template <typename T, char Separator>
bool alternatives(Tree& tree, std::string_view in, std::size_t& at, T& value) {
  return [&]<std::size_t... I>(std::index_sequence<I...>) {
    return ([&] {
      std::variant_alternative_t<I, T> parsed{};
      auto end = at;
      if (!read<decltype(parsed), Separator>(tree, in, end, parsed))
        return false;
      value.template emplace<I>(std::move(parsed));
      at = end;
      return true;
    }() || ...);
  }(std::make_index_sequence<std::variant_size_v<T>>{});
}

template <typename T, char Separator>
bool elements(Tree& tree, std::string_view in, std::size_t& at, T& value) {
  for (auto end = at;;) {
    typename T::value_type parsed{};
    if (!read<typename T::value_type, Separator>(tree, in, end, parsed)) break;
    value.push_back(std::move(parsed));
    at = end;
    if (!punct(tree, in, end, Separator)) break;
  }
  return !value.empty();
}

// Exactly N elements.
template <typename T, char Separator>
bool arrayElements(Tree& tree, std::string_view in, std::size_t& at, T& value) {
  static_assert(std::tuple_size_v<T> > 0, "Empty arrays are not supported");
  for (std::size_t i = 0; i < std::tuple_size_v<T>; ++i) {
    if (i != 0 && !punct(tree, in, at, Separator)) return false;
    typename T::value_type parsed{};
    if (!read<typename T::value_type, Separator>(tree, in, at, parsed))
      return false;
    value[i] = std::move(parsed);
  }
  return true;
}

// Where an empty list or optional would be.
template <bool Top>
bool atClose(std::string_view in, std::size_t at) {
  at = skipSpaces(in, at);
  return Top ? at == in.size() : at < in.size() && in[at] == '}';
}

// '{' inner '}', except at the top level.
template <bool Top, typename Inner>
bool braced(Tree& tree, std::string_view in, std::size_t& at, Inner inner) {
  if constexpr (Top)
    return inner();
  else
    return punct(tree, in, at, '{') && inner() && punct(tree, in, at, '}');
}

template <typename T, char Separator, bool Top>
bool grammar(Tree& tree, std::string_view in, std::size_t& at, T& value) {
  if constexpr (!Container<T>) {
    at = skipSpaces(in, at);
    if (!scalar(tree, in, at, value)) return false;
    // A scalar must be followed by a separator, so that e.g. int does not
    // accept the "1" of "1.5".
    if (at < in.size() && !isSpace(in[at]) && in[at] != '}' &&
        in[at] != Separator)
      return false;
    at = skipSpaces(in, at);
    tree.mark(at);
    return true;
  } else if constexpr (Variant<T>)
    return alternatives<T, Separator>(tree, in, at, value);
  else if constexpr (Vector<T>)
    return braced<Top>(tree, in, at, [&] {
      return atClose<Top>(in, at) ||
             elements<T, Separator>(tree, in, at, value);
    });
  else if constexpr (Array<T>)
    return braced<Top>(tree, in, at, [&] {
      return arrayElements<T, Separator>(tree, in, at, value);
    });
  else if constexpr (Optional<T>)
    return braced<Top>(tree, in, at, [&] {
      if (atClose<Top>(in, at)) return true;
      typename T::value_type parsed{};
      if (!read<typename T::value_type, Separator>(tree, in, at, parsed))
        return false;
      value.emplace(std::move(parsed));
      return true;
    });
  else
    return braced<Top>(tree, in, at, [&] {
      return fields<T, Separator>(tree, in, at, value);
    });
}

template <typename T, char Separator, bool Top>
bool read(Tree& tree, std::string_view in, std::size_t& at, T& value) {
  // std::indirect<V> reads exactly as V does, and has no node of its own.
  if constexpr (Indirect<T>) {
    typename T::value_type parsed{};
    if (!read<typename T::value_type, Separator, Top>(tree, in, at, parsed))
      return false;
    *value = std::move(parsed);
    return true;
  } else {
    if (!tree.admits(at)) return false;
    tree.open<T>(at);
    auto end = at;
    const bool success = grammar<T, Separator, Top>(tree, in, end, value);
    tree.close(success, end);
    if (success) at = end;
    return success;
  }
}

}  // namespace StringConverter26::Private

export namespace StringConverter26 {

// The parser recurses once per level of nesting. The limit keeps hostile input
// to a recursive type from overflowing the stack; lower it for threads with
// small stacks.
inline constexpr std::size_t defaultMaxDepth = 256;

// Separator is ',' as in a C++ braced initialiser; ';' is the other choice.
template <typename T, char Separator = ',',
          std::size_t MaxDepth = defaultMaxDepth>
std::expected<Parsed<T>, ParseError> parse(std::string_view input) {
  static_assert(Separator == ',' || Separator == ';',
                "The separator must be ',' or ';'");
  static_assert(MaxDepth > 0, "The value itself is one level");

  if (input.empty()) input = "";

  Private::Tree tree(input, MaxDepth);
  T value{};
  std::size_t at = 0;
  if (Private::read<T, Separator, true>(tree, input, at, value) &&
      Private::skipSpaces(input, at) == input.size())
    return Parsed<T>{std::move(value), tree.release()};

  tree.invalidateRoot();
  auto root = tree.release();

  if (const auto at = tree.tooDeepAt())
    return std::unexpected(ParseError{
        std::format("Input nested deeper than {} levels at offset {}", MaxDepth,
                    *at),
        *at, std::move(root)});

  const ParseNode& failed = *root->errorNode();
  const auto offset = failed.reach();
  const auto found = input.substr(std::min(offset, input.size()), 24);
  auto message = std::format(
      "Error parsing {} at offset {} ({})", failed.typeName(), offset,
      found.empty() ? std::string("end of input") : std::format("'{}'", found));
  for (ParseNode::Ref n = failed; n->parent(); n = n->parent())
    message += std::format("\n  in {} of {}", n->componentName(),
                           n->parent()->typeName());

  // A rejection short of the failure was backtracked over and is not the cause.
  if (const auto& rejection = tree.rejection();
      rejection && rejection->at >= offset)
    message += std::format("\n  {} rejected it: {}", rejection->typeName,
                           rejection->reason);

  return std::unexpected(
      ParseError{std::move(message), offset, std::move(root)});
}

}  // namespace StringConverter26

export namespace StringConverter26 {}  // namespace StringConverter26

// Not exported: invisible to importers.
namespace StringConverter26::Private {

template <typename E>
std::optional<std::string_view> enumName(E value) {
  template for (constexpr std::meta::info e : enumerators<
                    E>) if (value == [:e:]) return std::meta::identifier_of(e);
  return std::nullopt;
}

template <typename T>
void write(std::string& out, const T& value, bool top, char separator) {
  if constexpr (Customised<T>)
    out += CustomConverter<T>::toString(value);
  else if constexpr (std::same_as<T, std::string>) {
    out += '"';
    for (char c : value) {
      if (c == '"' || c == '\\') out += '\\';
      out += c;
    }
    out += '"';
  } else if constexpr (std::same_as<T, bool>)
    out += value ? "true" : "false";
  else if constexpr (std::same_as<T, char>) {
    if (std::string_view(" \t\r\n\f\v,;{}'").contains(value))
      out += std::format("'{}'", value);
    else
      out += value;
  } else if constexpr (std::is_enum_v<T>) {
    const auto name = enumName(value);
    // A value with no enumerator is written as its number, which fromString
    // rejects.
    if (name)
      out += *name;
    else
      out += std::format("{}", +std::to_underlying(value));
  } else if constexpr (std::is_arithmetic_v<T>)
    out += std::format("{}", value);
  else if constexpr (Indirect<T>)
    write(out, *value, top, separator);
  else if constexpr (Variant<T>) {
    // Alternatives are never "top level": containers keep their braces.
    std::visit([&](const auto& v) { write(out, v, false, separator); }, value);
  } else {
    static_assert(
        Container<T> || Span<T>,
        std::string("Unsupported type, specialise CustomConverter for ") +
            std::string(typeName<T>));

    bool first = true;
    auto element = [&](const auto& e) {
      if (!std::exchange(first, false)) {
        out += separator;
        out += ' ';
      }
      write(out, e, false, separator);
    };

    if (!top) out += '{';

    if constexpr (Vector<T> || Span<T>)
      for (const auto& e : value)
        element(static_cast<const T::value_type&>(
            e));  // the cast handles vector<bool>
    else if constexpr (Optional<T>) {
      if (value) element(*value);
    } else {
      const auto& [... elements] = value;
      (element(elements), ...);
    }

    if (!top) out += '}';
  }
}

}  // namespace StringConverter26::Private

export namespace StringConverter26 {

template <char Separator = ',', typename T>
std::string toString(const T& value) {
  static_assert(Separator == ',' || Separator == ';',
                "The separator must be ',' or ';'");

  std::string out;
  Private::write(out, value, true, Separator);
  return out;
}

template <typename T, char Separator = ',',
          std::size_t MaxDepth = defaultMaxDepth>
std::expected<T, std::string> fromString(std::string_view input) {
  return parse<T, Separator, MaxDepth>(input)
      .transform([](Parsed<T>&& parsed) { return std::move(parsed.value); })
      .transform_error(
          [](ParseError&& error) { return std::move(error.message); });
}

// Reads a list into storage you own. A fixed extent needs exactly that many
// elements; a dynamic one takes up to out.size(). Returns the part that was
// filled. On failure, out is left untouched.
template <char Separator = ',', std::size_t MaxDepth = defaultMaxDepth,
          typename T, std::size_t Extent>
  requires(!std::is_const_v<T>)
std::expected<std::span<T>, std::string> fromString(std::string_view input,
                                                    std::span<T, Extent> out) {
  auto parsed =
      fromString<std::vector<std::remove_cv_t<T>>, Separator, MaxDepth>(input);
  if (!parsed) return std::unexpected(std::move(parsed.error()));

  const auto count = parsed->size();
  if (count > out.size() ||
      (Extent != std::dynamic_extent && count != out.size()))
    return std::unexpected(std::format(
        "Expected {}{} elements, got {}",
        Extent == std::dynamic_extent ? "at most " : "", out.size(), count));

  std::ranges::move(*parsed, out.begin());
  return std::span<T>(out.first(count));
}

}  // namespace StringConverter26
