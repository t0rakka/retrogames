#pragma once
#include "video.hpp"
#include "../../../engine/crt.hpp"
#include <mango/vulkan/vulkan.hpp>

namespace neuro
{
class Screen : public mango::vulkan::VulkanWindow
{
    static constexpr auto nearest = R"(#version 450
        layout(binding=2) uniform sampler2D screen;
        layout(location=0) in vec2 uv;
        layout(location=1) flat in vec2 resolution;
        layout(location=0) out vec4 color;
        void main() {
            color=vec4(texelFetch(screen,ivec2(uv*resolution),0).rgb,1.);
        }
    )";
    struct Slot
    {
        mango::vulkan::BufferAllocation upload{};
        mango::vulkan::ImageAllocation image{};
        VkImageView view{};
        VkDescriptorSet set{};
    };
    Slot slots[2];
    std::unique_ptr<mango::vulkan::Allocator> allocator;
    VkDescriptorSetLayout bindings{};
    VkDescriptorPool pool{};
    VkSampler sampler{};
    VkPipelineLayout layout{};
    VkPipeline filtered{}, plain{};
    VkImageView previous{};
    static constexpr VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    static constexpr size_t bytes = vgaWidth * vgaHeight * sizeof(Pixel);

    static void require(VkResult result)
    {
        if (result != VK_SUCCESS)
            throw std::runtime_error("Vulkan presentation error " + std::to_string(result));
    }

