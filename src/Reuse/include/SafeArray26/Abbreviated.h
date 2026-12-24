#pragma once

#include "Initialize.h"
#include "SafeArray26/LinearVar.h"

namespace SafeArray26 {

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