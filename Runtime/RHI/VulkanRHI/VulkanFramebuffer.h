#pragma once

#include "VulkanAPI.h"
#include "VulkanRenderPass.h"
#include "VulkanTextureView.h"
#include "../RHIRenderPass.h"
#include "../../Core/Hash/Hash.h"

#include <cstdint>
#include <vector>

namespace DollsEngine
{
    class VulkanDevice;

    class VulkanFramebufferDescription
    {
    public:
        VulkanFramebufferDescription() = default;

        bool Initialize(const RHIRenderPassBeginInfo& renderPassBeginInfo, const VulkanRenderPassCompatibilityDescription& renderPassCompatibilityDescription);
        void Reset();

        const VulkanRenderPassCompatibilityDescription& GetRenderPassCompatibilityDescription() const { return m_renderPassCompatibilityDescription; }
        const std::vector<VkImage>& GetAttachmentImages() const { return m_attachmentImages; }
        const std::vector<VulkanTextureViewDescription>& GetAttachmentViewDescriptions() const { return m_attachmentViewDescriptions; }
        size_t GetAttachmentCount() const { return m_attachmentImages.size(); }
        uint32_t GetWidth() const { return m_width; }
        uint32_t GetHeight() const { return m_height; }
        uint32_t GetLayers() const { return m_attachmentViewDescriptions.empty() ? 1 : m_attachmentViewDescriptions.front().arrayLayerCount; }

        bool IsValid() const;
        bool operator==(const VulkanFramebufferDescription& other) const;

    private:
        VulkanRenderPassCompatibilityDescription m_renderPassCompatibilityDescription;

        // 两个 vector 一一对应，顺序与 RenderPass 附件顺序一致
        std::vector<VkImage> m_attachmentImages;
        std::vector<VulkanTextureViewDescription> m_attachmentViewDescriptions;

        uint32_t m_width = 0;
        uint32_t m_height = 0;
    };

    template<>
    struct Hash<VulkanFramebufferDescription>
    {
        size_t operator()(const VulkanFramebufferDescription& description) const
        {
            size_t seed = Hash<VulkanRenderPassCompatibilityDescription>{}(
                description.GetRenderPassCompatibilityDescription());

            const std::vector<VkImage>& attachmentImages = description.GetAttachmentImages();
            const std::vector<VulkanTextureViewDescription>& attachmentViewDescriptions = description.GetAttachmentViewDescriptions();

            for (size_t index = 0; index < attachmentImages.size(); ++index) {
                HashCombine(seed, attachmentImages[index]);
                HashCombine(seed, Hash<VulkanTextureViewDescription>{}(attachmentViewDescriptions[index]));
            }

            HashCombine(seed, description.GetWidth());
            HashCombine(seed, description.GetHeight());

            return seed;
        }
    };

    class VulkanFramebuffer {
    public:
        explicit VulkanFramebuffer(VulkanDevice& device);

        VkFramebuffer GetHandle() const { return m_framebuffer; }

    private:
        VulkanDevice& m_device;

        VkFramebuffer m_framebuffer = VK_NULL_HANDLE;


    };
}
