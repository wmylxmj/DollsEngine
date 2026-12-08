//
// Created by 13973 on 26-10-31.
//

#include "VulkanFramebuffer.h"

#include "VulkanDevice.h"
#include "VulkanRHIUtils.h"
#include "VulkanTexture.h"

#include <algorithm>

namespace DollsEngine
{
    bool VulkanFramebufferDescription::Initialize(
        const RHIRenderPassBeginInfo& renderPassBeginInfo,
        const VulkanRenderPassCompatibilityDescription& renderPassCompatibilityDescription)
    {
        Reset();

        m_renderPassCompatibilityDescription = renderPassCompatibilityDescription;

        auto appendAttachment = [this](
            RHITexture* pTexture,
            uint32_t baseMipLevel,
            uint32_t baseArrayLayer,
            uint32_t arrayLayerCount,
            VkImageAspectFlags aspectMask) -> bool
        {
            if (pTexture == nullptr) {
                return true;
            }

            auto* pVulkanTexture = static_cast<VulkanTexture*>(pTexture);
            if (pVulkanTexture->GetImage() == VK_NULL_HANDLE || arrayLayerCount == 0) {
                return false;
            }

            // Framebuffer 尺寸取当前 mip 的尺寸，而不是纹理的 mip 0 尺寸
            const uint32_t mipWidth = std::max(1u, pTexture->GetWidth() >> baseMipLevel);
            const uint32_t mipHeight = std::max(1u, pTexture->GetHeight() >> baseMipLevel);

            if (m_attachmentImages.empty()) {
                m_width = mipWidth;
                m_height = mipHeight;
            }
            else if (m_width != mipWidth || m_height != mipHeight) {
                return false;
            }

            // 所有附件的层数必须一致
            if (!m_attachmentViewDescriptions.empty() &&
                m_attachmentViewDescriptions.front().arrayLayerCount != arrayLayerCount) {
                return false;
            }

            VulkanTextureViewDescription viewDescription = {};
            viewDescription.viewType = VK_IMAGE_VIEW_TYPE_2D;
            viewDescription.format = ConvertToVkFormat(pTexture->GetPixelFormat());
            viewDescription.components = {};
            viewDescription.aspectMask = aspectMask;
            viewDescription.baseMipLevel = baseMipLevel;
            viewDescription.mipLevelCount = 1;
            viewDescription.baseArrayLayer = baseArrayLayer;
            viewDescription.arrayLayerCount = arrayLayerCount;

            VulkanTextureView* pView = pVulkanTexture->GetOrCreateTextureView(viewDescription);
            if (pView == nullptr) {
                return false;
            }

            m_attachmentImages.push_back(pVulkanTexture->GetImage());
            m_attachmentImageViews.push_back(pView->GetHandle());
            m_attachmentViewDescriptions.push_back(viewDescription);
            return true;
        };

        // 附件顺序必须与 VulkanRenderPassDescription::Initialize 保持一致
        for (const auto& colorAttachmentInfo : renderPassBeginInfo.colorAttachmentInfos)
        {
            if (!appendAttachment(
                    colorAttachmentInfo.pTexture,
                    colorAttachmentInfo.baseMipLevel,
                    colorAttachmentInfo.baseArrayLayer,
                    colorAttachmentInfo.arrayLayerCount,
                    VK_IMAGE_ASPECT_COLOR_BIT)) {
                return false;
            }

            if (colorAttachmentInfo.pTexture != nullptr &&
                colorAttachmentInfo.pTexture->GetSampleCount() > 1 &&
                colorAttachmentInfo.pResolveTexture != nullptr) {
                if (!appendAttachment(
                        colorAttachmentInfo.pResolveTexture,
                        colorAttachmentInfo.baseMipLevel,
                        colorAttachmentInfo.baseArrayLayer,
                        colorAttachmentInfo.arrayLayerCount,
                        VK_IMAGE_ASPECT_COLOR_BIT)) {
                    return false;
                }
            }
        }

        const RHIRenderingDepthStencilAttachmentInfo& depthStencilAttachmentInfo = renderPassBeginInfo.depthStencilAttachmentInfo;
        if (depthStencilAttachmentInfo.pTexture != nullptr) {
            const VkImageAspectFlags aspectMask =
                GetDepthStencilAspectMask(ConvertToVkFormat(depthStencilAttachmentInfo.pTexture->GetPixelFormat()));

            if (!appendAttachment(
                    depthStencilAttachmentInfo.pTexture,
                    depthStencilAttachmentInfo.baseMipLevel,
                    depthStencilAttachmentInfo.baseArrayLayer,
                    depthStencilAttachmentInfo.arrayLayerCount,
                    aspectMask)) {
                return false;
            }

            if (depthStencilAttachmentInfo.pTexture->GetSampleCount() > 1 &&
                depthStencilAttachmentInfo.pResolveTexture != nullptr) {
                if (!appendAttachment(
                        depthStencilAttachmentInfo.pResolveTexture,
                        depthStencilAttachmentInfo.baseMipLevel,
                        depthStencilAttachmentInfo.baseArrayLayer,
                        depthStencilAttachmentInfo.arrayLayerCount,
                        aspectMask)) {
                    return false;
                }
            }
        }

        return IsValid();
    }

