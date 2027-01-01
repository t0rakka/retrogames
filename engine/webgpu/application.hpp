#pragma once
#include <emscripten/emscripten.h>
#include "graphics.hpp"

namespace engine::webgpu
{
    using namespace mango::webgpu;

    struct Context {};

    inline void failure(const char* message)
    {
        EM_ASM({ Module.failure(UTF8ToString($0)); }, message);
    }

    template<class Config>
    class Application : public WebGPUWindow
    {
    public:
        using Context=engine::webgpu::Context;
        using Resources=typename Config::Resources;
        using Scene=typename Config::Scene;
        using Indexed=typename Config::Indexed;
    private:
        using Backend=Graphics<Config>;
        std::unique_ptr<Backend> graphics;
        std::array<bool,mango::KEYCODE_RIGHT_CONTROL+1> keys{};
        bool playing=false;
        int stage=0;
        double last=-1, nextReport=0, pendingKey=-1;
        bool sampled=false;
        wgpu::TextureView target;

        virtual void onFrame(const mango::FrameInfo&)=0;
        virtual void onKeyPress(mango::Keycode,mango::u32) {}
        virtual void prepareSounds() {}
        virtual void activateAudio() {}
        virtual void suspendInput() {}
        virtual bool keepCanvasOnBlur() const { return false; }
        virtual void report() {}

        void onDeviceReady() override
        {
            last=-1;
            EM_ASM({ Module.progress('Preparing graphics…'); });
        }

        void onError(std::string_view message) override
        {
            failure(std::string(message).c_str());
        }

        bool onDeviceLost(std::string_view) override
        {
            pendingKey=-1;
            graphics.reset();
            keys.fill(false);
            last=-1;
            EM_ASM({ Module.progress('Restoring graphics…'); });
            return true;
        }

        void onDraw(const wgpu::TextureView& view,double now) override
        try
        {
            if(stage==0)
            {
                Config::loadAtlas(textures);
                if constexpr(requires { Config::background(); })
                {
                    auto bg=Config::background();
                    Atlas::painted(textures.pixels,bg.assets,bg.filename,bg.width,bg.height,true);
                }
                if(textures.pixels.empty())textures.pixels.push_back(0);
                ++stage;
                EM_ASM({ Module.progress('Preparing sound…'); });
                return;
            }
            if(stage==1)
            {
                prepareSounds();
                ++stage;
                EM_ASM({ Module.progress('Uploading textures…'); });
                return;
            }
            if(!graphics)
            {
                graphics=std::make_unique<Backend>(device(),format(),textures);
                if constexpr(requires { Config::check(*graphics,textures); })
                    if(EM_ASM_INT({ return location.search.split(/[?&]/).includes("check"); }))
                        Config::check(*graphics,textures);
                EM_ASM({ Module.ready($0); },playing);
            }
            if(!playing)return;
            mango::FrameInfo info;
            info.dt=last<0 || now-last>.25 ? 0 : now-last;
            last=now;
            target=view;
            onFrame(info);
            target=nullptr;
            if(now>=nextReport)
            {
                report();
                nextReport=now+.25;
            }
        }
        catch(const std::exception& e)
        {
            failure(e.what());
            requestQuit();
        }

    protected:
        void onFocus(bool focused) override
        {
            if(!focused && playing)
            {
                pendingKey=-1;
                keys.fill(false);
                if(keepCanvasOnBlur())return;
                playing=false;
                suspendInput();
                EM_ASM({ Module.ready(false); });
            }
        }

    private:
        bool onKey(std::string_view code,bool pressed,bool repeat) override
        {
            using namespace mango;
            if(!playing)return false;
            for(auto [name,key]:Config::bindings)
            {
                if(code!=name || size_t(key)>=keys.size())continue;
                if(pressed && !repeat)pendingKey=emscripten_get_now();
                keys[key]=pressed;
                if(pressed && !repeat)onKeyPress(key,0);
                return true;
            }
            return false;
        }

    protected:
        void sampleInput() { sampled=pendingKey>=0; }
        bool processAssets(bool) const { return bool(graphics); }
        Resources textures=Config::initialAtlas();
        bool crt=true;
        bool hasTextLayer() const { return requires { Config::textSource(); }; }
        bool isKeyPressed(mango::Keycode key) const { return size_t(key)<keys.size() && keys[key]; }
        void setTitle(const std::string& text) { emscripten_set_window_title(text.c_str()); }
        void resetPhosphor() { if(graphics)graphics->history.reset(); }
        void present(const Scene& r,const Indexed& c,bool enhanced,float dt)
        {
            graphics->draw(target,width(),height(),r,c,enhanced,crt,dt);
            if(sampled)
            {
                EM_ASM({ Module.inputMs=$0; },emscripten_get_now()-pendingKey);
                pendingKey=-1;
                sampled=false;
            }
        }

    public:
        explicit Application(Context&) {}
        void resume()
        {
            if(!graphics)return;
            activateAudio();
            playing=true;
            last=-1;
            resetPhosphor();
        }
    };
}

namespace engine
{
    template<class Game,class... Args>
    std::weak_ptr<Game> run(Args&&... args)
    {
        webgpu::Context context;
        auto game=std::make_shared<Game>(context,std::forward<Args>(args)...);
        mango::webgpu::WebGPUWindow::run(game);
        return game;
    }
}
