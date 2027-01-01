#pragma once

#include "VulkanAPI.h"

#include <atomic>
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

    // 命令队列类型：标识一条队列的用途，设备据此选择队列族。
    // 目前只有 Graphics / Compute；后续可能增加 Transfer，不设呈现队列。
    enum class VulkanCommandQueueType : uint8_t {
        Graphics,
        Compute,
    };

    // 载荷完成通知器：某条队列时间线上"某个载荷已完成"的 CPU 侧凭证，不持有任何 Vulkan 对象。
    // 一次性：signal 之后不再复用。
    // 【必须】只能用 std::make_shared 创建、由 std::shared_ptr 持有，不要用栈对象或裸指针。
    // Signal() 只是一次原子写，可在队列锁内原地调用。
    class VulkanPayloadCompletionNotifier : public std::enable_shared_from_this<VulkanPayloadCompletionNotifier> {
    public:
        bool IsComplete() const { return m_isComplete.load(std::memory_order_acquire); }
        // 是否已挂接到某个载荷：一次性，TryAttach 成功后为 true
        bool IsAttached() const { return m_isAttached.load(std::memory_order_acquire); }

    private:
        friend class VulkanQueue;

        // 一次性：重复挂接返回 false
        bool TryAttach();
        void Signal() { m_isComplete.store(true, std::memory_order_release); }

        std::atomic<bool> m_isComplete{ false };
        std::atomic<bool> m_isAttached{ false };

        // 调试 / 校验用
        VulkanQueue* m_queue = nullptr;
        uint64_t m_timelineValue = 0;
    };

    struct VulkanSubmissionPayload {
        VulkanQueue& queue;

        // 必须在设备级已提交信号注册表中命中（外部信号的除外）才会被提交
        std::vector<std::shared_ptr<VulkanSemaphore>> waitSemaphores;
        // 与 waitSemaphores 一一对应
        std::vector<VkPipelineStageFlags> waitStages;
        std::vector<VulkanCommandBuffer*> commandBuffers;
        // 提交成功后登记进设备级已提交信号注册表
        std::vector<std::shared_ptr<VulkanSemaphore>> signalSemaphores;

        // 本载荷信号的时间线值（围栏模拟）：提交时分配；空载荷取上一个值，跟随之前的工作完成
        uint64_t pendingTimelineValue = 0;
        // 本载荷的围栏：提交时取得，完成后归还；空载荷为 nullptr
        VulkanFence* pendingFence = nullptr;

        explicit VulkanSubmissionPayload(VulkanQueue& queue) : queue(queue) {}
    };

    // 二值信号量的"已提交信号"登记项：该信号由哪条队列的哪个载荷发出，
    // GPU 上何时真正信号由该队列的时间线决定（completed 值追上提交值时）
    struct VulkanBinarySemaphoreSignalInfo {
        uint64_t timelineValue = 0;
        VulkanQueue* queue = nullptr;
    };

    // 信号操作已提交（vkQueueSubmit 已成功返回）但尚未被等待方消费的二值信号量，
    // 由 VulkanDevice 持有并在各队列间共享。
    // 注意：登记只表示信号已提交到 GPU，不代表信号量此刻已处于信号状态
    using VulkanSubmittedBinarySemaphoreMap = std::unordered_map<VkSemaphore, VulkanBinarySemaphoreSignalInfo>;

    class VulkanQueue {
    public:
        // 队列类型在构造时确定、生命周期内不变：未 Initialize 的队列（如设备没有独立 compute 队列族）
        // 也能通过 GetQueueType() 报告正确的类型
        VulkanQueue(VulkanDevice& device, VulkanCommandQueueType type) : m_device(device), m_queueType(type) {}

        void Initialize(uint32_t queueFamilyIndex, uint32_t queueIndex);

        VulkanCommandQueueType GetQueueType() const { return m_queueType; }

        VkQueue GetHandle() const { return m_queue; }
        uint32_t GetQueueFamilyIndex() const { return m_queueFamilyIndex; }
        uint32_t GetQueueIndex() const { return m_queueIndex; }

        // 未 Initialize 时为 false（例如设备没有独立的 compute 队列族）
        bool IsValid() const { return m_queue != VK_NULL_HANDLE; }

        // 已提交到 GPU 的最后一个时间线值（不一定已完成）
        uint64_t GetLastSubmittedTimelineValue() const { return m_nextTimelineValue - 1; }
        uint64_t GetCompletedTimelineValue() const { return m_completedTimelineValue; }

        void EnqueuePayload(VulkanSubmissionPayload&& payload);

        // 提交队首起所有等待条件已满足的载荷，遇到第一个未满足的即停止；返回提交的载荷数量
        uint32_t SubmitQueuedPayloads(VulkanSubmittedBinarySemaphoreMap& submittedSignalSemaphores);

        // 处理已完成的载荷：队首围栏已信号即回收并推进 completed 值；返回完成的载荷数量。
        // 只轮询，不阻塞：阻塞等待由调度器用 PeekPendingCompletionFence + WaitForAnyFence 完成
        uint32_t ProcessCompletedSubmissions();

        // 队首待完成载荷的围栏（没有待完成载荷、或队首是空载荷时为 nullptr）
        VulkanFence* PeekPendingCompletionFence();

    private:
        bool CanSubmit(const VulkanSubmissionPayload& payload, const VulkanSubmittedBinarySemaphoreMap& submittedSignalSemaphores) const;
        void SubmitPayload(VulkanSubmissionPayload& payload, VulkanSubmittedBinarySemaphoreMap& submittedSignalSemaphores);
        void CompletePayload(VulkanSubmissionPayload& payload);

        VulkanDevice& m_device;

        // 构造时确定，无默认值：每条队列都必须显式声明自己的类型
        VulkanCommandQueueType m_queueType;

        VkQueue m_queue = VK_NULL_HANDLE;
        uint32_t m_queueFamilyIndex = 0;
        uint32_t m_queueIndex = 0;

        // 不支持时间线信号量时由围栏模拟
        uint64_t m_nextTimelineValue = 1;
        uint64_t m_completedTimelineValue = 0;

        // 保护两条队列与两个时间线值；叶子锁，内部可调用 FenceManager / CommandPool（各自有锁）
        std::mutex m_mutex;

        std::deque<VulkanSubmissionPayload> m_pendingSubmissions;
        std::deque<VulkanSubmissionPayload> m_pendingCompletions;
    };

    // 提交调度器：设备级的跨队列协调者，负责驱动提交与完成回收。
    //  - 持有设备级"已提交信号"注册表（VulkanSubmittedBinarySemaphoreMap），由各队列共享；
    //  - 提交泵：遍历各队列，提交所有等待条件已满足的载荷；
    //  - 完成泵：遍历各队列，回收已完成的载荷，并在队列锁外 signal 其上的载荷完成通知器；
    //  - 等待：协作式地驱动提交与完成两条队列，直到指定完成点完成或设备空闲。
    //
    // TODO: 目前只是空壳；队列列表、已提交信号注册表、提交与完成两把互斥量等成员与接口待后续补充。
    class VulkanSubmissionScheduler {
    public:
        VulkanSubmissionScheduler() = default;
        ~VulkanSubmissionScheduler() = default;

        VulkanSubmissionScheduler(const VulkanSubmissionScheduler&) = delete;
        VulkanSubmissionScheduler& operator=(const VulkanSubmissionScheduler&) = delete;
        VulkanSubmissionScheduler(VulkanSubmissionScheduler&&) = delete;
        VulkanSubmissionScheduler& operator=(VulkanSubmissionScheduler&&) = delete;
    };
}
