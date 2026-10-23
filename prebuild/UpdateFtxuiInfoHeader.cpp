#include <ftxui/component/component.hpp>

#include <type_traits>
#include <iostream>
#include <fstream>

// Check if ftxui::ComponentBase has OnRender method without concepts
template <typename T, typename = void>
struct has_on_render : std::false_type {};

template <typename T>
struct has_on_render<T, std::void_t<decltype(std::declval<T>().OnRender())>>
    : std::true_type {};

int main(int, char **argv) {
    std::ofstream ofs(argv[1]);
    ofs << "#ifndef OMNIGLOT_TRADING_SYSTEM_PREBUILD_FTXUI_INFO_HPP_\n";
    ofs << "#define OMNIGLOT_TRADING_SYSTEM_PREBUILD_FTXUI_INFO_HPP_\n";
    ofs << "namespace com { namespace omniglot { namespace trading { namespace prebuild {\n";
    if constexpr (has_on_render<ftxui::ComponentBase>::value) {
        ofs << "\tconstexpr bool FTXUI_COMPONENT_BASE_HAS_ON_RENDER = true;\n";
        ofs << "\t#define FTXUI_COMPONENT_BASE_HAS_ON_RENDER_FOR_MACRO 1\n";
    } else {
        ofs << "\tconstexpr bool FTXUI_COMPONENT_BASE_HAS_ON_RENDER = false;\n";
        ofs << "\t#define FTXUI_COMPONENT_BASE_HAS_ON_RENDER_FOR_MACRO 0\n";
    }
    ofs << "} } } }\n";
    ofs << "#endif\n";
    ofs.close();
    return 0;
}