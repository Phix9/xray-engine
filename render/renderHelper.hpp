#pragma once

#include <vulkan/vulkan.hpp>
#include <memory>

namespace XrayEngine
{
    inline uint32_t RoundUp(uint32_t value, uint32_t alignment)
    {
        uint32_t temp = value + alignment - static_cast<uint32_t>(1);
        return (temp - temp % alignment);
    }

    inline uint32_t FormatBytesPerPixel(vk::Format format)
    {
        switch (format)
        {
        case vk::Format::eR8Unorm:
        case vk::Format::eR8Srgb:
            return 1;
        case vk::Format::eR8G8Unorm:
        case vk::Format::eR8G8Srgb:
            return 2;
        case vk::Format::eR16G16B16A16Sfloat:
            return 8;
        case vk::Format::eR32Sfloat:
            return 4;
        case vk::Format::eR32G32Sfloat:
            return 8;
        case vk::Format::eR32G32B32Sfloat:
            return 12;
        case vk::Format::eR32G32B32A32Sfloat:
            return 16;
        case vk::Format::eR8G8B8A8Unorm:
        case vk::Format::eR8G8B8A8Srgb:
            return 4;
        default:
            return 4;
        }
    }
}