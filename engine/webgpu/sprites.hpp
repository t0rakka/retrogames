#pragma once
#include <webgpu/webgpu_cpp.h>
#include "../canvas.hpp"
#include <string>
#include <engine_shaders.hpp>

namespace engine::webgpu
{
template<class Canvas>
std::string shaderDimensions()
{
    return "const spriteWidth = "+std::to_string(Canvas::width)+";\n"
           "const spriteHeight = "+std::to_string(Canvas::height)+";\n"
           "const spriteField = "+std::to_string(Canvas::field)+";\n";
}

inline void upload(const auto& scene,const wgpu::Queue& queue,const wgpu::Buffer& buffer)
{
    scene.upload([&](size_t offset,const void* data,size_t bytes) {
        queue.WriteBuffer(buffer,offset,data,bytes);
    });
}
}
