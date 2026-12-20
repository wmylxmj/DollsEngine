//
// Created by 13973 on 26-11-14.
//

#include "VulkanRHIUtilities.h"

namespace DollsEngine
{
    VkFormat ConvertToVkFormat(const RHIPixelFormat format)
    {
        switch (format) {
            case RHIPixelFormat::B8G8R8A8_UNORM:
                return VK_FORMAT_B8G8R8A8_UNORM;
            case RHIPixelFormat::D24_UNORM_S8_UINT:
                return VK_FORMAT_D24_UNORM_S8_UINT;
            default:
                return VK_FORMAT_UNDEFINED;
        }
    }

    VkAttachmentLoadOp ConvertToVkAttachmentLoadOp(RHIAttachmentLoadOp loadOp)
    {
        switch (loadOp) {
            case RHIAttachmentLoadOp::Load:
                return VK_ATTACHMENT_LOAD_OP_LOAD;
            case RHIAttachmentLoadOp::Clear:
                return VK_ATTACHMENT_LOAD_OP_CLEAR;
            default:
                return VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        }
    }

    VkAttachmentStoreOp ConvertToVkAttachmentStoreOp(RHIAttachmentStoreOp storeOp)
    {
        switch (storeOp) {
            case RHIAttachmentStoreOp::Store:
                return VK_ATTACHMENT_STORE_OP_STORE;
            default:
                return VK_ATTACHMENT_STORE_OP_DONT_CARE;
        }
    }

    VkImageAspectFlags GetDepthStencilAspectMask(const VkFormat format)
    {
        switch (format) {
            case VK_FORMAT_D16_UNORM:
            case VK_FORMAT_D32_SFLOAT:
                return VK_IMAGE_ASPECT_DEPTH_BIT;
            case VK_FORMAT_D16_UNORM_S8_UINT:
            case VK_FORMAT_D24_UNORM_S8_UINT:
            case VK_FORMAT_D32_SFLOAT_S8_UINT:
                return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
            default:
                return VK_IMAGE_ASPECT_DEPTH_BIT;
        }
    }
}