    void pipeline(VkPipeline &resultPipeline, const char *frag)
    {
        using namespace mango::vulkan;
        auto format = swapchain().getFormat();
        auto defines = fmt::format("#define CRT_RESOLUTION vec2({},{})\n", vgaWidth, vgaHeight);
        Compiler compiler;
        auto vs = compiler.compile(display::screenVertex, ShaderStage::Vertex, defines);
        auto fs = compiler.compile(frag, ShaderStage::Fragment, defines);
        if (!vs || !fs)
            throw std::runtime_error(vs.log + fs.log);
        VkPipelineShaderStageCreateInfo shaders[] = {
            {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT,
             Compiler::createShaderModule(device(), vs), "main"},
            {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT,
             Compiler::createShaderModule(device(), fs), "main"}};
        VkPipelineVertexInputStateCreateInfo inputs{
            VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        VkPipelineInputAssemblyStateCreateInfo assembly{
            VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
        VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount = viewport.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo raster{
            VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.lineWidth = 1;
        VkPipelineMultisampleStateCreateInfo samples{
            VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineColorBlendAttachmentState blend{};
        blend.colorWriteMask = 15;
        VkPipelineColorBlendStateCreateInfo colors{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        colors.attachmentCount = 1;
        colors.pAttachments = &blend;
        VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dynamic.dynamicStateCount = 2;
        dynamic.pDynamicStates = states;
        VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachmentFormats = &format;
        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &rendering};
        info.stageCount = 2;
        info.pStages = shaders;
        info.pVertexInputState = &inputs;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &samples;
        info.pColorBlendState = &colors;
        info.pDynamicState = &dynamic;
        info.layout = layout;
        auto result = vkCreateGraphicsPipelines(device(), {}, 1, &info, nullptr, &resultPipeline);
        for (auto &shader : shaders)
            vkDestroyShaderModule(device(), shader.module, nullptr);
        require(result);
    }

  protected:
    bool crt = true;
    mango::image::Bitmap target{vgaWidth, vgaHeight, neuro::format()};

    explicit Screen(mango::vulkan::VulkanContext &context)
        : VulkanWindow(context, 2 * vgaWidth, 2 * vgaHeight)
    {
    }

    void onDeviceReady() override
    {
        using namespace mango::vulkan;
        allocator = std::make_unique<Allocator>(instance(), physicalDevice(), device(), VK_API_VERSION_1_3);
        constexpr auto type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        VkDescriptorSetLayoutBinding entries[] = {{2, type, 1, VK_SHADER_STAGE_FRAGMENT_BIT},
                                                  {3, type, 1, VK_SHADER_STAGE_FRAGMENT_BIT}};
        VkDescriptorSetLayoutCreateInfo setInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        setInfo.bindingCount = 2;
        setInfo.pBindings = entries;
        require(vkCreateDescriptorSetLayout(device(), &setInfo, nullptr, &bindings));
        VkDescriptorPoolSize size{type, 4};
        VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        poolInfo.maxSets = 2;
        poolInfo.poolSizeCount = 1;
        poolInfo.pPoolSizes = &size;
        require(vkCreateDescriptorPool(device(), &poolInfo, nullptr, &pool));
        VkSamplerCreateInfo filter{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        filter.magFilter = filter.minFilter = VK_FILTER_LINEAR;
        filter.addressModeU = filter.addressModeV = filter.addressModeW =
            VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        require(vkCreateSampler(device(), &filter, nullptr, &sampler));
        for (auto &slot : slots)
        {
            VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
            alloc.descriptorPool = pool;
            alloc.descriptorSetCount = 1;
            alloc.pSetLayouts = &bindings;
            require(vkAllocateDescriptorSets(device(), &alloc, &slot.set));
            slot.upload =
                allocator->createBuffer(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, MemoryUsage::Upload, true);
            if (!slot.upload.mapped)
                throw std::runtime_error("Screen upload allocation failed");
            VkImageCreateInfo image{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
            image.imageType = VK_IMAGE_TYPE_2D;
            image.format = VK_FORMAT_B8G8R8A8_UNORM;
            image.extent = {vgaWidth, vgaHeight, 1};
            image.mipLevels = image.arrayLayers = 1;
            image.samples = VK_SAMPLE_COUNT_1_BIT;
            image.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
            slot.image = allocator->createImage(image, MemoryUsage::GpuOnly);
            if (!slot.image)
                throw std::runtime_error("Screen texture allocation failed");
            VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
            view.image = slot.image.image;
            view.viewType = VK_IMAGE_VIEW_TYPE_2D;
            view.format = image.format;
            view.subresourceRange = range;
            require(vkCreateImageView(device(), &view, nullptr, &slot.view));
        }
        VkPipelineLayoutCreateInfo info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        info.setLayoutCount = 1;
        info.pSetLayouts = &bindings;
        VkPushConstantRange push{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(float)};
        info.pushConstantRangeCount = 1;
        info.pPushConstantRanges = &push;
        require(vkCreatePipelineLayout(device(), &info, nullptr, &layout));
        pipeline(filtered, display::screenFragment);
        pipeline(plain, nearest);
    }

    ~Screen()
    {
        if (!allocator)
            return;
        vkDeviceWaitIdle(device());
        vkDestroyPipeline(device(), filtered, nullptr);
        vkDestroyPipeline(device(), plain, nullptr);
        vkDestroyPipelineLayout(device(), layout, nullptr);
        vkDestroyDescriptorPool(device(), pool, nullptr);
        vkDestroyDescriptorSetLayout(device(), bindings, nullptr);
        vkDestroySampler(device(), sampler, nullptr);
        for (auto &slot : slots)
        {
            vkDestroyImageView(device(), slot.view, nullptr);
            if (slot.image)
                allocator->destroyImage(slot.image);
            if (slot.upload)
                allocator->destroyBuffer(slot.upload);
        }
    }

    void present(float dt)
    {
        auto frame = beginDraw();
        if (!frame)
            return;
        auto &slot = slots[swapchain().frameIndex()];
        std::memcpy(slot.upload.mapped, target.image, bytes);
        allocator->flush(slot.upload.allocation, 0, bytes);

        bool history = crt && previous && previous != slot.view;
        VkDescriptorImageInfo images[] = {
            {sampler, slot.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {sampler, history ? previous : slot.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
        VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,    nullptr, slot.set, 2, 0, 2,
                                   VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, images};
        vkUpdateDescriptorSets(device(), 1, &write, 0, nullptr);
        previous = crt ? slot.view : VK_NULL_HANDLE;
        float tail = history ? display::phosphorTail(dt) : 0.f;

        auto index = frame.imageIndex();
        auto cmd = commandBuffer(index);
        require(vkResetCommandBuffer(cmd, 0));
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        require(vkBeginCommandBuffer(cmd, &begin));
        // Even when discarding old pixels, wait for the preceding frame's phosphor sample.
        VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = slot.image.image;
        barrier.subresourceRange = range;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0,
                             nullptr, 0, nullptr, 1, &barrier);
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageExtent = {vgaWidth, vgaHeight, 1};
        vkCmdCopyBufferToImage(cmd, slot.upload.buffer, barrier.image, barrier.newLayout, 1, &copy);
        barrier.oldLayout = barrier.newLayout;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0,
                             nullptr, 0, nullptr, 1, &barrier);

        swapchain().transitionImageToColorAttachment(cmd, index);
        auto extent = swapchainExtent();
        VkRenderingAttachmentInfo color{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        color.imageView = swapchain().getImageView(index);
        color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        color.clearValue.color.float32[3] = 1;
        VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
        rendering.layerCount = rendering.colorAttachmentCount = 1;
        rendering.pColorAttachments = &color;
        rendering.renderArea.extent = extent;
        vkCmdBeginRendering(cmd, &rendering);
        float scale = std::min(float(extent.width) / vgaWidth, float(extent.height) / vgaHeight);
        float width = vgaWidth * scale, height = vgaHeight * scale;
        VkViewport vp{(extent.width - width) / 2, (extent.height - height) / 2, width, height, 0, 1};
        vkCmdSetViewport(cmd, 0, 1, &vp);
        vkCmdSetScissor(cmd, 0, 1, &rendering.renderArea);
        vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(tail), &tail);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &slot.set, 0, nullptr);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, crt ? filtered : plain);
        vkCmdDraw(cmd, 4, 1, 0, 0);
        vkCmdEndRendering(cmd);
        swapchain().transitionImageToPresent(cmd, index);
        require(vkEndCommandBuffer(cmd));
        auto result = frame.submitAndPresent(graphicsQueue(), cmd);
        if (result != VK_ERROR_OUT_OF_DATE_KHR && result != VK_SUBOPTIMAL_KHR)
            require(result);
    }
};
} // namespace neuro
