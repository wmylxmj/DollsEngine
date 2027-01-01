#include "VulkanQueue.h"

#include "VulkanCommandBuffer.h"
#include "VulkanCommandPool.h"
#include "VulkanDevice.h"
#include "VulkanFence.h"
#include "VulkanSemaphore.h"

#include <cassert>

namespace DollsEngine
{
    bool VulkanPayloadCompletionNotifier::TryAttach()
    {
        bool expected = false;
        return m_isAttached.compare_exchange_strong(expected, true, std::memory_order_acq_rel);
    }

    bool VulkanPayloadCompletionNotifier::RegisterCompletionPoint(const std::shared_ptr<VulkanCompletionPoint>& pPoint)
    {
        bool bAlreadyComplete = false;
        {
            std::lock_guard<std::mutex> lockGuard(m_mutex);
            if (m_isComplete.load(std::memory_order_acquire)) {
                bAlreadyComplete = true;            // 已完成：不入列表，调用方立即减一
            }
            else {
                m_registeredCompletionPoints.push_back(pPoint);
            }
        }
        return bAlreadyComplete;
    }

    void VulkanPayloadCompletionNotifier::Complete()
    {
        std::vector<std::shared_ptr<VulkanCompletionPoint>> completionPoints;
        {
            std::lock_guard<std::mutex> lockGuard(m_mutex);
            if (m_isComplete.exchange(true, std::memory_order_acq_rel)) {
                return;                             // 幂等
            }
            completionPoints.swap(m_registeredCompletionPoints);   // 置标志与取列表必须同锁
        }

        // 锁外减一：Decrement 只做原子操作，不占用本通知器的锁
        for (const std::shared_ptr<VulkanCompletionPoint>& pPoint : completionPoints) {
            pPoint->Decrement();
        }
    }

    void VulkanCompletionPoint::BindNotifiers(std::vector<std::shared_ptr<VulkanPayloadCompletionNotifier>> notifiers)
    {
        // 只能绑定一次：重复绑定会让计数与注册次数对不上
        assert(!m_notifiersBound && "完成点只能绑定一次");
        m_notifiersBound = true;

        // 计数先定为 N，再逐个注册：注册时已完成的当场减一；
        // 每次 RegisterCompletionPoint 恰好贡献一次减一，总数恒为 N，不会提前归零
        m_pendingNotifierCount.store(static_cast<uint32_t>(notifiers.size()), std::memory_order_release);

        // 通知器保存本对象的强引用：必须已经由 shared_ptr 持有
        const std::shared_ptr<VulkanCompletionPoint> pSelf = shared_from_this();

        for (const std::shared_ptr<VulkanPayloadCompletionNotifier>& pNotifier : notifiers) {
            assert(pNotifier);
            if (pNotifier->RegisterCompletionPoint(pSelf)) {
                Decrement();
            }
        }

        // 空集合：没有通知器会触发，绑定即完成
        if (m_pendingNotifierCount.load(std::memory_order_acquire) == 0) {
            m_isComplete.store(true, std::memory_order_release);
        }
    }

    void VulkanCompletionPoint::Decrement()
    {
        const uint32_t previous = m_pendingNotifierCount.fetch_sub(1, std::memory_order_acq_rel);
        assert(previous > 0);
        if (previous == 1) {
            m_isComplete.store(true, std::memory_order_release);
        }
    }

    void VulkanQueue::Initialize(uint32_t queueFamilyIndex, uint32_t queueIndex)
    {
        m_queueFamilyIndex = queueFamilyIndex;
        m_queueIndex = queueIndex;

        vkGetDeviceQueue(m_device.GetHandle(), m_queueFamilyIndex, m_queueIndex, &m_queue);
    }

    void VulkanQueue::EnqueuePayload(VulkanSubmissionPayload&& payload)
    {
        assert(&payload.queue == this);

        // 一次性挂接：失败说明同一个通知器被两条载荷共用
        if (payload.completionNotifier) {
            assert(payload.completionNotifier->TryAttach() && "通知器只能挂接到一条载荷");
        }

        std::lock_guard<std::mutex> lockGuard(m_mutex);
        m_pendingSubmissions.push_back(std::move(payload));
    }

