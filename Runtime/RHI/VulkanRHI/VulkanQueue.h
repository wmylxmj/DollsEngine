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

    // 提交完成点：某条队列时间线上"某个提交已完成"这一个点的 CPU 侧凭证。
    // 本身不持有任何 Vulkan 对象（没有 fence / semaphore / event），
    // 由 VulkanQueue::CompleteSubmission 在队列锁内置位。
    //
    // 一次性：只代表一个时间线点，signal 之后不再复用。
    //
    // 【必须使用引用计数】：只能用 std::make_shared 创建、由 std::shared_ptr 持有，
    // 不要用栈对象或裸指针 —— 提交（VulkanSubmission）、队列、调度器、调用方都会各持一份引用。
    //
    // 当前只有原子完成标志：Signal() 只是一次原子写，不执行任何外部代码，
    // 因此可以在队列锁内原地调用。需要"完成后自动执行"时再引入回调（届时必须移到锁外）。
    class VulkanSubmissionCompletionPoint : public std::enable_shared_from_this<VulkanSubmissionCompletionPoint> {
    public:
        VulkanSubmissionCompletionPoint() = default;
        ~VulkanSubmissionCompletionPoint() = default;

        VulkanSubmissionCompletionPoint(const VulkanSubmissionCompletionPoint&) = delete;
        VulkanSubmissionCompletionPoint& operator=(const VulkanSubmissionCompletionPoint&) = delete;
        VulkanSubmissionCompletionPoint(VulkanSubmissionCompletionPoint&&) = delete;
        VulkanSubmissionCompletionPoint& operator=(VulkanSubmissionCompletionPoint&&) = delete;

        // 对应提交在 GPU 上执行完（由 VulkanQueue::CompleteSubmission 置位，只置一次）
        bool IsComplete() const { return m_isComplete.load(std::memory_order_acquire); }

    private:
        friend class VulkanQueue;

        // 挂接到某个提交：保证一次性，返回 false 表示已被挂接过
        bool TryAttach();
        // 置位完成：只生效一次；不执行任何外部代码，队列锁内可调用
        void Signal() { m_isComplete.store(true, std::memory_order_release); }

        // 是否已完成：对应提交在 GPU 上执行完，只置一次
        std::atomic<bool> m_isComplete{ false };
        // 是否已挂接到某个提交：保证一次性，防止同一个完成点被挂到两个提交上
        std::atomic<bool> m_isAttached{ false };

        // 挂接时记录（调试 / 校验用）
        VulkanQueue* m_queue = nullptr;
        uint64_t m_submissionTimelineValue = 0;
    };

    struct VulkanSubmission {
        VulkanQueue& queue;

        // 必须在设备级已提交信号注册表中命中（外部信号的除外）才会被提交
        std::vector<std::shared_ptr<VulkanSemaphore>> waitSemaphores;
        // 与 waitSemaphores 一一对应
        std::vector<VkPipelineStageFlags> waitStages;
        std::vector<VulkanCommandBuffer*> commandBuffers;
        // 提交成功后登记进设备级已提交信号注册表
        std::vector<std::shared_ptr<VulkanSemaphore>> signalSemaphores;

        // 本提交信号的提交时间线值（围栏模拟）：提交时分配；空提交取上一个值，跟随之前的工作完成
        uint64_t pendingSubmissionTimelineValue = 0;
        // 本提交的围栏：提交时取得，完成后归还；空提交为 nullptr
        VulkanFence* pendingFence = nullptr;

        explicit VulkanSubmission(VulkanQueue& queue) : queue(queue) {}
    };

    // 二值信号量的"已提交信号"登记项：该信号由哪条队列的哪个提交发出，
    // GPU 上何时真正信号由该队列的提交时间线决定（completed 值追上提交值时）
    struct VulkanBinarySemaphoreSignalInfo {
        uint64_t submissionTimelineValue = 0;
        VulkanQueue* queue = nullptr;
    };

    // 信号操作已提交（vkQueueSubmit 已成功返回）但尚未被等待方消费的二值信号量，
    // 由 VulkanDevice 持有并在各队列间共享。
    // 注意：登记只表示信号已提交到 GPU，不代表信号量此刻已处于信号状态
    using VulkanSubmittedBinarySemaphoreMap = std::unordered_map<VkSemaphore, VulkanBinarySemaphoreSignalInfo>;

    class VulkanQueue {
    public:
        VulkanQueue(VulkanDevice& device) : m_device(device) {}

        void Initialize(uint32_t queueFamilyIndex, uint32_t queueIndex);

        VkQueue GetHandle() const { return m_queue; }
        uint32_t GetQueueFamilyIndex() const { return m_queueFamilyIndex; }
        uint32_t GetQueueIndex() const { return m_queueIndex; }
        // 未 Initialize 时为 false（例如设备没有独立的 compute 队列族）
        bool IsValid() const { return m_queue != VK_NULL_HANDLE; }

        // 已提交到 GPU 的最后一个提交时间线值（不一定已完成）
        uint64_t GetLastSubmittedSubmissionTimelineValue() const { return m_nextSubmissionTimelineValue - 1; }
        uint64_t GetCompletedSubmissionTimelineValue() const { return m_completedSubmissionTimelineValue; }

        void EnqueueSubmission(VulkanSubmission&& submission);

        // 提交队首起所有等待条件已满足的提交，遇到第一个未满足的即停止；返回提交的提交数量
        uint32_t SubmitPendingSubmissions(VulkanSubmittedBinarySemaphoreMap& submittedSignalSemaphores);

        // 处理已完成的提交：队首围栏已信号即回收并推进 completed 值；返回完成的提交数量。
        // timeout == 0 只轮询；> 0 时最多阻塞等待队首围栏 timeout 纳秒（只阻塞一次）
        uint32_t ProcessCompletedSubmissions(uint64_t timeout = 0);

        // 队首待完成提交的围栏（没有待完成提交、或队首是空提交时为 nullptr）
        VulkanFence* PeekPendingCompletionFence();

    private:
        bool CanSubmit(const VulkanSubmission& submission, const VulkanSubmittedBinarySemaphoreMap& submittedSignalSemaphores) const;
        void SubmitSubmission(VulkanSubmission& submission, VulkanSubmittedBinarySemaphoreMap& submittedSignalSemaphores);
        void CompleteSubmission(VulkanSubmission& submission);

        VulkanDevice& m_device;

        VkQueue m_queue = VK_NULL_HANDLE;
        uint32_t m_queueFamilyIndex = 0;
        uint32_t m_queueIndex = 0;

        // 不支持时间线信号量时由围栏模拟
        uint64_t m_nextSubmissionTimelineValue = 1;
        uint64_t m_completedSubmissionTimelineValue = 0;

        // 保护两条队列与两个提交时间线值；叶子锁，内部可调用 FenceManager / CommandPool（各自有锁）
        std::mutex m_mutex;

        std::deque<VulkanSubmission> m_pendingSubmissions;
        std::deque<VulkanSubmission> m_pendingCompletions;
    };

    // 提交调度器：设备级的跨队列协调者，负责驱动提交与完成回收。
    //  - 持有设备级"已提交信号"注册表（VulkanSubmittedBinarySemaphoreMap），由各队列共享；
    //  - 提交泵：遍历各队列，提交所有等待条件已满足的提交；
    //  - 完成泵：遍历各队列，回收已完成的提交，并在队列锁外 signal 其上的提交完成点；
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
