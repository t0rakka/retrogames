#pragma once
#include <mango/vulkan/vulkan.hpp>
#include "../text.hpp"

namespace engine::vulkan
{
    using namespace mango::vulkan;

    // Bake once on the first frame that consumes the layer.
    struct TextLayer
    {
        RenderTarget target;
        FontRenderer renderer;
        bool pending=true;

        TextLayer(FontRenderer::CreateInfo info,const TextSource& source,auto layout)
            : target({info.device,info.allocator,info.queue,info.queueFamily,
                      RenderTargetFormat::UNORM8,{source.width,source.height}}), renderer(info)
        {
            if(!target)throw std::runtime_error("Cannot create text target");
            renderer.resize(target.extent());
            renderer.bindTarget(target.view(),false);
            layoutText(source,renderer,TextStyle{},layout);
        }

        void encode(VkCommandBuffer cmd)
        {
            if(!pending)return;
            target.clear(cmd,mango::math::float32x4{0,0,0,0});
            renderer.encode(cmd,{target.view(),target.extent(),0});
            VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
            barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT|VK_ACCESS_SHADER_WRITE_BIT;
            barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
            vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT|VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,1,&barrier,0,nullptr,0,nullptr);
            pending=false;
        }
    };
}
