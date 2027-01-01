#pragma once
#include <mango/webgpu/webgpu.hpp>
#include <mango/webgpu/framebuffer.hpp>
#include "text.hpp"
#include "beam.hpp"
#include <cstring>

namespace engine::webgpu
{
    using namespace mango::webgpu;

    template<class Config>
    struct Graphics
    {
        using Scene=typename Config::Scene;
        using Indexed=typename Config::Indexed;
        using Resources=typename Config::Resources;
        using Format=wgpu::TextureFormat;
        static constexpr auto rgba=Format::RGBA8Unorm;
        wgpu::Device device;
        wgpu::Queue queue;
        wgpu::Buffer atlas,scene,settings;
        wgpu::BindGroup sprites, screens[2];
        wgpu::PipelineLayout sceneLayout;
        wgpu::RenderPipeline paint,present;
        Beams<Scene> beams;
        Framebuffer classic;
        RenderTarget frames[2];
        std::unique_ptr<TextLayer> labels;
        std::unique_ptr<RenderTarget> empty;
        int current=0;
        engine::History<int> history;

        wgpu::RenderPipeline pipeline(const wgpu::ShaderModule& module,Format format,bool sprite)
        {
            using namespace wgpu;
            BlendState blend;
            blend.color.srcFactor=BlendFactor::SrcAlpha;
            blend.color.dstFactor=BlendFactor::OneMinusSrcAlpha;
            blend.alpha.dstFactor=BlendFactor::OneMinusSrcAlpha;
            ColorTargetState target;
            target.format=format;
            if(sprite)target.blend=&blend;
            FragmentState fragment;
            fragment.module=module;
            fragment.entryPoint=sprite?"paint":"fs";
            fragment.targetCount=1;
            fragment.targets=&target;
            RenderPipelineDescriptor desc;
            desc.vertex.module=module;
            desc.vertex.entryPoint=sprite?"sprite":"vs";
            desc.primitive.topology=PrimitiveTopology::TriangleStrip;
            desc.fragment=&fragment;
            if(sprite)desc.layout=sceneLayout;
            return device.CreateRenderPipeline(&desc);
        }

        Graphics(const wgpu::Device& d,Format format,const Resources& textures)
            :device(d),queue(d.GetQueue()),beams(d),classic(d,rgba,Indexed::width,Indexed::height,Framebuffer::RGBA_PALETTE),
             frames{{d,RenderTargetFormat::UNORM8,Scene::width,Scene::height},{d,RenderTargetFormat::UNORM8,Scene::width,Scene::height}}
        {
            using namespace wgpu;
            if constexpr(requires { Config::textSource(); })
                labels=std::make_unique<TextLayer>(d,Config::textSource(),Config::layout);
            else empty=std::make_unique<RenderTarget>(d,RenderTargetFormat::UNORM8,1,1);
            BindGroupLayoutEntry entries[3];
            for(int i=0;i<2;++i)
            {
                entries[i].binding=i;
                entries[i].buffer.type=BufferBindingType::ReadOnlyStorage;
                entries[i].visibility=ShaderStage::Fragment;
            }
            entries[1].visibility|=ShaderStage::Vertex;
            BindGroupLayoutDescriptor layout;
            entries[2].binding=2;
            entries[2].visibility=ShaderStage::Fragment;
            entries[2].texture.sampleType=TextureSampleType::Float;
            entries[2].texture.viewDimension=TextureViewDimension::e2D;
            layout.entryCount=3;
            layout.entries=entries;
            auto sceneGroup=device.CreateBindGroupLayout(&layout);
            PipelineLayoutDescriptor descLayout;
            descLayout.bindGroupLayoutCount=1;
            descLayout.bindGroupLayouts=&sceneGroup;
            sceneLayout=device.CreatePipelineLayout(&descLayout);
            auto module=createShader(device,shaderDimensions<Scene>()+spritesShader);
            paint=pipeline(module,rgba,true);
            present=pipeline(createShader(device,engine::webgpu::crtShader),format,false);
            atlas=createBuffer(device,BufferUsage::Storage|BufferUsage::CopyDst,textures.pixels.size()*4);
            queue.WriteBuffer(atlas,0,textures.pixels.data(),textures.pixels.size()*4);
            settings=createBuffer(device,BufferUsage::Uniform|BufferUsage::CopyDst,16);
            SamplerDescriptor desc;
            desc.magFilter=desc.minFilter=FilterMode::Linear;
            auto sampler=device.CreateSampler(&desc);
            for(int i=0;i<2;++i)
            {
                BindGroupEntry bindings[4];
                for(int j=0;j<4;++j)bindings[j].binding=j;
                bindings[0].textureView=frames[i].view();
                bindings[1].textureView=frames[1-i].view();
                bindings[2].sampler=sampler;
                bindings[3].buffer=settings;
                BindGroupDescriptor group;
                group.layout=present.GetBindGroupLayout(0);
                group.entryCount=4;
                group.entries=bindings;
                screens[i]=device.CreateBindGroup(&group);
            }
            mango::image::Palette palette(256);
            for(unsigned i=0;i<256;++i)
            {
                auto rgb=i<std::size(Config::palette)?Config::palette[i]:0;
                palette[i]=mango::image::Color(rgb>>16,(rgb>>8)&255,rgb&255,255);
            }
            classic.setPalette(palette);
        }

