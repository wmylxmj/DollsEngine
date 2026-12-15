//
// Created by 13973 on 26-11-19.
//

#include "VulkanFence.h"

#include "VulkanDevice.h"

namespace DollsEngine
{
    VulkanFence::VulkanFence(VulkanDevice& device) :
        m_device(device)
    {

    }

    bool VulkanFence::Create(bool createSignaled)
    {
        if (m_fence != VK_NULL_HANDLE) {
            return false;
        }

        VkFenceCreateInfo fenceCreateInfo = {};
        fenceCreateInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fenceCreateInfo.flags = createSignaled ? VK_FENCE_CREATE_SIGNALED_BIT : 0;

        if (vkCreateFence(m_device.GetHandle(), &fenceCreateInfo, nullptr, &m_fence) != VK_SUCCESS) {
            m_fence = VK_NULL_HANDLE;
            return false;
        }

        m_signaled = createSignaled;
        return true;
    }

    bool VulkanFence::IsSignaled()
    {
        if (m_fence == VK_NULL_HANDLE) {
            return false;
        }
        if (m_signaled) {
            return true;
        }

        const VkResult result = vkGetFenceStatus(m_device.GetHandle(), m_fence);
        if (result == VK_SUCCESS) {
            m_signaled = true;
            return true;
        }
        return false;
    }

    bool VulkanFence::Wait(uint64_t timeout)
    {
        if (m_fence == VK_NULL_HANDLE) {
            return false;
        }
        if (m_signaled) {
            return true;
        }

        const VkResult result = vkWaitForFences(m_device.GetHandle(), 1, &m_fence, VK_TRUE, timeout);
        if (result == VK_SUCCESS) {
            m_signaled = true;
            return true;
        }
        return false;
    }

    bool VulkanFence::Reset()
    {
        if (m_fence == VK_NULL_HANDLE) {
            return false;
        }
        if (!m_signaled) {
            return true;
        }

        if (vkResetFences(m_device.GetHandle(), 1, &m_fence) != VK_SUCCESS) {
            return false;
        }
        m_signaled = false;
        return true;
    }
}