    void VulkanFramebufferDescription::Reset()
    {
        m_renderPassCompatibilityDescription = {};
        m_attachmentImages.clear();
        m_attachmentViewDescriptions.clear();
        m_width = 0;
        m_height = 0;
        m_attachmentImageViews.clear();
    }

    bool VulkanFramebufferDescription::IsValid() const
    {
        return !m_attachmentImages.empty() &&
               m_attachmentImages.size() == m_attachmentImageViews.size() &&
               m_attachmentImages.size() == m_attachmentViewDescriptions.size() &&
               m_width > 0 &&
               m_height > 0 &&
               m_renderPassCompatibilityDescription.GetAttachmentCount() == m_attachmentImages.size();
    }

    bool VulkanFramebufferDescription::operator==(
        const VulkanFramebufferDescription& other) const
    {
        // VkImageView 是派生数据，这里只比较来源数据。
        return m_renderPassCompatibilityDescription == other.m_renderPassCompatibilityDescription &&
               m_attachmentImages == other.m_attachmentImages &&
               m_attachmentViewDescriptions == other.m_attachmentViewDescriptions &&
               m_width == other.m_width &&
               m_height == other.m_height;
    }

    VulkanFramebuffer::VulkanFramebuffer(VulkanDevice& device) : m_device(device)
    {

    }

    bool VulkanFramebuffer::Create(const VulkanFramebufferDescription &description, VkRenderPass renderPass)
    {
        if (m_framebuffer != VK_NULL_HANDLE ||
            renderPass == VK_NULL_HANDLE ||
            !description.IsValid()) {
            return false;
        }

        const std::vector<VkImageView>& attachmentImageViews = description.GetAttachmentImageViews();

        // 附件顺序必须与 RenderPass 附件顺序完全一致
        if (attachmentImageViews.empty() ||
            attachmentImageViews.size() != description.GetRenderPassCompatibilityDescription().GetAttachmentCount()) {
            return false;
        }

        for (VkImageView imageView : attachmentImageViews) {
            if (imageView == VK_NULL_HANDLE) {
                return false;
            }
        }

        const uint32_t layers = description.GetLayers();
        if (layers == 0 || layers == VK_REMAINING_ARRAY_LAYERS) {
            return false;
        }

        VkFramebufferCreateInfo framebufferCreateInfo = {};
        framebufferCreateInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferCreateInfo.renderPass = renderPass;
        framebufferCreateInfo.attachmentCount = static_cast<uint32_t>(attachmentImageViews.size());
        framebufferCreateInfo.pAttachments = attachmentImageViews.data();
        framebufferCreateInfo.width = description.GetWidth();
        framebufferCreateInfo.height = description.GetHeight();
        framebufferCreateInfo.layers = layers;

        if (vkCreateFramebuffer(m_device.GetHandle(), &framebufferCreateInfo, nullptr, &m_framebuffer) != VK_SUCCESS) {
            m_framebuffer = VK_NULL_HANDLE;
            return false;
        }

        return true;
    }
}