        void drawBatch(const wgpu::CommandEncoder& encoder,const Scene& r)
        {
            using namespace wgpu;
            size_t bytes=r.storageBytes();
            if(!scene || scene.GetSize()<bytes)
            {
                scene=createBuffer(device,BufferUsage::Storage|BufferUsage::CopyDst,bytes+512*1024);
                BindGroupEntry bindings[3];
                bindings[0].binding=0;
                bindings[0].buffer=atlas;
                bindings[1].binding=1;
                bindings[1].buffer=scene;
                bindings[2].binding=2;
                bindings[2].textureView=labels?labels->target.view():empty->view();
                BindGroupDescriptor group;
                group.layout=paint.GetBindGroupLayout(0);
                group.entryCount=3;
                group.entries=bindings;
                sprites=device.CreateBindGroup(&group);
            }
            engine::webgpu::upload(r,queue,scene);
            beams.prepare(encoder,scene,r);

            RenderPassColorAttachment attachment;
            attachment.view=frames[current].view();
            attachment.loadOp=LoadOp::Clear;
            attachment.storeOp=StoreOp::Store;
            RenderPassDescriptor desc;
            desc.colorAttachmentCount=1;
            desc.colorAttachments=&attachment;
            auto pass=encoder.BeginRenderPass(&desc);
            r.drawBatch([&](bool beam,uint32_t first,uint32_t count) {
                if(beam)beams.resolve(pass,first);
                else
                {
                    pass.SetPipeline(paint);
                    pass.SetBindGroup(0,sprites);
                    pass.Draw(4,count,0,first);
                }
            });
            pass.End();
        }

        // Submit each frame separately because the batch buffer is reused.
        // Remove the 256-byte WebGPU row padding before delivering the pixels.
        void capture(unsigned count,auto build,auto complete)
        {
            using namespace wgpu;
            constexpr size_t row=Scene::width*4;
            constexpr size_t pitch=(row+255)&~size_t(255);
            constexpr size_t bytes=pitch*Scene::field;
            auto read=createBuffer(device,BufferUsage::CopyDst|BufferUsage::MapRead,count*bytes);
            for(unsigned frame=0;frame<count;++frame)
            {
                auto encoder=device.CreateCommandEncoder();
                drawBatch(encoder,build(frame));
                TexelCopyTextureInfo src;
                src.texture=frames[current].image();
                TexelCopyBufferInfo dst;
                dst.buffer=read;
                dst.layout.offset=frame*bytes;
                dst.layout.bytesPerRow=pitch;
                Extent3D size{Scene::width,Scene::field,1};
                encoder.CopyTextureToBuffer(&src,&dst,&size);
                auto commands=encoder.Finish();
                queue.Submit(1,&commands);
            }
            read.MapAsync(MapMode::Read,0,count*bytes,CallbackMode::AllowSpontaneous,
                [read,count,complete](MapAsyncStatus result,StringView) {
                    if(result!=MapAsyncStatus::Success)return complete({});
                    auto data=static_cast<const unsigned char*>(read.GetConstMappedRange());
                    std::vector<uint32_t> pixels(size_t(count)*Scene::field*Scene::width);
                    for(size_t i=0;i<size_t(count)*Scene::field;++i)
                        std::memcpy(pixels.data()+i*Scene::width,data+i*pitch,row);
                    read.Unmap();
                    complete(pixels);
                });
        }

        void draw(const wgpu::TextureView& target,unsigned width,unsigned height,
                  const Scene& r,const Indexed& canvas,bool enhanced,bool crt,float dt)
        {
            using namespace wgpu;
            auto encoder=device.CreateCommandEncoder();
            if(enhanced)drawBatch(encoder,r);
            else
            {
                auto surface=classic.lock();
                for(int y=0;y<Indexed::height;++y)std::memcpy(surface.address(0,y),canvas.pixels.data()+Indexed::width*y,Indexed::width);
                classic.unlock();
                classic.encode(encoder,frames[current].view(),Scene::width,Scene::height);
            }
            struct Params { float w,h,tail; unsigned crt; };
            // Zero is the empty history sentinel. Screens alternate between 1 and 2.
            float tail=crt ? history.advance(current+1,enhanced,dt).tail : 0.f;
            if(!crt)history.reset();
            Params params{float(enhanced?Scene::width:Indexed::width),float(enhanced?Scene::height:Indexed::height),tail,crt};
            queue.WriteBuffer(settings,0,&params,sizeof(params));
            RenderPassColorAttachment attachment;
            attachment.view=target;
            attachment.clearValue={0,0,0,1};
            attachment.loadOp=LoadOp::Clear;
            attachment.storeOp=StoreOp::Store;
            RenderPassDescriptor desc;
            desc.colorAttachmentCount=1;
            desc.colorAttachments=&attachment;
            auto pass=encoder.BeginRenderPass(&desc);
            auto vp=engine::fit(width,height,Scene::width,Scene::height);
            pass.SetViewport(vp.x,vp.y,vp.width,vp.height,0,1);
            pass.SetPipeline(present);
            pass.SetBindGroup(0,screens[current]);
            pass.Draw(4);
            pass.End();
            auto commands=encoder.Finish();
            queue.Submit(1,&commands);
            current=1-current;
        }
    };
}
