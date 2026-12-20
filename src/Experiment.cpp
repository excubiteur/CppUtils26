// Testing property setter/getter for gstreamer plugins (other project in this
// repo)

#include <MetaUtils26/Property.h>

#include <cassert>

using namespace MetaUtils26;

struct Person {
  [[= GetterSetter<"Age">]] int age;

  [[= Getter<"Score">]] int score;

  int height;

  [[= Setter<"Weight">]] float weight;
};

using Result = decltype(ExtractPointersToAnnotatedDataMembers<Person>());

static_assert(Result::size == 3);

// clang-format off
static constexpr auto names = Result
  ::Transform<PropertyName>
  ::CopyParamsTo<MetaUtils26::GetValuesFromTypes>
  ::cast<std::string_view>;
// clang-format on

static_assert(names[0] == "Age");
static_assert(names[1] == "Score");
static_assert(names[2] == "Weight");

// clang-format off
static constexpr auto gettable = Result
  ::Transform<AnnotatesGettable>
  ::CopyParamsTo<MetaUtils26::GetValuesFromTypes>
  ::cast<bool>;
// clang-format on

static_assert(gettable[0]);
static_assert(gettable[1]);
static_assert(!gettable[2]);

// clang-format off
static constexpr auto settable = Result
  ::Transform<AnnotatesSettable>
  ::CopyParamsTo<MetaUtils26::GetValuesFromTypes>
  ::cast<bool>;
// clang-format on

static_assert(settable[0]);
static_assert(!settable[1]);
static_assert(settable[2]);

auto GetValue(const Person* p, size_t i) {
  return Result::WithRuntimeIndex(i, [&]<typename PropTypeInfo>(PropTypeInfo) {
    return GetPropValue<PropTypeInfo>(p);
  });
}

template <typename T>
void SetValue(const Person* p, size_t i, T&& val) {
  Result::WithRuntimeIndex(i, [&]<typename PropTypeInfo>(PropTypeInfo) {
    SetPropValue<PropTypeInfo>(p, std::forward<T>(val));
  });
}

int main() {
  Person p;

  p.age = 10;

  assert(GetValue(&p, 0) == 10);

  MetaUtils26::SetPropValue<Result::GetItem<0>>(&p, 15);
  assert(p.age == 15);
}