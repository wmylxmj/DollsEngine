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
        const std::vector<VkImageView>& GetAttachmentImageViews() const { return m_attachmentImageViews; }
        const std::vector<VulkanTextureViewDescription>& GetAttachmentViewDescriptions() const { return m_attachmentViewDescriptions; }
        size_t GetAttachmentCount() const { return m_attachmentImages.size(); }
        uint32_t GetWidth() const { return m_width; }
        uint32_t GetHeight() const { return m_height; }
        uint32_t GetLayers() const { return m_attachmentViewDescriptions.empty() ? 1 : m_attachmentViewDescriptions.front().arrayLayerCount; }

        bool IsValid() const;
        bool operator==(const VulkanFramebufferDescription& other) const;

    private:
        VulkanRenderPassCompatibilityDescription m_renderPassCompatibilityDescription;

        // 以下成员参与 Hash/operator==
        // 两个 vector 一一对应，顺序与 RenderPass 附件顺序一致
        std::vector<VkImage> m_attachmentImages;
        std::vector<VulkanTextureViewDescription> m_attachmentViewDescriptions;

        uint32_t m_width = 0;
        uint32_t m_height = 0;

        // 以下成员是派生数据，不参与 Hash/operator==。
        // VkImageView 由 (VkImage, VulkanTextureViewDescription) 通过 VulkanTexture
        // 的 view 缓存得到，同一对输入必然对应同一个 view。
        // 本类只借用该句柄，不负责创建和销毁。
        std::vector<VkImageView> m_attachmentImageViews;
    };

    template<>
    struct Hash<VulkanFramebufferDescription>
    {
        // 只哈希附件图像和视图描述，不包含 VkImageView：
        // VkImageView 是由二者派生出的缓存句柄，纳入哈希会让 key 随视图重建而变化。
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

        VulkanFramebuffer(const VulkanFramebuffer&) = delete;
        VulkanFramebuffer& operator=(const VulkanFramebuffer&) = delete;
        VulkanFramebuffer(VulkanFramebuffer&&) = delete;
        VulkanFramebuffer& operator=(VulkanFramebuffer&&) = delete;

        bool Create(const VulkanFramebufferDescription& description, VkRenderPass renderPass);

        VkFramebuffer GetHandle() const { return m_framebuffer; }

    private:
        VulkanDevice& m_device;

        VkFramebuffer m_framebuffer = VK_NULL_HANDLE;


    };
}
