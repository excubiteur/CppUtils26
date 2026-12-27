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

#include "Traits.h"

#include <memory>
#include <span>
#include <typeindex>

namespace StringConverter26
{

namespace Private
{
class Tree;
}

// One node per value the parser attempted. The text views point into the parsed input,
// so the input must outlive the tree.
class ParseNode
{
	struct Key
	{
	};

public:
	using Ref = std::optional<const ParseNode&>;

	ParseNode(Key, std::string componentName, std::string_view typeName, std::type_index type) :
		m_componentName(std::move(componentName)),
		m_typeName(typeName),
		m_type(type)
	{
	}

	ParseNode(const ParseNode&) = delete;
	ParseNode& operator=(const ParseNode&) = delete;

	// Field name, "first"/"second", index, or variant alternative type. Empty for the root.
	std::string_view componentName() const { return m_componentName; }
	std::string_view typeName() const { return m_typeName; }

	template <typename T>
	bool typeIs() const
	{
		return m_type == std::type_index(typeid(T));
	}

	bool isBool() const { return typeIs<bool>(); }
	bool isEnum() const { return m_isEnum; }
	bool isGeneralizedContainer() const { return m_isContainer; }
	bool isValid() const { return m_valid; }

	// Valid node: exactly its text. Failed node: everything from where it started.
	std::string_view parsedText() const { return m_text; }

	// Position of parsedText() in the input.
	std::size_t begin() const { return m_begin; }

	// Position of the furthest token matched inside this node.
	std::size_t reach() const { return m_reach; }

	Ref parent() const
	{
		return m_parent.transform([](ParseNode& p) -> const ParseNode& { return p; });
	}

	auto children() const
	{
		return m_children | std::views::transform([](const auto& p) -> const ParseNode& { return *p; });
	}

	// The deepest failed node, following the branch that consumed the most input. If several
	// variant alternatives got equally far, that is the variant itself: none is a better guess.
	Ref errorNode() const
	{
		if (m_valid)
			return std::nullopt;

		Ref best;
		bool tied = false;
		for (const ParseNode& child : children())
		{
			if (child.m_valid)
				continue;
			if (! best || child.m_reach > best->m_reach)
			{
				best = child;
				tied = false;
			}
			else if (child.m_reach == best->m_reach)
				tied = true;
		}

		if (best && ! tied)
			return best->errorNode();
		return *this;
	}

	// The leaf whose text covers this position of the input.
	Ref leafAt(std::size_t position) const
	{
		if (position < m_begin || position >= m_begin + m_text.size())
			return std::nullopt;

		if (m_children.empty())
			return *this;

		for (const ParseNode& child : children())
			if (const Ref leaf = child.leafAt(position))
				return leaf;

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

} // namespace StringConverter26
