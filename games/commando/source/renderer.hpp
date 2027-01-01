#pragma once
#include <engine/application.hpp>
#include "title_layout.hpp"
#ifdef __EMSCRIPTEN__
#include "../web/bridge_check.hpp"
#include "../web/beam_check.hpp"
#endif

namespace display
{
    struct Video : engine::Display<Remix,Canvas,Textures>
    {
        static Textures initialAtlas() { return Textures(Textures::IntroOnly{}); }
        static void loadAtlas(Textures& art) { art.loadGame(); }
        static engine::Background background() { return {assets(),"art/title.jpg",Remix::paintingWidth,Remix::height}; }
        static engine::TextSource textSource() { return titleSource(); }
        static constexpr auto layout=drawTitleLabels;
#ifdef __EMSCRIPTEN__
        static void check(auto& graphics,const Textures& art)
        {
            checkBridge(graphics,art);
            checkBeams(graphics,art);
        }
        static constexpr std::pair<std::string_view,mango::Keycode> bindings[]={
            {"Escape",mango::KEYCODE_ESC},{"KeyY",mango::KEYCODE_Y},{"KeyN",mango::KEYCODE_N},
            {"ArrowLeft",mango::KEYCODE_LEFT},{"ArrowRight",mango::KEYCODE_RIGHT},{"ArrowUp",mango::KEYCODE_UP},
            {"ArrowDown",mango::KEYCODE_DOWN},{"Space",mango::KEYCODE_SPACE},{"Enter",mango::KEYCODE_RETURN},
            {"NumpadEnter",mango::KEYCODE_ENTER},{"Tab",mango::KEYCODE_TAB},{"F1",mango::KEYCODE_F1},
            {"ShiftLeft",mango::KEYCODE_LEFT_SHIFT},{"ShiftRight",mango::KEYCODE_RIGHT_SHIFT},
            {"KeyW",mango::KEYCODE_W},{"KeyA",mango::KEYCODE_A},{"KeyD",mango::KEYCODE_D},
            {"KeyZ",mango::KEYCODE_Z},{"KeyX",mango::KEYCODE_X},{"KeyT",mango::KEYCODE_T},{"KeyG",mango::KEYCODE_G},
            {"KeyS",mango::KEYCODE_S},{"F2",mango::KEYCODE_F2},{"KeyM",mango::KEYCODE_M},
            {"KeyR",mango::KEYCODE_R},{"KeyF",mango::KEYCODE_F},{"KeyH",mango::KEYCODE_H},{"KeyP",mango::KEYCODE_P}
        };
#endif
    };

    using Renderer=engine::Application<Video>;
}
