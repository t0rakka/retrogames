#pragma once
#include "sprites.hpp"
#include <mango/webgpu/webgpu.hpp>
#include <mango/webgpu/render_target.hpp>

namespace engine::webgpu
{
    // One workspace per device. Queue ordering protects reuse across frames.
    template<class Scene>
    class Beams
    {
        wgpu::Device device;
        wgpu::Buffer bound;
        wgpu::Sampler sampler;
        wgpu::RenderPipeline pipelines[3];
        wgpu::BindGroup groups[3];
        std::unique_ptr<mango::webgpu::RenderTarget> targets[2];
        unsigned width=0,height=0;

        void bind(const wgpu::Buffer& buffer)
        {
            using namespace wgpu;
            BindGroupEntry entries[4];
            for(int i=0;i<4;++i)entries[i].binding=i;
            entries[0].buffer=buffer;
            entries[1].sampler=sampler;
            entries[2].textureView=targets[0]->view();
            entries[3].textureView=targets[1]->view();
            // The output attachment must not also be bound as a sampled texture.
            constexpr unsigned counts[]={1,3,4};
            for(int i=0;i<3;++i)
            {
                BindGroupDescriptor desc;
                desc.layout=pipelines[i].GetBindGroupLayout(0);
                desc.entries=entries;
                desc.entryCount=counts[i];
                groups[i]=device.CreateBindGroup(&desc);
            }
            bound=buffer;
        }

    public:
        explicit Beams(const wgpu::Device& d) :device(d)
        {
            using namespace wgpu;
            auto module=mango::webgpu::createShader(device,shaderDimensions<Scene>()+beamShader);
            SamplerDescriptor s;
            s.magFilter=s.minFilter=FilterMode::Linear;
            sampler=device.CreateSampler(&s);
            BlendState add;
            add.color.srcFactor=add.color.dstFactor=BlendFactor::One;
            for(int i=0;i<3;++i)
            {
                ColorTargetState color;
                color.format=i==2?TextureFormat::RGBA8Unorm:TextureFormat::RGBA16Float;
                if(i==2)
                {
                    color.blend=&add;
                    color.writeMask=ColorWriteMask::Red|ColorWriteMask::Green|ColorWriteMask::Blue;
                }
                FragmentState fs;
                fs.module=module;
                fs.entryPoint=i==0?"emit":i==1?"filterX":"compose";
                fs.targetCount=1;
                fs.targets=&color;
                RenderPipelineDescriptor desc;
                desc.vertex.module=module;
                desc.vertex.entryPoint=i==2?"rotated":"aligned";
                desc.fragment=&fs;
                desc.primitive.topology=PrimitiveTopology::TriangleStrip;
                pipelines[i]=device.CreateRenderPipeline(&desc);
            }
        }

        void prepare(const wgpu::CommandEncoder& encoder,const wgpu::Buffer& buffer,const Scene& scene)
        {
            using namespace wgpu;
            const auto& beams=scene.beams;
            if(beams.strips.empty())return;
            if(unsigned(beams.width)>width || unsigned(beams.height)>height)
            {
                width=std::max(width,(unsigned(beams.width)+63u)&~63u);
                height=std::max(height,unsigned(beams.height));
                for(auto& target:targets)
                    target=std::make_unique<mango::webgpu::RenderTarget>(device,
                        mango::webgpu::RenderTargetFormat::Float16,width,height);
                bound=nullptr;
            }
            if(bound.Get()!=buffer.Get())bind(buffer);
            for(int i=0;i<2;++i)
            {
                RenderPassColorAttachment attachment;
                attachment.view=targets[i]->view();
                attachment.loadOp=LoadOp::Clear;
                attachment.storeOp=StoreOp::Store;
                RenderPassDescriptor desc;
                desc.colorAttachmentCount=1;
                desc.colorAttachments=&attachment;
                auto pass=encoder.BeginRenderPass(&desc);
                pass.SetPipeline(pipelines[i]);
                pass.SetBindGroup(0,groups[i]);
                size_t n=0;
                for(auto& strip:beams.strips)
                {
                    pass.SetViewport(0,strip.row,strip.width,strip.height,0,1);
                    pass.Draw(4,1,0,scene.beamInstance(n++));
                }
                pass.End();
            }
        }

        void resolve(const wgpu::RenderPassEncoder& pass,uint32_t index) const
        {
            pass.SetPipeline(pipelines[2]);
            pass.SetBindGroup(0,groups[2]);
            pass.Draw(4,1,0,index);
        }
    };
}
