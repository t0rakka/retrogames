#pragma once
#include <mango/vulkan/vulkan.hpp>
#include <cstring>
#include "../canvas.hpp"

namespace engine::vulkan
{
inline void upload(const auto& scene,void* mapped,bool planes=true)
{
    scene.upload([&](size_t offset,const void* data,size_t bytes) {
        std::memcpy(static_cast<char*>(mapped)+offset,data,bytes);
    },planes);
}
}
