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

export module SafeArray26:Abbreviated;

import :Initialize;
import :LinearVar;

export namespace SafeArray26 {

namespace Abbreviated {

template <MetaUtils26::FixedString UniqueName>
using Set = AbstractIndexBaseSet<UniqueName>;

template <MetaUtils26::FixedString UniqueName, typename T,
          typename... AbstractIndexSets>
using Param = AbstractSafeArray<UniqueName, T, AbstractIndexSets...>;

template <typename Model, MetaUtils26::FixedString UniqueName,
          typename CoefficientType, typename... IndexSets>
using Var = IndexedLinearVar<Model, UniqueName, CoefficientType, IndexSets...>;

template <MetaUtils26::FixedString UniqueName>
using Model = LinearModel<UniqueName>;

}  // namespace Abbreviated

}  // namespace SafeArray26
