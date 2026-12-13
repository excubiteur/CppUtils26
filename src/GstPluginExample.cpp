
template <typename T>
struct PropertySpec {
  using type = T;
};

template <const char* name>
struct Info {
  static constexpr auto n = name;
};

template <const char* name>
static constexpr auto Info2 = Info<name>{};

template <typename T>
static constexpr auto Property = PropertySpec<T>{};

class GenericPlugin {
  static void get_property...
};

namespace PluginName {
struct MyStruct;

class MyPlugin {
 public:
  [[= Property<"property">]] static void setBlah(MyStruct* int);
}

consteval {
  look for boiler plate
}

}  // namespace PluginName