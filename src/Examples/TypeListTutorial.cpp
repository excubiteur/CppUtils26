// MetaUtils26::TypeList: a tutorial
//
// PART 1 is the tutorial and needs only <MetaUtils26/TypeList.h>.
// PART 2 is one application of TypeList. It uses <MetaUtils26/Property.h>,
// a separate feature built on top of TypeList that TypeList does not depend on.
//
// A TypeList is a compile-time list of types. It wraps boost::mp11 so that a
// pipeline reads left to right:
//
//     mp_transform<F, mp_filter<P, L>>        // mp11: inside out
//     L::Filter<P>::Transform<F>              // TypeList: in order
//
// It also lets an inline lambda stand in for a metafunction, so the logic sits
// where it is used instead of in a named helper template at namespace scope:
//
//     template <typename T> using Pointer = T*;      // declared elsewhere
//     L::Transform<Pointer>
//
//     L::TransformToCallableReturnType<[]<typename T>(T) -> T* { return {}; }>
//
// Only the lambda's RETURN TYPE is used. Its body never runs.
//
// Operations on types are member aliases. Operations that run code are static
// member functions. Nearly everything below is checked by static_assert.
//
// Contents
//   PART 1: TypeList
//    1. Construction            6. Folding values out
//    2. Queries and access      7. Runtime iteration
//    3. Predicates              8. Runtime indexing
//    4. Filtering               9. Use in templates
//    5. Transforming
//   PART 2: application
//   10. Querying annotated members with Property.h

#include <MetaUtils26/TypeList.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <meta>
#include <print>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

using namespace MetaUtils26;
using std::same_as;

// ===========================================================================
// PART 1: TypeList
// ===========================================================================

// ---------------------------------------------------------------------------
// 1. Construction
// ---------------------------------------------------------------------------

using Numbers = TypeList<char, int, long, float, double>;

// The underlying mp11 list, for when you need an mp11 algorithm directly
static_assert(same_as<Numbers::type, boost::mp11::mp_list<char, int, long,
                                                          float, double>>);

// AsTypeList converts any template of types (tuple, variant, mp_list ...)
static_assert(same_as<AsTypeList<std::tuple<int, char>>, TypeList<int, char>>);

// CopyParamsTo goes the other way
static_assert(same_as<TypeList<int, char>::CopyParamsTo<std::variant>,
                      std::variant<int, char>>);

// Append takes a list (any template of types), not individual types
static_assert(same_as<TypeList<int>::Append<TypeList<char, long>>,
                      TypeList<int, char, long>>);
static_assert(same_as<TypeList<int>::Append<std::tuple<char>>,
                      TypeList<int, char>>);

// Unique keeps the first occurrence of each type
static_assert(same_as<TypeList<int, char, int, char>::Unique,
                      TypeList<int, char>>);

// ---------------------------------------------------------------------------
// 2. Queries and access
// ---------------------------------------------------------------------------

// Lower case is a value, upper case is the corresponding mp11 type
static_assert(Numbers::size == 5);
static_assert(!Numbers::empty);
static_assert(same_as<Numbers::Size, boost::mp11::mp_size_t<5>>);
static_assert(same_as<Numbers::Empty, boost::mp11::mp_false>);

static_assert(same_as<Numbers::First, char>);
static_assert(same_as<Numbers::Last, double>);
static_assert(same_as<Numbers::GetItem<2>, long>);  // zero based

// An empty list is valid: First and Last are not members 
static_assert(TypeList<>::empty && TypeList<>::size == 0);
template<typename T>
concept HasFirst = requires { typename T::First; };
static_assert(!HasFirst<TypeList<>>);
static_assert(HasFirst<TypeList<int>>); 
template<typename T>
concept HasLast = requires { typename T::Last; };
static_assert(!HasLast<TypeList<>>);
static_assert(HasLast<TypeList<int>>); 

// ---------------------------------------------------------------------------
// 3. Predicates
// ---------------------------------------------------------------------------

// An existing trait can be passed by name
static_assert(Numbers::AllOf<std::is_arithmetic>::value);
static_assert(Numbers::AnyOf<std::is_floating_point>::value);

// Anything else is written inline. Return a type with ::value; MetaBool
// turns any constant expression into one. (A plain bool does not work.)
static_assert(Numbers::AnyOfUsingPredicateReturningMetaBool<
              []<typename T>(T) {
                return MetaBool<(sizeof(T) <= 2)>{};
              }>::value);

static_assert(Numbers::AllOfUsingPredicateReturningMetaBool<
              []<typename T>(T) {
                return MetaBool<std::is_signed_v<T> ||
                                          std::is_floating_point_v<T>>{};
              }>::value);

// On an empty list, "all" is true and "any" is false
static_assert(TypeList<>::AllOf<std::is_integral>::value);
static_assert(!TypeList<>::AnyOf<std::is_integral>::value);

