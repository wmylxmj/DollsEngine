#pragma once

#include "VulkanAPI.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>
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

        // 必须在设备级已信号注册表中命中（外部信号的除外）才会被提交
        std::vector<std::shared_ptr<VulkanSemaphore>> waitSemaphores;
        // 与 waitSemaphores 一一对应
        std::vector<VkPipelineStageFlags> waitStages;
        std::vector<VulkanCommandBuffer*> commandBuffers;
        // 提交成功后登记进设备级已信号注册表
        std::vector<std::shared_ptr<VulkanSemaphore>> signalSemaphores;

        // 本提交信号的逻辑时间线值（围栏模拟）：提交时分配；空提交取上一个值，跟随之前的工作完成
        uint64_t pendingTimelineSemaphoreValue = 0;
        // 本提交的围栏：提交时取得，完成后归还；空提交为 nullptr
        VulkanFence* pendingFence = nullptr;

        explicit VulkanSubmission(VulkanQueue& queue) : queue(queue) {}
    };

    // 二值信号量的"已信号"登记项：该信号由哪条队列的哪个逻辑时间线值信号
    struct VulkanBinarySemaphoreSignalInfo {
        uint64_t timelineValue = 0;
        VulkanQueue* queue = nullptr;
    };

    // 已信号但尚未被消费的二值信号量，由 VulkanDevice 持有并在各队列间共享
    using VulkanSignaledBinarySemaphoreMap = std::unordered_map<VkSemaphore, VulkanBinarySemaphoreSignalInfo>;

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

        // 保护两条队列与两个时间线值；叶子锁，内部可调用 FenceManager / CommandPool（各自有锁）
        std::mutex m_mutex;

        std::deque<VulkanSubmission> m_pendingSubmissions;
        std::deque<VulkanSubmission> m_pendingCompletions;
    };
}


