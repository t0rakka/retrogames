#pragma once
#include "../source/bridge_fixture.hpp"

namespace display
{
    // Same three views as testRemixLayers, before CRT and scaling.
    inline void checkBridge(auto& gpu,const Textures& textures)
    {
        Game game;
        bridgeFixture(game);
        gpu.capture(3,[&](int frame) {
            Remix scene{textures};
            scene.gpu=true;
            scene.limit=Remix::field;
            scene.ground(game);
            if(frame)
            {
                game.m[0x43d]=frame==1?255:0;
                scene.actors(game);
            }
            return scene;
        },[](std::span<const uint32_t> pixels) {
            constexpr size_t plane=Remix::width*Remix::field;
            if(pixels.size()!=3*plane)return engine::webgpu::failure("Bridge readback failed.");
            int changed[2]={};
            for(int y=154;y<207;++y)
            for(int x=290;x<350;++x)
            {
                int i=y*Remix::width+x;
                for(int j=0;j<2;++j)changed[j]+=pixels[i]!=pixels[i+(j+1)*plane];
            }
            std::printf("Bridge check: %d pixels under, %d on deck\n",changed[0],changed[1]);
            EM_ASM({ if(Module.onBridgeCheck)Module.onBridgeCheck(HEAPU8.slice($0,$0+$1)); },pixels.data(),pixels.size_bytes());
            if(changed[0] || changed[1]<=400)engine::webgpu::failure("Bridge priority check failed.");
        });
    }
}