    bool VulkanQueue::CanSubmit(const VulkanSubmissionPayload& payload, const VulkanSubmittedBinarySemaphoreMap& submittedSignalSemaphores) const
    {
        assert(payload.waitSemaphores.size() == payload.waitStages.size());

        for (const std::shared_ptr<VulkanSemaphore>& pWaitSemaphore : payload.waitSemaphores) {
            if (pWaitSemaphore->IsSignaledOutsideSubmission()) {
                continue;
            }
            if (!submittedSignalSemaphores.contains(pWaitSemaphore->GetHandle())) {
                return false;
            }
        }
        return true;
    }

    uint32_t VulkanQueue::SubmitQueuedPayloads(VulkanSubmittedBinarySemaphoreMap& submittedSignalSemaphores)
    {
        std::lock_guard<std::mutex> lockGuard(m_mutex);

        uint32_t numSubmitted = 0;
        while (!m_pendingSubmissions.empty()) {
            VulkanSubmissionPayload& payload = m_pendingSubmissions.front();

            // 队首未满足即停止：后面的载荷即使条件满足也必须等它
            if (!CanSubmit(payload, submittedSignalSemaphores)) {
                break;
            }

            // 等待的信号量已被本载荷消费，从注册表移除
            for (const std::shared_ptr<VulkanSemaphore>& pWaitSemaphore : payload.waitSemaphores) {
                if (!pWaitSemaphore->IsSignaledOutsideSubmission()) {
                    submittedSignalSemaphores.erase(pWaitSemaphore->GetHandle());
                }
            }

            SubmitPayload(payload, submittedSignalSemaphores);

            m_pendingCompletions.push_back(std::move(payload));
            m_pendingSubmissions.pop_front();
            ++numSubmitted;
        }

        return numSubmitted;
    }

    void VulkanQueue::SubmitPayload(VulkanSubmissionPayload& payload, VulkanSubmittedBinarySemaphoreMap& submittedSignalSemaphores)
    {
        // 空载荷：没有任何 GPU 工作，不占围栏，值取上一个，跟随之前的工作完成
        if (payload.waitSemaphores.empty() &&
            payload.commandBuffers.empty() &&
            payload.signalSemaphores.empty()) {
            payload.pendingTimelineValue = m_nextTimelineValue - 1;
            payload.pendingFence = nullptr;
            return;
        }

        std::vector<VkSemaphore> waitSemaphoreHandles;
        waitSemaphoreHandles.reserve(payload.waitSemaphores.size());
        for (const std::shared_ptr<VulkanSemaphore>& pWaitSemaphore : payload.waitSemaphores) {
            waitSemaphoreHandles.push_back(pWaitSemaphore->GetHandle());
        }

        std::vector<VkCommandBuffer> commandBufferHandles;
        commandBufferHandles.reserve(payload.commandBuffers.size());
        for (VulkanCommandBuffer* pCommandBuffer : payload.commandBuffers) {
            assert(pCommandBuffer->GetCommandPool().GetQueueFamilyIndex() == m_queueFamilyIndex);
            commandBufferHandles.push_back(pCommandBuffer->GetHandle());
        }

        std::vector<VkSemaphore> signalSemaphoreHandles;
        signalSemaphoreHandles.reserve(payload.signalSemaphores.size());
        for (const std::shared_ptr<VulkanSemaphore>& pSignalSemaphore : payload.signalSemaphores) {
            signalSemaphoreHandles.push_back(pSignalSemaphore->GetHandle());
        }

        VkSubmitInfo submitInfo = {};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.waitSemaphoreCount = static_cast<uint32_t>(waitSemaphoreHandles.size());
        submitInfo.pWaitSemaphores = waitSemaphoreHandles.data();
        submitInfo.pWaitDstStageMask = payload.waitStages.data();
        submitInfo.commandBufferCount = static_cast<uint32_t>(commandBufferHandles.size());
        submitInfo.pCommandBuffers = commandBufferHandles.data();
        submitInfo.signalSemaphoreCount = static_cast<uint32_t>(signalSemaphoreHandles.size());
        submitInfo.pSignalSemaphores = signalSemaphoreHandles.data();

        // 围栏模拟时间线信号量：一次 vkQueueSubmit 只能带一个围栏，所以每个载荷单独提交
        payload.pendingTimelineValue = m_nextTimelineValue;
        payload.pendingFence = m_device.GetFenceManager().AcquireFence();
        assert(payload.pendingFence != nullptr);

        if (vkQueueSubmit(m_queue, 1, &submitInfo, payload.pendingFence->GetHandle()) != VK_SUCCESS) {
            // 提交失败：不登记 signal（否则等待方永远等不到、队首永久阻塞），归还围栏，
            // 降级为跟随之前的工作完成
            m_device.GetFenceManager().ReleaseFence(payload.pendingFence);
            payload.pendingTimelineValue = m_nextTimelineValue - 1;
            assert(false && "vkQueueSubmit failed");
            return;
        }

        // 登记本次信号：等待这些信号量的其他队列的载荷，从现在起可以提交
        for (const std::shared_ptr<VulkanSemaphore>& pSignalSemaphore : payload.signalSemaphores) {
            submittedSignalSemaphores[pSignalSemaphore->GetHandle()] = { payload.pendingTimelineValue, this };
        }

        ++m_nextTimelineValue;
    }

