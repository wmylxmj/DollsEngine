#pragma once

#include "VulkanAPI.h"

#include <cstdint>

namespace DollsEngine
{
    class VulkanDevice;

    enum class VulkanSemaphoreFlags : uint8_t {
        None = 0,
        // 信号不由任何 VulkanSubmission 产生（如交换链 acquire 的信号量）
        SignaledOutsideSubmission = 1 << 0,
    };

    class VulkanSemaphore {
    public:
        VulkanSemaphore(VulkanDevice& device) : m_device(device) {}

        bool Create(VulkanSemaphoreFlags flags = VulkanSemaphoreFlags::None);
        VkSemaphore GetHandle() const { return m_semaphore; }

        bool IsSignaledOutsideSubmission() const { return HasFlag(VulkanSemaphoreFlags::SignaledOutsideSubmission); }

    protected:
        // 位掩码判断：多个 flag 可以共存
        bool HasFlag(VulkanSemaphoreFlags flag) const { return (static_cast<uint8_t>(m_flags) & static_cast<uint8_t>(flag)) != 0; }

        VulkanDevice& m_device;

        VkSemaphore m_semaphore = VK_NULL_HANDLE;
        VulkanSemaphoreFlags m_flags = VulkanSemaphoreFlags::None;
    };
}
