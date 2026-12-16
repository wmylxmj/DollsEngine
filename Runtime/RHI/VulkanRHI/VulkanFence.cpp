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
        if (!IsValid()) {
            return false;
        }
        if (m_signaled) {
            return true;
        }

        if (vkGetFenceStatus(m_device.GetHandle(), m_fence) == VK_SUCCESS) {
            m_signaled = true;
            return true;
        }
        return false;
    }

    bool VulkanFence::Wait(uint64_t timeout)
    {
        if (!IsValid()) {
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
        if (!IsValid()) {
            return false;
        }

        if (vkResetFences(m_device.GetHandle(), 1, &m_fence) != VK_SUCCESS) {
            return false;
        }
        m_signaled = false;
        return true;
    }

    bool VulkanFence::WaitAndReset(uint64_t timeout)
    {
        if (!Wait(timeout)) {
            return false;
        }
        return Reset();
    }

    VulkanFenceManager::VulkanFenceManager(VulkanDevice& device) :
        m_device(device)
    {
    }

    VulkanFence* VulkanFenceManager::AcquireFence(bool createSignaled)
    {
        if (!createSignaled) {
            std::lock_guard<std::mutex> lockGuard(m_mutex);
            if (!m_freeFences.empty()) {
                VulkanFence* pFence = m_freeFences.front();
                m_freeFences.pop();
                return pFence;
            }
        }
        return CreateFence(createSignaled);
    }

    void VulkanFenceManager::ReleaseFence(VulkanFence*& pFence)
    {
        if (pFence == nullptr) {
            return;
        }
        if (!pFence->Reset()) {
            return;
        }

        VulkanFence* pReleasedFence = pFence;
        pFence = nullptr;

        std::lock_guard<std::mutex> lockGuard(m_mutex);
        m_freeFences.push(pReleasedFence);
    }

    bool VulkanFenceManager::WaitAndReleaseFence(VulkanFence*& pFence, uint64_t timeout)
    {
        if (pFence == nullptr) {
            return false;
        }
        if (!pFence->Wait(timeout)) {
            return false;
        }
        if (!pFence->Reset()) {
            return false;
        }

        VulkanFence* pReleasedFence = pFence;
        pFence = nullptr;

        std::lock_guard<std::mutex> lockGuard(m_mutex);
        m_freeFences.push(pReleasedFence);
        return true;
    }

    bool VulkanFenceManager::IsFenceSignaled(VulkanFence* pFence)
    {
        if (pFence == nullptr) {
            return false;
        }
        return pFence->IsSignaled();
    }

    bool VulkanFenceManager::WaitForFence(VulkanFence* pFence, uint64_t timeout)
    {
        if (pFence == nullptr) {
            return false;
        }
        return pFence->Wait(timeout);
    }

    bool VulkanFenceManager::WaitForAnyFence(std::span<VulkanFence*> fences, uint64_t timeout)
    {
        std::vector<VulkanFence*> fenceList;
        std::vector<VkFence> fenceHandles;
        fenceList.reserve(fences.size());
        fenceHandles.reserve(fences.size());

        for (VulkanFence* pFence : fences) {
            if (pFence == nullptr) {
                return false;
            }
            fenceList.push_back(pFence);
            fenceHandles.push_back(pFence->GetHandle());
        }

        if (fenceHandles.empty()) {
            return false;
        }

        const VkResult result = vkWaitForFences(
            m_device.GetHandle(),
            static_cast<uint32_t>(fenceHandles.size()),
            fenceHandles.data(),
            VK_FALSE,
            timeout
        );
        if (result != VK_SUCCESS) {
            return false;
        }

        // Refresh the logical state of each fence (at least one has signaled)
        for (VulkanFence* pFence : fenceList) {
            pFence->IsSignaled();
        }
        return true;
    }

    bool VulkanFenceManager::ResetFence(VulkanFence* pFence)
    {
        if (pFence == nullptr) {
            return false;
        }
        return pFence->Reset();
    }

    VulkanFence* VulkanFenceManager::CreateFence(bool createSignaled)
    {
        std::unique_ptr<VulkanFence> pNewFence = std::make_unique<VulkanFence>(m_device);
        if (!pNewFence->Create(createSignaled)) {
            return nullptr;
        }

        VulkanFence* pFence = pNewFence.get();
        {
            std::lock_guard<std::mutex> lockGuard(m_mutex);
            m_fencePool.push_back(std::move(pNewFence));
        }
        return pFence;
    }
}