    uint32_t VulkanQueue::ProcessCompletedPayloads()
    {
        std::lock_guard<std::mutex> lockGuard(m_mutex);

        uint32_t numCompleted = 0;
        bool bCompleted = false;
        do {
            bCompleted = false;
            if (m_pendingCompletions.empty()) {
                break;
            }

            VulkanSubmissionPayload& payload = m_pendingCompletions.front();

            if (payload.pendingFence == nullptr) {
                // 空载荷 / 提交失败的载荷没有围栏：能成为队首说明之前的工作都已完成
                assert(payload.pendingTimelineValue <= m_completedTimelineValue);
                bCompleted = true;
            }
            else {
                // 只轮询，不阻塞：阻塞等待由调度器用 PeekPendingCompletionFence + WaitForAnyFence 完成
                bCompleted = m_device.GetFenceManager().IsFenceSignaled(payload.pendingFence);

                if (bCompleted) {
                    // 同一队列的载荷按序完成，completed 值只会向前推进
                    assert(m_completedTimelineValue < payload.pendingTimelineValue);
                    m_completedTimelineValue = payload.pendingTimelineValue;
                }
            }

            if (bCompleted) {
                CompletePayload(payload);
                m_pendingCompletions.pop_front();
                ++numCompleted;
            }
        } while (bCompleted);

        return numCompleted;
    }

    VulkanFence* VulkanQueue::PeekPendingCompletionFence()
    {
        std::lock_guard<std::mutex> lockGuard(m_mutex);

        if (m_pendingCompletions.empty()) {
            return nullptr;
        }
        return m_pendingCompletions.front().pendingFence;
    }

    void VulkanQueue::CompletePayload(VulkanSubmissionPayload& payload)
    {
        // 命令缓冲已在 GPU 上执行完：Reset 后归还其所属命令池
        for (VulkanCommandBuffer* pCommandBuffer : payload.commandBuffers) {
            pCommandBuffer->Reset();
            pCommandBuffer->GetCommandPool().ReleaseCommandBuffer(pCommandBuffer);
        }
        payload.commandBuffers.clear();

        // 围栏归还 FenceManager（内部 Reset 并回收，调用后指针置空）
        if (payload.pendingFence != nullptr) {
            m_device.GetFenceManager().ReleaseFence(payload.pendingFence);
        }

        // 释放对信号量的引用（句柄销毁留给之后的延迟删除队列）
        payload.waitSemaphores.clear();
        payload.waitStages.clear();
        payload.signalSemaphores.clear();
    }
}
