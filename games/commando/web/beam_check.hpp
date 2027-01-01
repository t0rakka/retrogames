#pragma once
namespace display
{
    inline void beamFixture(Remix& scene,int frame)
    {
        scene.gpu=true;
        scene.limit=Remix::field;
        scene.box(0,0,640,336,0x101018);
        if(frame==0)scene.beam({70,50},{570,269},Raster::laserStyle(1));
        if(frame==1)scene.beam({490,200},{290,200},Raster::laserStyle(.5f));
        if(frame==2)scene.beam({310,158},{310,158},Raster::laserStyle(1));
        if(frame==3)
        {
            scene.beam({200,10},{200,305},{.color={0,4,0},.radius=2,.glow=12});
            scene.box(180,100,40,40,0x123456);
            scene.beam({180,120},{220,120},{.color={0,0,6},.glow=9});
        }
        scene.box(240,0,10,336,0x123456);
    }

    inline void checkBeams(auto& gpu,const Textures& textures)
    {
        gpu.capture(4,[&](int frame) {
            Remix scene{textures};
            beamFixture(scene,frame);
            return scene;
        },[](std::span<const uint32_t> pixels) {
            if(pixels.size()!=4*Remix::width*Remix::field)
                return engine::webgpu::failure("Beam readback failed.");
            auto rgb=[&](int frame,int x,int y) {
                return pixels[(frame*Remix::field+y)*Remix::width+x]&0xffffff;
            };
            // RGBA8 readback. Test the halo outside the core and both sides of
            // an intervening opaque sprite between a green and a blue beam.
            bool ok=rgb(0,70,50)==0xffffff && (rgb(0,70,56)&255)>100 &&
                    rgb(0,245,127)==0x563412 && (rgb(1,430,200)&255)>240 &&
                    rgb(2,310,158)==0xffffff && rgb(3,200,90)==0x18ff10 &&
                    rgb(3,200,120)==0xff3412 && (rgb(3,207,80)&0xff00)>0x2000;
            EM_ASM({ if(Module.onBeamCheck)Module.onBeamCheck(HEAPU8.slice($0,$0+$1)); },pixels.data(),pixels.size_bytes());
            if(!ok)return engine::webgpu::failure("Beam glow or draw order check failed.");
            std::puts("Beam check: glow, endpoints and compositing passed");
        });
    }
}
