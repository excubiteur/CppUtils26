#include <vector>

struct Set {};

struct Index {
  Set* set;
};

struct Param {
  std::vector<Set*> indexes;
};

struct Var {
  std::vector<Set*> indexes;
};

struct AritmeticExpression {};

struct ParamValue : AritmeticExpression {
  std::vector<Index*> indexes;
};

struct Constant : AritmeticExpression {};

struct DecisionVariableInstance : AritmeticExpression {
  std::vector<Index*> indexes;
};

struct Times : AritmeticExpression {
  AritmeticExpression* left;
  AritmeticExpression* right;
};

struct Plus : AritmeticExpression {
  AritmeticExpression* left;
  AritmeticExpression* right;
};

struct QuantificationScope {
  QuantificationScope* parent;
  std::vector<Index*> indexes;
};

struct Sum : QuantificationScope, AritmeticExpression {};

template <typename... Indexes>
struct IndexedExpression {};

// use deduction guides extract lambda
template <typename... Indexes>
constexpr auto Sum(auto&& lamda)
  requires requires(Indexes... i) { lambda(i...); }
{
  return lambda(declval)
}

template <typename... Indexes>
auto SubjectTo(auto&& lamda);  // SubjectTo().Filter().Constraint([]( ) Su  )

template <typename... Indexes>

Summand{COeffient, variable};