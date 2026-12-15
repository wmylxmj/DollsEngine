#pragma once

#include "VulkanAPI.h"
#include "VulkanCommandBuffer.h"

#include <mutex>
#include <vector>
#include <memory>
#include <queue>
#include <unordered_map>

namespace DollsEngine
{
    class VulkanDevice;

    class VulkanCommandPool {
    public:
        VulkanCommandPool(VulkanDevice& device);

        bool Create(uint32_t queueFamilyIndex);
        VkCommandPool GetHandle() const { return m_commandPool; }

        VulkanCommandBuffer* AcquireCommandBuffer(VkCommandBufferLevel commandBufferLevel);
        void ReleaseCommandBuffer(VulkanCommandBuffer *pCommandBuffer);

        uint32_t GetQueueFamilyIndex() const { return m_queueFamilyIndex; }

    private:
        VulkanDevice& m_device;

        VkCommandPool m_commandPool;
        uint32_t m_queueFamilyIndex;

        std::mutex m_mutex;
        std::unordered_map<VkCommandBufferLevel, std::vector<std::unique_ptr<VulkanCommandBuffer>>> m_commandBuffers;
        std::unordered_map<VkCommandBufferLevel, std::queue<VulkanCommandBuffer*>> m_availableCommandBuffers;
    };

    class VulkanCommandPoolManager {
    public:
        explicit VulkanCommandPoolManager(VulkanDevice& device);

        VulkanCommandPoolManager(const VulkanCommandPoolManager&) = delete;
        VulkanCommandPoolManager& operator=(const VulkanCommandPoolManager&) = delete;
        VulkanCommandPoolManager(VulkanCommandPoolManager&&) = delete;
        VulkanCommandPoolManager& operator=(VulkanCommandPoolManager&&) = delete;

        VulkanCommandPool* AcquireCommandPool(uint32_t queueFamilyIndex);
        void ReleaseCommandPool(VulkanCommandPool* pCommandPool);

    private:
        VulkanDevice& m_device;

        std::mutex m_commandPoolMutex;
        std::unordered_map<uint32_t, std::vector<std::unique_ptr<VulkanCommandPool>>> m_commandPools;
        std::unordered_map<uint32_t, std::queue<VulkanCommandPool*>> m_availableCommandPools;
    };
}