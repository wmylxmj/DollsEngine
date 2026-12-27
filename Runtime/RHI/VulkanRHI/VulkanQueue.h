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

    struct VulkanSubmission {
        VulkanQueue& queue;

        std::vector<std::shared_ptr<VulkanSemaphore>> waitSemaphores;
        std::vector<VkPipelineStageFlags> waitStages;
        std::vector<VulkanCommandBuffer*> commandBuffers;
        std::vector<std::shared_ptr<VulkanSemaphore>> signalSemaphores;

        // 等待的时间线信号量值：不支持时间线信号量时为 Fence 模拟的逻辑值
        uint64_t pendingTimelineSemaphoreValue = 0;
        // 等待的围栏：不支持时间线信号量时用于等待 GPU 完成
        VulkanFence* pendingFence = nullptr;

        explicit VulkanSubmission(VulkanQueue& queue) : queue(queue) {}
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

        std::deque<VulkanSubmission> m_pendingSubmissions;
        std::deque<VulkanSubmission> m_pendingCompletions;
    };
}


