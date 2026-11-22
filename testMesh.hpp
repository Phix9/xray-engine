#pragma once

#include <render/renderData.hpp>

namespace XrayEngine
{
    inline const char *kMiyuMaterialNames[9] = {
        "LBS_Outline_Material",   // 0
        "Miyu_Head",              // 1
        "Miyu_Body",              // 2
        "Miyu_Cloth",             // 3
        "Miyu_Hair",              // 4
        "Miyu_Hair_LBS_Outline",  // 5
        "Miyu_Misc",              // 6
        "Miyu_Weapon",            // 7
        "Ground",                 // 8
    };

    inline constexpr int kMiyuMeshMaterialIndex[34] = {
        0, 1, 2, 0, 3, 0, 4, 5, 4, 0,
        3, 0, 4, 0, 1, 0, 6, 0, 3, 0,
        3, 0, 3, 0, 3, 0, 3, 0, 6, 0,
        7, 8, 0, 6,
    };

    static void GenerateRenderEntities(std::vector<RenderEntity> &renderEntities)
    {
        renderEntities.clear();

        constexpr int kMeshCount = 34;
        renderEntities.reserve(kMeshCount);

        for (int meshIndex = 0; meshIndex < kMeshCount; meshIndex++)
        {
            RenderEntity entity;
            entity.meshIndex = meshIndex;
            entity.materialReference = kMiyuMaterialNames[kMiyuMeshMaterialIndex[meshIndex]];
            entity.modelMatrix = glm::mat4(1.0f);
            renderEntities.push_back(std::move(entity));
        }
    }
}