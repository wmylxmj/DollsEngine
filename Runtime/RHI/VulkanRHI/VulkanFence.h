#pragma once

#include "VulkanAPI.h"

#include <memory>
#include <mutex>
#include <queue>
#include <span>
#include <vector>

namespace DollsEngine
{
    class VulkanDevice;

    class VulkanFence {
    public:
        explicit VulkanFence(VulkanDevice& device);

        VulkanFence(const VulkanFence&) = delete;
        VulkanFence& operator=(const VulkanFence&) = delete;
        VulkanFence(VulkanFence&&) = delete;
        VulkanFence& operator=(VulkanFence&&) = delete;

        bool Create(bool createSignaled = false);

        VkFence GetHandle() const { return m_fence; }
        bool IsValid() const { return m_fence != VK_NULL_HANDLE; }

        bool IsSignaled();
        bool Wait(uint64_t timeout = UINT64_MAX);
        bool Reset();
        bool WaitAndReset(uint64_t timeout = UINT64_MAX);

    private:
        VulkanDevice& m_device;

        VkFence m_fence = VK_NULL_HANDLE;
        bool m_signaled = false;
    };

    class VulkanFenceManager {
    public:
        explicit VulkanFenceManager(VulkanDevice& device);

        VulkanFenceManager(const VulkanFenceManager&) = delete;
        VulkanFenceManager& operator=(const VulkanFenceManager&) = delete;
        VulkanFenceManager(VulkanFenceManager&&) = delete;
        VulkanFenceManager& operator=(VulkanFenceManager&&) = delete;

        // Thread-safe: shared pool state is protected by m_mutex.
        VulkanFence* AcquireFence(bool createSignaled = false);

        // Caller must ensure the fence is idle (signaled or not submitted); reset before recycling.
        void ReleaseFence(VulkanFence*& pFence);

        // On success, reset and recycle; keeps the caller's pointer on timeout or error.
        bool WaitAndReleaseFence(VulkanFence*& pFence, uint64_t timeout = UINT64_MAX);

        // Not thread-safe: operates directly on the caller-provided fence without locking.
        bool IsFenceSignaled(VulkanFence* pFence);
        bool WaitForFence(VulkanFence* pFence, uint64_t timeout = UINT64_MAX);
        bool WaitForAnyFence(std::span<VulkanFence*> fences, uint64_t timeout = UINT64_MAX);
        bool ResetFence(VulkanFence* pFence);

    private:
        // Thread-safe: pool insertion is protected by m_mutex.
        VulkanFence* CreateFence(bool createSignaled);

        VulkanDevice& m_device;

        std::mutex m_mutex;

        // Destruction deferred: fencePool owns all created fences; lifecycle to be handled with Deinit later.
        std::vector<std::unique_ptr<VulkanFence>> m_fencePool;
        std::queue<VulkanFence*> m_freeFences;
    };
}