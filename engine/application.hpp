#pragma once
#include "atlas.hpp"
#include "presentation.hpp"
#include "text.hpp"
#include <mango/window/window.hpp>
#include <array>
#include <utility>

namespace engine
{
struct Background
{
    const mango::filesystem::Path& assets;
    const char* filename;
    int width,height;
};

template<class Sprites,class Pixels,class Art=Atlas>
struct Display
{
    using Scene=Sprites;
    using Indexed=Pixels;
    using Resources=Art;
    static constexpr int scale=2;
    static constexpr std::array<std::pair<std::string_view,mango::Keycode>,0> bindings{};
    static Resources initialAtlas() { return {}; }
    static void loadAtlas(Resources&) {}
    static constexpr auto& palette=Indexed::classic;
    static_assert(std::size(palette)<=256);
    static_assert(size_t(Indexed::width)*Indexed::height<=size_t(Scene::width)*Scene::field,
                  "Indexed frame must fit the color plane");
};
}

#ifdef __EMSCRIPTEN__
#include "webgpu/application.hpp"
namespace engine { template<class Config> using Application=webgpu::Application<Config>; }
#else
#include "vulkan/application.hpp"
namespace engine { template<class Config> using Application=vulkan::Application<Config>; }
#endif
