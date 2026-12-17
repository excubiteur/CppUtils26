#include <MetaUtils26/Property.h>

using namespace MetaUtils26;

struct Person {
  [[= GetterSetter<"Age">]] int age;

  [[= GetterSetter<"Score">]] int score;

  int height;

  [[= GetterSetter<"Weight">]] float weight;
};

using Result = decltype(ExtractPointersToAnnotatedDataMembers<Person>());

static_assert(Result::size == 3);

static_assert(requires { typename Result::GetItem<0>; });

static_assert(requires { Result::GetItem<0>::annotation; });

static_assert(requires {
  typename decltype(Result::GetItem<0>::annotation)::type;
});

static_assert(requires {
  decltype(Result::GetItem<0>::annotation)::type::Name;
});

static_assert(PropertyName<Result, 0> == "Age");

static_assert(std::same_as<PropertyDataType<Result, 0>, int>);

int main() {}