// The argument is passed by value, so T is deduced after decay: for the element
// `const int`, T is int. Pass a trait when qualifiers matter. Elements that
// cannot be passed by value (void, abstract classes) do not work with lambdas.
static_assert(!TypeList<const int>::AnyOfUsingPredicateReturningMetaBool<
              []<typename T>(T) {
                return MetaBool<std::is_const_v<T>>{};
              }>::value);
static_assert(TypeList<const int>::AnyOf<std::is_const>::value);

// ---------------------------------------------------------------------------
// 4. Filtering
// ---------------------------------------------------------------------------

static_assert(same_as<Numbers::Filter<std::is_floating_point>,
                      TypeList<float, double>>);

static_assert(same_as<Numbers::FilterWithCallableReturningMetaBool<
                          []<typename T>(T) {
                            return MetaBool<(sizeof(T) == 4)>{};
                          }>,
                      TypeList<int, float>>);

// ---------------------------------------------------------------------------
// 5. Transforming
// ---------------------------------------------------------------------------

// A unary alias or trait by name. The result is the specialisation itself, so
// pass the _t alias to get a trait's ::type.
static_assert(same_as<TypeList<int, char>::Transform<std::add_pointer_t>,
                      TypeList<int*, char*>>);

// Inline: a trailing return type states the mapping directly
static_assert(same_as<TypeList<int, char>::TransformToCallableReturnType<
                          []<typename T>(T) -> const T* { return {}; }>,
                      TypeList<const int*, const char*>>);

// If the result type has no default value, no return statement is needed
static_assert(same_as<TypeList<int>::TransformToCallableReturnType<
                          []<typename T>(T) -> std::reference_wrapper<T> {
                            std::unreachable();
                          }>,
                      TypeList<std::reference_wrapper<int>>>);

// Branching needs no partial specialisations, only if constexpr
static_assert(same_as<TypeList<char, float>::TransformToCallableReturnType<
                          []<typename T>(T) {
                            if constexpr (std::is_integral_v<T>)
                              return 0LL;
                            else
                              return 0.0L;
                          }>,
                      TypeList<long long, long double>>);

// Join splices in elements that are themselves TypeLists. One level only, and
// other list templates are left alone.
using Nested = TypeList<int, TypeList<char, TypeList<long>>, std::tuple<float>>;
static_assert(same_as<Nested::Join, TypeList<int, char, TypeList<long>,
                                             std::tuple<float>>>);

// TransformMany = Transform then Join: each element maps to zero or more.
// Returning TypeList<> drops the element, so this filters and maps in one step.
// The naming was borrowed from .NET (Select/SelectMany).
// Functional programmers will recognize this as monadic bind (transform being fmap)
static_assert(same_as<TypeList<int, float, char>::
                          TransformManyToCallableReturnType<
                              []<typename T>(T) {
                                if constexpr (std::is_integral_v<T>)
                                  return TypeList<T, T*>{};
                                else
                                  return TypeList<>{};
                              }>,
                      TypeList<int, int*, char, char*>>);

// The by-name version takes a unary template returning a TypeList
template <typename T>
using WithPointer = TypeList<T, T*>;

static_assert(same_as<TypeList<int>::TransformMany<WithPointer>,
                      TypeList<int, int*>>);

// Operations chain
static_assert(same_as<Numbers::Filter<std::is_integral>
                          ::Transform<std::make_unsigned_t>
                          ::Append<TypeList<bool>>,
                      TypeList<unsigned char, unsigned, unsigned long, bool>>);

// ---------------------------------------------------------------------------
// 6. Folding values out
// ---------------------------------------------------------------------------

// mp11 lists hold types, not values, so values are wrapped in types:
//     MetaValue<42>::value      is 42
//     MetaString<"abc">::value  is std::string_view "abc"
static_assert(MetaValue<42>::value == 42);
static_assert(MetaString<"abc">::value == "abc");

// GetValuesFromTypes<Ts...>::cast<T> is a constexpr array of each Ts::value
// converted to T. It pairs with CopyParamsTo to turn a list into an array.
static constexpr auto& sizes =
    TypeList<char, std::int32_t, std::int64_t>
        ::TransformToCallableReturnType<[]<typename T>(T) {
          return MetaValue<sizeof(T)>{};
        }>
        ::CopyParamsTo<GetValuesFromTypes>
        ::cast<std::size_t>;  // const std::size_t[3]

static_assert(std::size(sizes) == 3);
static_assert(sizes[0] == 1 && sizes[1] == 4 && sizes[2] == 8);

// Any type with a static ::value works directly, without MetaValue
static_assert(GetValuesFromTypes<MetaTrue, MetaFalse>
                  ::cast<int>[0] == 1);

// The list must be non-empty: an array cannot be deduced to have zero length.

// ---------------------------------------------------------------------------
// 7. Runtime iteration
// ---------------------------------------------------------------------------

struct Circle {
  static constexpr std::string_view name = "circle";
  int sides = 0;
};
struct Square {
  static constexpr std::string_view name = "square";
  int sides = 4;
};
using Shapes = TypeList<Circle, Square>;

