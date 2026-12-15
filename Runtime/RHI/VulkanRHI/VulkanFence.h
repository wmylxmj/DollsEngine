#pragma once

#include "VulkanAPI.h"

namespace DollsEngine
{
    class VulkanDevice;

    class VulkanFence {
    public:
        explicit VulkanFence(VulkanDevice& device) : m_device(device) {}

        VulkanFence(const VulkanFence&) = delete;
        VulkanFence& operator=(const VulkanFence&) = delete;
        VulkanFence(VulkanFence&&) = delete;
        VulkanFence& operator=(VulkanFence&&) = delete;

        bool Create(bool createSignaled = false);

        VkFence GetHandle() const { return m_fence; }

        bool IsSignaled();
        bool Wait(uint64_t timeout = UINT64_MAX);
        bool Reset();

    private:
        VulkanDevice& m_device;

        VkFence m_fence = VK_NULL_HANDLE;
        bool m_signaled = false;
    };
}
