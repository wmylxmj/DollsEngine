#pragma once

#include "VulkanAPI.h"
#include "VulkanRenderPass.h"
#include "VulkanTextureView.h"
#include "../RHIRenderPass.h"
#include "../../Core/Hash/Hash.h"

#include <cstdint>
#include <memory>
#include <shared_mutex>
#include <unordered_map>
#include <vector>

namespace DollsEngine
{
    class VulkanDevice;
    class VulkanTexture;

    class VulkanFramebufferDescription
    {
    public:
        VulkanFramebufferDescription() = default;

        bool Initialize(const RHIRenderPassBeginInfo& renderPassBeginInfo, const VulkanRenderPassCompatibilityDescription& renderPassCompatibilityDescription);
        void Reset();

        const VulkanRenderPassCompatibilityDescription& GetRenderPassCompatibilityDescription() const { return m_renderPassCompatibilityDescription; }
        const std::vector<VkImage>& GetAttachmentImages() const { return m_attachmentImages; }
        const std::vector<VulkanTextureViewDescription>& GetAttachmentViewDescriptions() const { return m_attachmentViewDescriptions; }
        const std::vector<VulkanTexture*>& GetAttachmentTextures() const { return m_attachmentTextures; }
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

        // 以下成员是派生/借用数据，不参与 Hash/operator==。
        // VulkanTexture* 仅用于在 VulkanFramebuffer::Create 中现取/现建 view，
        // 本类不拥有纹理，其生命周期由 RHI / 交换链保证。
        std::vector<VulkanTexture*> m_attachmentTextures;
    };

    template<>
    struct Hash<VulkanFramebufferDescription>
    {
        // 只哈希附件图像和视图描述，不包含 VulkanTexture*：
        // VulkanTexture* 是用于创建 view 的借用句柄，纳入哈希会引入悬空指针风险，
        // 且同一 VkImage 可能由不同的纹理包装对象持有。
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

        // 以下成员是借用数据，不参与创建描述/哈希。
        // view 由 VulkanTexture 的 view 缓存持有，本类不负责销毁；
        // 必须保证 Framebuffer 先于对应纹理销毁。
        std::vector<VulkanTextureView*> m_attachmentTextureViews;
    };

    /**
     * VkFramebuffer 缓存
     *
     * key 使用 VulkanFramebufferDescription：它已经包含渲染通道兼容性、
     * 附件图像、视图描述和尺寸，足以唯一标识一个 VkFramebuffer。
     * 与 VulkanRenderPassCache 一样采用双重检查锁，允许多线程并发查找。
     */
    class VulkanFramebufferCache
    {
    public:
        explicit VulkanFramebufferCache(VulkanDevice& device);

        VulkanFramebufferCache(const VulkanFramebufferCache&) = delete;
        VulkanFramebufferCache& operator=(const VulkanFramebufferCache&) = delete;
        VulkanFramebufferCache(VulkanFramebufferCache&&) = delete;
        VulkanFramebufferCache& operator=(VulkanFramebufferCache&&) = delete;

        /**
         * 命中则返回缓存项，否则创建后插入。
         * 创建失败返回 nullptr，不插入失败项。
         * renderPass 必须与 description 中的兼容性描述一致。
         */
        VulkanFramebuffer* GetOrCreateFramebuffer(const VulkanFramebufferDescription& description, VkRenderPass renderPass);

    private:
        VulkanDevice& m_device;

        std::shared_mutex m_cacheMutex;
        std::unordered_map<VulkanFramebufferDescription, std::unique_ptr<VulkanFramebuffer>, Hash<VulkanFramebufferDescription>> m_framebufferCaches;
    };
}
