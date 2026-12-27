//
// Created by 13973 on 26-10-18.
//

#include "VulkanDevice.h"
#include "VulkanTexture.h"
#include "VulkanRHIUtilities.h"

namespace DollsEngine
{
    VulkanTexture::VulkanTexture(VulkanDevice& device)
        : m_device(device)
    {
    }

    VulkanTexture::~VulkanTexture()
    {
        // 外部 VkImage 不属于当前纹理，这里不销毁
        // VkImageView 相关逻辑后面再补
    }

    bool VulkanTexture::Create(VkImage image, const RHITextureCreateInfo& createInfo)
    {
        if (m_image != VK_NULL_HANDLE ||
            image == VK_NULL_HANDLE ||
            createInfo.width == 0 ||
            createInfo.height == 0 ||
            createInfo.sampleCount == 0 ||
            ConvertToVkFormat(createInfo.pixelFormat) == VK_FORMAT_UNDEFINED) {
            return false;
        }

        m_pixelFormat = createInfo.pixelFormat;
        m_width = createInfo.width;
        m_height = createInfo.height;
        m_sampleCount = createInfo.sampleCount;

        m_image = image;
        m_isImageOwner = false;
        return true;
    }

    VulkanTextureView *VulkanTexture::GetOrCreateTextureView(const VulkanTextureViewDescription &description)
    {
        if (m_image == VK_NULL_HANDLE) {
            return nullptr;
        }

        {
            std::shared_lock lock(m_textureViewCachesMutex);
            if (auto it = m_textureViewCaches.find(description); it != m_textureViewCaches.end()) {
                return it->second.get();
            }
        }

        std::unique_lock lock(m_textureViewCachesMutex);
        if (auto it = m_textureViewCaches.find(description); it != m_textureViewCaches.end()) {
            return it->second.get();
        }

        auto view = std::make_unique<VulkanTextureView>(m_device);
        if (!view->Create(m_image, description)) {
            return nullptr;
        }

        return m_textureViewCaches.emplace(description, std::move(view)).first->second.get();
    }
}
//
// Created by 13973 on 26-11-21.
//

#include "VulkanTextureView.h"

#include "VulkanDevice.h"

namespace DollsEngine
{
    VulkanTextureView::VulkanTextureView(VulkanDevice &device) :
        m_device(device)
    {

    }

    bool VulkanTextureView::Create(VkImage image, const VulkanTextureViewDescription &description)
    {
        if (image == VK_NULL_HANDLE ||
            description.viewType == VK_IMAGE_VIEW_TYPE_MAX_ENUM ||
            description.format == VK_FORMAT_UNDEFINED ||
            description.aspectMask == VK_IMAGE_ASPECT_NONE ||
            m_imageView != VK_NULL_HANDLE) {
            return false;
            }

        VkImageViewCreateInfo imageViewCreateInfo = {};
        imageViewCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        imageViewCreateInfo.image = image;
        imageViewCreateInfo.viewType = description.viewType;
        imageViewCreateInfo.format = description.format;
        imageViewCreateInfo.components = description.components;
        imageViewCreateInfo.subresourceRange.aspectMask = description.aspectMask;
        imageViewCreateInfo.subresourceRange.baseMipLevel = description.baseMipLevel;
        imageViewCreateInfo.subresourceRange.levelCount = description.mipLevelCount;
        imageViewCreateInfo.subresourceRange.baseArrayLayer = description.baseArrayLayer;
        imageViewCreateInfo.subresourceRange.layerCount = description.arrayLayerCount;

        VkImageView imageView = VK_NULL_HANDLE;
        if (vkCreateImageView(m_device.GetHandle(), &imageViewCreateInfo, nullptr, &imageView) != VK_SUCCESS) {
            return false;
        }

        m_image = image;
        m_imageView = imageView;
        return true;
    }
}