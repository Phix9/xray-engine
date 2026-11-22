#pragma once

#include <iostream>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <vulkan/vulkan.hpp>
#include <shaderc/shaderc.hpp>

namespace XrayEngine
{
    class ShaderModule
    {
    public:
        using Bytes = std::vector<uint32_t>;

        Bytes bytes;
        vk::ShaderModule shaderModule;

        static Bytes CompileShader(const std::string& shaderCode, shaderc_shader_kind shaderKind, const std::string& fileName = "shader.glsl")
        {
            shaderc::Compiler compiler;
            if (!compiler.IsValid())
            {
                throw std::runtime_error("Failed to create shaderc compiler instance");
            }

            shaderc::CompileOptions options;
            options.SetTargetEnvironment(shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_1);
            options.SetTargetSpirv(shaderc_spirv_version_1_3);

            const shaderc::SpvCompilationResult result = compiler.CompileGlslToSpv(
                shaderCode.data(), shaderCode.size(), shaderKind, fileName.c_str(), "main", options);

            if (result.GetCompilationStatus() != shaderc_compilation_status_success)
            {
                throw std::runtime_error(std::string("Shader compilation failed (") + fileName + "): " + result.GetErrorMessage());
            }

            return Bytes(result.cbegin(), result.cend());
        }
    };
}