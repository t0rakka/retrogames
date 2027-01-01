#pragma once
#include <mango/webgpu/render_target.hpp>
#include <mango/webgpu/font.hpp>
#include "../text.hpp"

namespace engine::webgpu
{
    struct TextLayer
    {
        mango::webgpu::RenderTarget target;

        TextLayer(const wgpu::Device& device,const TextSource& source,auto layout)
            :target(device,mango::webgpu::RenderTargetFormat::UNORM8,source.width,source.height)
        {
            if(!target)throw std::runtime_error("Cannot create text target");
            mango::webgpu::FontRenderer renderer(device,target.format());
            renderer.resize(source.width,source.height);
            layoutText(source,renderer,mango::webgpu::TextStyle{},layout);
            auto encoder=device.CreateCommandEncoder();
            target.clear(encoder,{0,0,0,0});
            renderer.encode(encoder,target.view(),source.width,source.height);
            auto commands=encoder.Finish();
            device.GetQueue().Submit(1,&commands);
        }
    };
}
