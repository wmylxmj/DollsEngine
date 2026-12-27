#pragma once

#include "VulkanAPI.h"

namespace  DollsEngine
{
    class VulkanDevice;
    class VulkanCommandPool;

    class VulkanCommandBuffer {
    public:
        VulkanCommandBuffer(VulkanDevice& device, VulkanCommandPool& commandPool);

        bool Create(VkCommandBufferLevel commandBufferLevel);
        VkCommandBuffer GetHandle() const { return m_commandBuffer; }

        VkCommandBufferLevel GetCommandBufferLevel() const { return m_commandBufferLevel; }

        // 归还命令池前调用：命令缓冲已在 GPU 上执行完，Reset 后可复用
        bool Reset();
        VulkanCommandPool& GetCommandPool() const { return m_commandPool; }

    private:
        VulkanDevice& m_device;
        VulkanCommandPool& m_commandPool;

        VkCommandBuffer m_commandBuffer = VK_NULL_HANDLE;
        VkCommandBufferLevel m_commandBufferLevel = VK_COMMAND_BUFFER_LEVEL_PRIMARY;


    };
}

