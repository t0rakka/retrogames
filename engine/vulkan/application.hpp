#pragma once
#include <mango/vulkan/vulkan.hpp>
#include "text.hpp"
#include "sprites.hpp"
#include "beam.hpp"
#include "shaders.hpp"
#include <future>

namespace engine::vulkan
{
    using namespace mango::vulkan;

    template<class Config>
    class Application : public VulkanWindow
    {
    public:
        using Context=VulkanContext;
        using Scene=typename Config::Scene;
        using Indexed=typename Config::Indexed;
        using Resources=typename Config::Resources;
    private:
        static constexpr bool hasBackground=requires { Config::background(); };
        static constexpr bool hasText=requires { Config::textSource(); };
        std::unique_ptr<Allocator> allocator;
        std::unique_ptr<engine::vulkan::TextLayer> labels;
        ImageAllocation titleImage;
        VkImageView titleView{};
        struct Atlas
        {
            BufferAllocation buffer;
            VkBufferView view{};
        };
        Atlas introAtlas,gameAtlas;
        std::future<Resources> loading;
        using File=mango::filesystem::File;
        std::future<std::unique_ptr<File>> reading;
        std::unique_ptr<File> titleFile;
        TextureResult result;
        std::unique_ptr<TextureDecoder> decoder;
        VkDescriptorSetLayout bindings{};
        VkDescriptorPool pool{};
        VkPipelineLayout layout{};
        VkPipeline pipeline{},introPipeline{},screenPipeline{};
        static constexpr auto stripFormat=VK_FORMAT_R16G16B16A16_SFLOAT;
        VkPipeline emissionPipeline{},blurPipeline{},resolvePipeline{};
        VkSampler sampler{};
        struct Slot
        {
            VkDescriptorSet set{};
            BufferAllocation data;
            ImageAllocation screen;
            VkImageView screenView{};
            struct Target { ImageAllocation image; VkImageView view{}; };
            Target strip[2];
            VkExtent2D capacity2D{};
            size_t capacity=0;
            VkBufferView boundAtlas{};
        };
        Slot slots[2];
        engine::History<VkImageView> history;

        static void require(VkResult result)
        {
            if(result!=VK_SUCCESS)throw std::runtime_error("Vulkan renderer error "+std::to_string(result));
        }

        void processTitle(bool block)
        {
            auto background=Config::background();
            auto path=background.filename;
            if(!titleFile)
            {
                if(!block && reading.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
                titleFile=reading.get();
                auto job=decoder->decode(*titleFile,path,[this](const TextureResult& decoded){result=decoded;});
                if(!job)throw std::runtime_error(std::string(path)+": "+job.error);
            }
            if(block)decoder->wait();
            else decoder->process();
            if(decoder->pending())return;
            decoder.reset();
            titleFile.reset();
            if(result.status!=TextureStatus::Ready)
                throw std::runtime_error(std::string(path)+": "+result.error);
            titleImage=result.image;
            if(result.info.width < unsigned(background.width) || result.info.height < unsigned(background.height))
                throw std::runtime_error("Background smaller than its logical dimensions");
            // Match the display-encoded RGB values in the existing UNORM atlas.
            result.info.format=result.info.image_format;
            titleView=createTextureView(device(),titleImage,result.info);
            if(!titleView)throw std::runtime_error("Failed to create title image view");
            const auto& report=result.report;
            std::fprintf(stderr,"%s: %s, %zu bytes staged%s%s\n",path,report.decoder.c_str(),
                         report.staging_bytes,report.fallback_reason.empty()?"":", ",report.fallback_reason.c_str());
        }

        void uploadAtlas(Atlas& target,const std::vector<uint32_t>& pixels)
        {
            // Solid-only scenes still need a valid texel buffer binding.
            size_t bytes=std::max<size_t>(1,pixels.size())*4;
            target.buffer=allocator->createBuffer(bytes,VK_BUFFER_USAGE_UNIFORM_TEXEL_BUFFER_BIT,MemoryUsage::Upload,true);
            if(!target.buffer.mapped)throw std::runtime_error("Atlas allocation failed");
            if(pixels.empty())std::memset(target.buffer.mapped,0,bytes);
            else std::memcpy(target.buffer.mapped,pixels.data(),bytes);
            allocator->flush(target.buffer.allocation,0,bytes);
            VkBufferViewCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_VIEW_CREATE_INFO};
            info.buffer=target.buffer.buffer;
            info.format=VK_FORMAT_R8G8B8A8_UNORM;
            info.range=bytes;
            require(vkCreateBufferView(device(),&info,nullptr,&target.view));
        }

