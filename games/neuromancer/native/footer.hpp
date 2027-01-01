#pragma once
#include "menu.hpp"
#include <mango/vulkan/vulkan.hpp>

namespace neuro
{
// The framebuffer is CPU-backed. Bake all music states in one GPU pass.
inline void bakeFooter(Title &title, mango::vulkan::VulkanWindow &window)
{
    using namespace mango::vulkan;
    VkPhysicalDeviceFeatures features{};
    vkGetPhysicalDeviceFeatures(window.physicalDevice(), &features);
    if (!features.shaderStorageImageReadWithoutFormat || !features.shaderStorageImageWriteWithoutFormat)
        return;

    auto device = window.device();
    auto queue = window.graphicsQueue();
    auto family = window.graphicsQueueFamilyIndex();
    Allocator allocator(window.instance(), window.physicalDevice(), device, VK_API_VERSION_1_3);
    constexpr VkExtent2D extent{vgaWidth, 4 * Title::footerHeight};
    RenderTarget target({device, &allocator, queue, family, RenderTargetFormat::UNORM8, extent});
    if (!target)
        return;
    FontRenderer renderer({window.physicalDevice(), device, queue, family, &allocator});
    auto font = renderer.load((fs::path(GAME_ROOT) / "data/fonts/LiberationSans-Regular.ttf").string());
    if (!font)
        return;
    renderer.resize(extent);
    renderer.bindTarget(target.view(), false);
    renderer.beginFrame();
    TextStyle style;
    style.pixelHeight = px(9);
    style.hinting = FontHinting::Light;
    for (int i = 0; i < 4; ++i)
    {
        int baseline = i * Title::footerHeight + px(Title::footerTop + 18) - px(Title::footerTop);
        title.footerLabels(i,
                           [&](int x, std::string_view text, Pixel color)
                           {
                               style.color = mango::math::float32x4{float((color >> 16) & 255) / 255,
                                                                    float((color >> 8) & 255) / 255,
                                                                    float(color & 255) / 255, 1};
                               // Space ASCII glyphs one pixel apart on the SVGA grid.
                               for (char c : text)
                               {
                                   std::string_view glyph(&c, 1);
                                   renderer.draw(font, float(x), float(baseline), glyph, style);
                                   x += int(std::round(renderer.textWidth(font, glyph, style))) + (c != ' ');
                               }
                               return x;
                           });
    }

    CommandPool pool(device, family);
    VkCommandBufferAllocateInfo alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    alloc.commandPool = pool;
    alloc.commandBufferCount = 1;
    VkCommandBuffer cmd;
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (vkAllocateCommandBuffers(device, &alloc, &cmd) != VK_SUCCESS ||
        vkBeginCommandBuffer(cmd, &begin) != VK_SUCCESS)
        return;
    target.clear(cmd, mango::math::float32x4{10.f / 255, 19.f / 255, 20.f / 255, 1});
    renderer.encode(cmd, {target.view(), extent, 0});
    constexpr size_t bytes = extent.width * extent.height * 4;
    struct Readback
    {
        Allocator &allocator;
        BufferAllocation buffer;
        ~Readback() { allocator.destroyBuffer(buffer); }
    } read{allocator,
           allocator.createBuffer(bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, MemoryUsage::Readback, true)};
    if (!read.buffer.mapped)
        return;
    VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &barrier, 0, nullptr, 0, nullptr);
    VkBufferImageCopy copy{};
    copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.imageExtent = {extent.width, extent.height, 1};
    vkCmdCopyImageToBuffer(cmd, target.image(), VK_IMAGE_LAYOUT_GENERAL, read.buffer.buffer, 1, &copy);
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &barrier, 0,
                         nullptr, 0, nullptr);
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &cmd;
    if (vkEndCommandBuffer(cmd) != VK_SUCCESS ||
        vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE) != VK_SUCCESS ||
        vkQueueWaitIdle(queue) != VK_SUCCESS)
        return;
    allocator.invalidate(read.buffer.allocation, 0, bytes);
    Surface pixels(extent.width, extent.height, Format(32, Format::UNORM, Format::RGBA, 8, 8, 8, 8),
                   extent.width * 4, read.buffer.mapped);
    title.footerCache.emplace(extent.width, extent.height, format());
    title.footerCache->blit(0, 0, pixels);
}
} // namespace neuro
