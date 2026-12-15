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

        VulkanFence* AcquireFence(bool createSignaled = false);

        bool IsFenceSignaled(VulkanFence* pFence);
        bool WaitForFence(VulkanFence* pFence, uint64_t timeout = UINT64_MAX);
        bool WaitForAnyFence(std::span<VulkanFence*> fences, uint64_t timeout = UINT64_MAX);
        bool ResetFence(VulkanFence* pFence);

        // 调用方需保证围栏空闲（已 signal 或未提交），会先 reset 再回收。
        void ReleaseFence(VulkanFence*& pFence);

        // 等待成功后才 reset 并回收；超时/出错时保留调用方指针。
        bool WaitAndReleaseFence(VulkanFence*& pFence, uint64_t timeout = UINT64_MAX);

    private:
        VulkanFence* CreateFence(bool createSignaled);

        VulkanDevice& m_device;

        std::mutex m_mutex;

        // 暂时不做销毁：fencePool 持有所有创建过的围栏，生命周期后续和 Deinit 一起处理。
        std::vector<std::unique_ptr<VulkanFence>> m_fencePool;
        std::queue<VulkanFence*> m_freeFences;
    };
}