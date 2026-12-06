#pragma once

#include "RHITexture.h"

#include <cstdint>
#include <vector>

namespace DollsEngine
{
    enum class RHIAttachmentLoadOp {
        Load,
        Clear,
        DontCare,
    };

    enum class RHIAttachmentStoreOp {
        Store,
        DontCare,
    };

    struct RHIRenderingColorAttachmentInfo {
        RHITexture* pTexture = nullptr;
        RHITexture* pResolveTexture = nullptr;

        // 当前附件渲染的子资源范围
        uint32_t baseMipLevel = 0;
        uint32_t mipLevelCount = 1;      // Vulkan 下必须为 1
        uint32_t baseArrayLayer = 0;
        uint32_t arrayLayerCount = 1;

        RHIAttachmentLoadOp loadOp = RHIAttachmentLoadOp::DontCare;
        RHIAttachmentStoreOp storeOp = RHIAttachmentStoreOp::DontCare;

        float clearColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    };

    // 深度模板
    struct RHIRenderingDepthStencilAttachmentInfo {
        RHITexture* pTexture = nullptr;
        RHITexture* pResolveTexture = nullptr;

        // 当前附件渲染的子资源范围
        uint32_t baseMipLevel = 0;
        uint32_t mipLevelCount = 1;      // Vulkan 下必须为 1
        uint32_t baseArrayLayer = 0;
        uint32_t arrayLayerCount = 1;

        RHIAttachmentLoadOp depthLoadOp = RHIAttachmentLoadOp::DontCare;
        RHIAttachmentStoreOp depthStoreOp = RHIAttachmentStoreOp::DontCare;
        RHIAttachmentLoadOp stencilLoadOp = RHIAttachmentLoadOp::DontCare;
        RHIAttachmentStoreOp stencilStoreOp = RHIAttachmentStoreOp::DontCare;

        float clearDepth = 1.0f;
        uint32_t clearStencil = 0;
    };

    struct RHIRenderPassBeginInfo {
        std::vector<RHIRenderingColorAttachmentInfo> colorAttachmentInfos;
        RHIRenderingDepthStencilAttachmentInfo depthStencilAttachmentInfo;
    };
}
