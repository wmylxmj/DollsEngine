#pragma once

#include "VulkanAPI.h"

#include <cstdint>
#include <memory>
#include <vector>
#include <deque>

namespace DollsEngine
{
    class VulkanDevice;
    class VulkanFence;
    class VulkanSemaphore;
    class VulkanCommandBuffer;
    class VulkanQueue;

    class VulkanSubmission {
    public:

    private:
        VulkanQueue& m_queue;

        std::vector<std::shared_ptr<VulkanSemaphore>> m_waitSemaphores;
        std::vector<VkPipelineStageFlags> m_waitStages;
        std::vector<VulkanCommandBuffer*> m_commandBuffers;
        std::vector<std::shared_ptr<VulkanSemaphore>> m_signalSemaphores;

        // 等待的时间线信号量值：不支持时间线信号量时为 Fence 模拟的逻辑值
        uint64_t m_pendingTimelineSemaphoreValue = 0;
        // 等待的围栏：不支持时间线信号量时用于等待 GPU 完成
        VulkanFence* m_pendingFence = nullptr;
    };

    class VulkanQueue {
    public:
        VulkanQueue(VulkanDevice& device) : m_device(device) {}

        void Initialize(uint32_t queueFamilyIndex, uint32_t queueIndex);

        VkQueue GetHandle() const { return m_queue; }
        uint32_t GetQueueFamilyIndex() const { return m_queueFamilyIndex; }
        uint32_t GetQueueIndex() const { return m_queueIndex; }

        uint64_t GetCompletedTimelineSemaphoreValue() const { return m_completedTimelineSemaphoreValue; }

        uint32_t ProcessCompletedSubmissions();

    private:
        VulkanDevice& m_device;

        VkQueue m_queue;
        uint32_t m_queueFamilyIndex;
        uint32_t m_queueIndex;

        // 不支持时间线信号量时由围栏模拟
        uint64_t m_nextTimelineSemaphoreValue = 1;
        uint64_t m_completedTimelineSemaphoreValue = 0;

        // 等待完成
        std::deque<VulkanSubmission> m_pendingCompletions;
    };
}