        void attach(Slot& slot,ImageAllocation& allocation,VkImageView& view,uint32_t binding,
                    VkFormat format,VkExtent2D size)
        {
            VkImageCreateInfo target{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
            target.imageType=VK_IMAGE_TYPE_2D;
            target.format=format;
            target.extent={size.width,size.height,1};
            target.mipLevels=target.arrayLayers=1;
            target.samples=VK_SAMPLE_COUNT_1_BIT;
            target.usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
            allocation=allocator->createImage(target,MemoryUsage::GpuOnly);
            VkImageViewCreateInfo iv{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
            iv.image=allocation.image;
            iv.viewType=VK_IMAGE_VIEW_TYPE_2D;
            iv.format=target.format;
            iv.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
            require(vkCreateImageView(device(),&iv,nullptr,&view));
            VkDescriptorImageInfo image{sampler,view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,nullptr,slot.set,binding,0,1,
                VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,&image};
            vkUpdateDescriptorSets(device(),1,&write,0,nullptr);
        }

        // The frame slot has been fenced. Grow only this slot's targets.
        void prepareBeams(Slot& slot,const BeamBatch& beams)
        {
            auto& size=slot.capacity2D;
            if(unsigned(beams.width)<=size.width && unsigned(beams.height)<=size.height)return;
            size.width=std::max(size.width,(unsigned(beams.width)+63u)&~63u);
            size.height=std::max(size.height,unsigned(beams.height));
            for(unsigned i=0;i<2;++i)
            {
                auto& target=slot.strip[i];
                vkDestroyImageView(device(),target.view,nullptr);
                if(target.image)allocator->destroyImage(target.image);
                target={};
                attach(slot,target.image,target.view,6+i,stripFormat,size);
            }
        }

        void onDeviceReady() override
        {
            allocator=std::make_unique<Allocator>(instance(),physicalDevice(),device(),VK_API_VERSION_1_3);
            uploadAtlas(introAtlas,textures.pixels);
            if constexpr(hasBackground)
                reading=std::async(std::launch::async,[]{
                    auto background=Config::background();
                    return std::make_unique<File>(background.assets,background.filename);
                });
            loading=std::async(std::launch::async,[this,art=textures]() mutable {
                Config::loadAtlas(art);
                uploadAtlas(gameAtlas,art.pixels);
                return std::move(art);
            });
            if constexpr(hasBackground)
            {
                TextureDecoderConfig config;
                config.wait_for_pipelines=true;
                config.compute_min_pixels=0;
                config.max_inflight_compute=1;
                config.prepare_workers=1;
                decoder=std::make_unique<TextureDecoder>(context(),*allocator,config);
            }

            if constexpr(hasText)
            {
                VkPhysicalDeviceFeatures features;
                vkGetPhysicalDeviceFeatures(physicalDevice(),&features);
                if(features.shaderStorageImageReadWithoutFormat && features.shaderStorageImageWriteWithoutFormat)
                    labels=std::make_unique<TextLayer>(FontRenderer::CreateInfo{
                        physicalDevice(),device(),graphicsQueue(),graphicsQueueFamilyIndex(),allocator.get()},
                        Config::textSource(),Config::layout);
            }

            VkDescriptorSetLayoutBinding entries[]={
                {0,VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT},
                {1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT},
                {2,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT},
                {3,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT},
                {4,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT},
                {5,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT},
                {6,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT},
                {7,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT}
            };
            VkDescriptorSetLayoutCreateInfo setInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
            setInfo.bindingCount=std::size(entries);
            setInfo.pBindings=entries;
            require(vkCreateDescriptorSetLayout(device(),&setInfo,nullptr,&bindings));
            VkDescriptorPoolSize sizes[]={{entries[0].descriptorType,2},{entries[1].descriptorType,2},{entries[2].descriptorType,12}};
            VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
            poolInfo.maxSets=2;
            poolInfo.poolSizeCount=3;
            poolInfo.pPoolSizes=sizes;
            require(vkCreateDescriptorPool(device(),&poolInfo,nullptr,&pool));
            VkSamplerCreateInfo filter{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
            filter.magFilter=filter.minFilter=VK_FILTER_LINEAR;
            filter.addressModeU=filter.addressModeV=filter.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            require(vkCreateSampler(device(),&filter,nullptr,&sampler));
            for(auto& slot:slots)
            {
                VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
                alloc.descriptorPool=pool;
                alloc.descriptorSetCount=1;
                alloc.pSetLayouts=&bindings;
                require(vkAllocateDescriptorSets(device(),&alloc,&slot.set));
                attach(slot,slot.screen,slot.screenView,2,swapchain().getFormat(),{Scene::width,Scene::height});
            }
            VkPipelineLayoutCreateInfo pipelineLayout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
            VkPushConstantRange decay{VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(float)};
            pipelineLayout.pushConstantRangeCount=1;
            pipelineLayout.pPushConstantRanges=&decay;
            pipelineLayout.setLayoutCount=1;
            pipelineLayout.pSetLayouts=&bindings;
            require(vkCreatePipelineLayout(device(),&pipelineLayout,nullptr,&layout));
            auto defines=engine::vulkan::spriteDefines<Scene>();
            createPipeline(introPipeline,engine::vulkan::spriteVertex,engine::vulkan::spriteFragment,
                           true,(defines+"#define INTRO_ONLY 1\n").c_str());
            if constexpr(!hasBackground)defines+="#define NO_BACKGROUND 1\n";
            if(!labels)defines+="#define NO_TEXT 1\n";
            createPipeline(pipeline,spriteVertex,spriteFragment,true,defines.c_str());
            auto resolution="#define CRT_RESOLUTION (gl_InstanceIndex==0 ? vec2("+
                std::to_string(Scene::width)+","+std::to_string(Scene::height)+") : vec2("+
                std::to_string(Indexed::width)+","+std::to_string(Indexed::height)+"))\n";
            createPipeline(screenPipeline,display::screenVertex,display::screenFragment,false,resolution.c_str());
            createPipeline(emissionPipeline,beamVertex,beamFragment,false,(defines+"#define EMIT 1\n").c_str(),stripFormat);
            createPipeline(blurPipeline,beamVertex,beamFragment,false,defines.c_str(),stripFormat);
            createPipeline(resolvePipeline,beamVertex,beamFragment,true,(defines+"#define RESOLVE 1\n").c_str(),VK_FORMAT_UNDEFINED,true);
        }

        void createPipeline(VkPipeline& resultPipeline,const char* vert,const char* frag,bool composite,const char* defines="",
                            VkFormat format=VK_FORMAT_UNDEFINED,bool additive=false)
        {
            Compiler compiler;
            auto vs=compiler.compile(vert,ShaderStage::Vertex,defines);
            auto fs=compiler.compile(frag,ShaderStage::Fragment,defines);
            if(!vs || !fs)throw std::runtime_error(vs.log+fs.log);
            VkPipelineShaderStageCreateInfo shaders[]={
                {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_VERTEX_BIT,
                    Compiler::createShaderModule(device(),vs),"main"},
                {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_FRAGMENT_BIT,
                    Compiler::createShaderModule(device(),fs),"main"}
            };
            VkPipelineVertexInputStateCreateInfo inputs{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
            VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
            assembly.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
            VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
            viewport.viewportCount=viewport.scissorCount=1;
            VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
            raster.lineWidth=1;
            VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
            samples.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
            VkPipelineColorBlendAttachmentState blend{composite?VK_TRUE:VK_FALSE,VK_BLEND_FACTOR_SRC_ALPHA,
                VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,VK_BLEND_OP_ADD,VK_BLEND_FACTOR_ONE,
                VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,VK_BLEND_OP_ADD,15};
            if(additive)
            {
                blend.srcColorBlendFactor=blend.dstColorBlendFactor=VK_BLEND_FACTOR_ONE;
                blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT;
            }
            VkPipelineColorBlendStateCreateInfo colors{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
            colors.attachmentCount=1;
            colors.pAttachments=&blend;
            VkDynamicState states[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
            VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
            dynamic.dynamicStateCount=2;
            dynamic.pDynamicStates=states;
            if(format==VK_FORMAT_UNDEFINED)format=swapchain().getFormat();
            VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
            rendering.colorAttachmentCount=1;
            rendering.pColorAttachmentFormats=&format;
            VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,&rendering};
            info.stageCount=2;
            info.pStages=shaders;
            info.pVertexInputState=&inputs;
            info.pInputAssemblyState=&assembly;
            info.pViewportState=&viewport;
            info.pRasterizationState=&raster;
            info.pMultisampleState=&samples;
            info.pColorBlendState=&colors;
            info.pDynamicState=&dynamic;
            info.layout=layout;
            auto result=vkCreateGraphicsPipelines(device(),{},1,&info,nullptr,&resultPipeline);
            for(auto& shader:shaders)vkDestroyShaderModule(device(),shader.module,nullptr);
            require(result);
        }

        void upload(Slot& slot,const Scene& scene,const Indexed& classic,bool enhanced)
        {
            size_t bytes=scene.storageBytes();
            if(bytes>slot.capacity)
            {
                if(slot.data)allocator->destroyBuffer(slot.data);
                slot.capacity=bytes+512*1024;
                slot.data=allocator->createBuffer(slot.capacity,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,MemoryUsage::Upload,true);
                if(!slot.data.mapped)throw std::runtime_error("Scene allocation failed");
                slot.boundAtlas={};
            }
            // beginDraw has fenced this slot. Other frames can still use the
            // intro descriptors while we bind the complete atlas and JPEG.
            auto view=ready ? gameAtlas.view : introAtlas.view;
            if(slot.boundAtlas!=view)
            {
                VkDescriptorBufferInfo buffer{slot.data.buffer,0,slot.capacity};
                VkDescriptorImageInfo title{sampler,titleView,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                VkDescriptorImageInfo text=title;
                if(labels)text={sampler,labels->target.view(),VK_IMAGE_LAYOUT_GENERAL};
                VkWriteDescriptorSet writes[]={
                    {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,nullptr,slot.set,0,0,1,VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER,nullptr,nullptr,&view},
                    {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,nullptr,slot.set,1,0,1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,nullptr,&buffer},
                    {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,nullptr,slot.set,4,0,1,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,&title},
                    {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,nullptr,slot.set,5,0,1,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,&text}
                };
                vkUpdateDescriptorSets(device(),2,writes,0,nullptr);
                if(ready && titleView)vkUpdateDescriptorSets(device(),1,writes+2,0,nullptr);
                if(ready && (labels || titleView))vkUpdateDescriptorSets(device(),1,writes+3,0,nullptr);
                slot.boundAtlas=view;
            }
            if(!enhanced)
            {
                auto dst=static_cast<uint32_t*>(slot.data.mapped);
                for(auto index:classic.pixels)
                    *dst++=0xff000000 | (index<std::size(Config::palette)?Config::palette[index]:0);
            }
            engine::vulkan::upload(scene,slot.data.mapped,enhanced);
            allocator->flush(slot.data.allocation,0,bytes);
        }

        bool ready=false;
    protected:
        void sampleInput() {}
        Resources textures=Config::initialAtlas();

        bool processAssets(bool block)
        {
            if(ready)return true;
            if constexpr(hasBackground)
            {
                if(decoder)processTitle(block);
                if(!titleView)return false;
            }
            if(!block && loading.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return false;
            textures=loading.get();
            ready=true;
            return true;
        }

    public:
        explicit Application(Context& context)
            :VulkanWindow(context,Scene::width*Config::scale,Scene::height*Config::scale) {}

        ~Application()
        {
            if(!allocator)return;
            if(loading.valid())loading.wait();
            if(reading.valid())reading.wait();
            decoder.reset();
            vkDeviceWaitIdle(device());
            labels.reset();
            vkDestroyPipeline(device(),introPipeline,nullptr);
            vkDestroyPipeline(device(),screenPipeline,nullptr);
            vkDestroyPipeline(device(),pipeline,nullptr);
            vkDestroyPipeline(device(),emissionPipeline,nullptr);
            vkDestroyPipeline(device(),blurPipeline,nullptr);
            vkDestroyPipeline(device(),resolvePipeline,nullptr);
            for(auto& slot:slots)
            {
                for(auto& target:slot.strip)
                {
                    vkDestroyImageView(device(),target.view,nullptr);
                    if(target.image)allocator->destroyImage(target.image);
                }
                vkDestroyImageView(device(),slot.screenView,nullptr);
                if(slot.screen)allocator->destroyImage(slot.screen);
            }
            vkDestroyImageView(device(),titleView,nullptr);
            if(titleImage)allocator->destroyImage(titleImage);
            vkDestroySampler(device(),sampler,nullptr);
            vkDestroyPipelineLayout(device(),layout,nullptr);
            vkDestroyDescriptorPool(device(),pool,nullptr);
            vkDestroyDescriptorSetLayout(device(),bindings,nullptr);
            for(auto* atlas:{&introAtlas,&gameAtlas})
            {
                vkDestroyBufferView(device(),atlas->view,nullptr);
                if(atlas->buffer)allocator->destroyBuffer(atlas->buffer);
            }
            for(auto& slot:slots)if(slot.data)allocator->destroyBuffer(slot.data);
        }

        bool hasTextLayer() const { return bool(labels); }
        bool crt=true;
        void resetPhosphor() { history.reset(); }

        void present(Scene& scene,const Indexed& classic,bool enhanced,float dt)
        {
            auto frame=beginDraw();
            if(!frame)return;
            if(!enhanced)
            {
                scene.clearBatch();
                scene.limit=Scene::height;
                scene.queue(0,0,Scene::width,Scene::height,{-2,Indexed::width,Indexed::height,Indexed::width},0xffffff,256);
            }
            auto& slot=slots[swapchain().frameIndex()];
            prepareBeams(slot,scene.beams);
            upload(slot,scene,classic,enhanced);
            auto index=frame.imageIndex();
            auto cmd=commandBuffer(index);
            require(vkResetCommandBuffer(cmd,0));
            VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
            require(vkBeginCommandBuffer(cmd,&begin));
            if(labels)labels->encode(cmd);
            swapchain().transitionImageToColorAttachment(cmd,index);
            auto extent=swapchainExtent();
            VkRenderingAttachmentInfo color{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            color.imageLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            color.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;
            color.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
            color.clearValue.color.float32[3]=1;
            VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
            rendering.layerCount=rendering.colorAttachmentCount=1;
            rendering.pColorAttachments=&color;
            auto scenePipeline=ready?pipeline:introPipeline;
            if(crt)
            {
                auto sample=history.advance(slot.screenView,enhanced,dt);
                VkDescriptorImageInfo texture{sampler,sample.image,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,nullptr,slot.set,3,0,1,
                    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,&texture};
                vkUpdateDescriptorSets(device(),1,&write,0,nullptr);
                float tail=sample.tail;
                vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(tail),&tail);
            }
            vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&slot.set,0,nullptr);
            auto beginPass=[&](VkImageView target,VkExtent2D size,VkViewport vp) {
                color.imageView=target;
                rendering.renderArea.extent=size;
                vkCmdBeginRendering(cmd,&rendering);
                vkCmdSetViewport(cmd,0,1,&vp);
                vkCmdSetScissor(cmd,0,1,&rendering.renderArea);
            };
            auto draw=[&](VkImageView target,VkExtent2D size,VkPipeline pass,uint32_t count,uint32_t first) {
                auto vp=engine::fit(size.width,size.height,Scene::width,Scene::height);
                beginPass(target,size,{vp.x,vp.y,vp.width,vp.height,0,1});
                auto submit=[&](bool beam,uint32_t index,uint32_t n) {
                    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,beam?resolvePipeline:pass);
                    vkCmdDraw(cmd,4,n,0,index);
                };
                if(pass==scenePipeline)scene.drawBatch(submit);
                else submit(false,first,count);
                vkCmdEndRendering(cmd);
            };
            // Discard the old contents after any preceding fragment reads.
            auto offscreen=[&](VkImage image,auto record) {
                VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
                barrier.image=image;
                barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
                barrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
                barrier.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;
                barrier.newLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
                barrier.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
                vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                    0,0,nullptr,0,nullptr,1,&barrier);
                record();
                barrier.oldLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
                barrier.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                barrier.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
                barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
                vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                    0,0,nullptr,0,nullptr,1,&barrier);
            };
            if(!scene.beams.strips.empty())
            {
                for(int i=0;i<2;++i)
                {
                    auto& target=slot.strip[i];
                    offscreen(target.image.image,[&] {
                        auto size=slot.capacity2D;
                        beginPass(target.view,size,{0,0,float(size.width),float(size.height),0,1});
                        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,i?blurPipeline:emissionPipeline);
                        size_t n=0;
                        for(auto& strip:scene.beams.strips)
                        {
                            VkViewport vp{0,float(strip.row),float(strip.width),float(strip.height),0,1};
                            vkCmdSetViewport(cmd,0,1,&vp);
                            vkCmdDraw(cmd,4,1,0,scene.beamInstance(n++));
                        }
                        vkCmdEndRendering(cmd);
                    });
                }
            }
            auto output=swapchain().getImageView(index);
            if(crt)
            {
                offscreen(slot.screen.image,[&] {
                    draw(slot.screenView,{Scene::width,Scene::height},scenePipeline,uint32_t(scene.batch.size()),0);
                });
                draw(output,extent,screenPipeline,1,enhanced?0:1);
            }
            else
            {
                history.reset();
                draw(output,extent,scenePipeline,uint32_t(scene.batch.size()),0);
            }
            swapchain().transitionImageToPresent(cmd,index);
            require(vkEndCommandBuffer(cmd));
            auto result=frame.submitAndPresent(graphicsQueue(),cmd);
            if(result!=VK_ERROR_OUT_OF_DATE_KHR && result!=VK_SUBOPTIMAL_KHR)require(result);
        }
    };
}

namespace engine
{
    template<class Game,class... Args>
    int run(const char* name,bool fullscreen,Args&&... args)
    {
        using namespace mango;
        using namespace mango::vulkan;
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName=name;
        app.apiVersion=VK_API_VERSION_1_3;
        Instance instance(app,{},requiredSurfaceExtensions());
        VulkanContext context(instance);
        Game window(context,std::forward<Args>(args)...);
        if(fullscreen && !window.isFullscreen())window.toggleFullscreen();
        EventLoopConfig config;
        config.mode=FrameMode::Continuous;
        config.trackDisplayRefreshRate=true;
        config.waitForFrame=true;
        EventLoop loop;
        loop.attach(window,config);
        loop.run();
        return 0;
    }
}