void iteration() {
  // DoForEach passes a value-initialised object of each type, so every element
  // must be default constructible.
  Shapes::DoForEach([](auto shape) {
    std::println("{} has {} sides", shape.name, shape.sides);
  });

  // DoForEachWithIndex passes the index as a type (I::value is constexpr) and
  // the element wrapped in mp_identity. No element is constructed, so this
  // works for void, references and types without default constructors.
  TypeList<void, int&, std::string>::DoForEachWithIndex(
      []<typename I, typename Id>(I, Id) {
        using T = typename Id::type;
        static constexpr std::size_t index = I::value;
        // display_string_of is C++26 reflection, not part of TypeList
        std::println("{}: {}", index, std::meta::display_string_of(std::meta::dealias(^^T)));
      });
}

// ---------------------------------------------------------------------------
// 8. Runtime indexing
// ---------------------------------------------------------------------------

// WithRuntimeIndex(i, f) turns a runtime i into a compile-time type: it calls
// f(GetItem<i>{}). Rules:
//   * every instantiation of f must return the SAME type
//   * elements must be default constructible
//   * i must be less than size (a precondition; it is not a checked error)
//   * the list must not be empty (compile error)
std::string_view shapeName(std::size_t i) {
  return Shapes::WithRuntimeIndex(
      i, []<typename S>(S) { return S::name; });
}

void indexing() {
  for (std::size_t i = 0; i < Shapes::size; ++i)
    std::println("shape {} is a {}", i, shapeName(i));

  // When results differ per element, consume them inside the lambda and
  // return void (or a common type)
  TypeList<int, double>::WithRuntimeIndex(1, []<typename T>(T value) {
    std::println("default value: {}", value);
  });
}

// ---------------------------------------------------------------------------
// 9. Use in templates
// ---------------------------------------------------------------------------

// When the list is a template parameter, member templates need `template`, and
// member types need `typename`
template <typename List>
using IntegralPointers = typename List::template Filter<
    std::is_integral>::template Transform<std::add_pointer_t>;

static_assert(same_as<IntegralPointers<Numbers>,
                      TypeList<char*, int*, long*>>);

// An inline lambda can use the enclosing template's parameters. A named
// metafunction would need them passed in through an extra template layer.
template <typename List, std::size_t Limit>
using NoBiggerThan =
    typename List::template FilterWithCallableReturningMetaBool<
        []<typename T>(T) {
          return MetaBool<(sizeof(T) <= Limit)>{};
        }>;

static_assert(same_as<NoBiggerThan<Numbers, 1>, TypeList<char>>);
static_assert(same_as<NoBiggerThan<Numbers, 4>, TypeList<char, int, float>>);

// ===========================================================================
// PART 2: application (not part of TypeList)
// ===========================================================================
//
// Property.h is a separate MetaUtils26 feature: it uses C++26 reflection to
// find annotated data members. It returns its result as a TypeList, so
// everything in Part 1 applies to that result.
//
// From Property.h:
//   GetterSetter<"n">, Getter<"n">, Setter<"n">
//       annotations that mark a member as a property
//   ExtractPointersToAnnotatedDataMembers<T>
//       a TypeList with one element M per annotation, where
//       M::value is the member pointer and M::annotation is the annotation
//
// It is used in GstUtils26 to support the writing of gstreamer plugin
// transform elements as C++ classes.
//
// From TypeList.h: everything done to that list below.

// Included here to show that nothing in Part 1 needs it
#include <MetaUtils26/Property.h>

// ---------------------------------------------------------------------------
// 10. Querying annotated members
// ---------------------------------------------------------------------------

struct Person {
  [[= GetterSetter<"Age">]] int age;
  [[= Getter<"Score">]] int score;
  int height;  // unannotated, so not in the list
  [[= Setter<"Weight">]] float weight;
};

// One PointerToAnnotatedDataMember per annotation, in declaration order
using Members = ExtractPointersToAnnotatedDataMembers<Person>;
static_assert(Members::size == 3);

// Keep only the writable ones, then collect their names
using Writable = Members::FilterWithCallableReturningMetaBool<
    []<typename M>(M) {
      return MetaValue<decltype(M::annotation)::settable>{};
    }>;
static_assert(Writable::size == 2);

static constexpr auto& writableNames =
    Writable::TransformToCallableReturnType<[]<typename M>(M) {
      return MetaString<decltype(M::annotation)::type::Name>{};
    }>
        ::CopyParamsTo<GetValuesFromTypes>
        ::cast<std::string_view>;
static_assert(writableNames[0] == "Age" && writableNames[1] == "Weight");

void members() {
  Person p{.age = 10, .score = 99, .height = 180, .weight = 70.f};

  // value is the member pointer, so p.*M::value reads the member
  Members::DoForEach([&p]<typename M>(M) {
    std::println("{} = {}", decltype(M::annotation)::type::Name.data,
                 p.*M::value);
  });
}

int main() {
  iteration();
  indexing();
  members();
}