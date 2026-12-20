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

using Result = ExtractPointersToAnnotatedDataMembers<Person>;

static_assert(Result::size == 3);

// clang-format off
static constexpr auto names = Result
  ::TransformToCallableReturnType<[]<typename T>(T) { return  MetaUtils26::MetaString<decltype(T::annotation)::type::Name>{}; }>
  ::CopyParamsTo<GetValuesFromTypes>
  ::cast<std::string_view>;
// clang-format on

static_assert(names[0] == "Age");
static_assert(names[1] == "Score");
static_assert(names[2] == "Weight");

// clang-format off
static constexpr auto gettable = Result
  ::TransformToCallableReturnType<[]<typename T>(T) { return MetaUtils26::MetaValue<decltype(T::annotation)::gettable>{}; }>
  ::CopyParamsTo<GetValuesFromTypes>
  ::cast<bool>;
// clang-format on

static_assert(gettable[0]);
static_assert(gettable[1]);
static_assert(!gettable[2]);

// clang-format off
static constexpr auto settable = Result
  ::TransformToCallableReturnType<[]<typename T>(T) { return  MetaUtils26::MetaValue<decltype(T::annotation)::settable>{}; }>
  ::CopyParamsTo<GetValuesFromTypes>
  ::cast<bool>;
// clang-format on

static_assert(settable[0]);
static_assert(!settable[1]);
static_assert(settable[2]);

int main() {
  Person p;

  p.age = 10;

  assert(GetPropValue<Result>(&p, 0) == 10);

  SetPropValue<Result>(&p, 0, 15);
  assert(p.age == 15);
}