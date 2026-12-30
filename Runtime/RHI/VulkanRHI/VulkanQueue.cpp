#include "VulkanQueue.h"

#include "VulkanCommandBuffer.h"
#include "VulkanCommandPool.h"
#include "VulkanDevice.h"
#include "VulkanFence.h"
#include "VulkanSemaphore.h"

#include <cassert>

namespace DollsEngine
{
    bool VulkanSubmissionCompletionPoint::TryAttach()
    {
        bool expected = false;
        return m_isAttached.compare_exchange_strong(expected, true, std::memory_order_acq_rel);
    }

    void VulkanQueue::Initialize(uint32_t queueFamilyIndex, uint32_t queueIndex)
    {
        m_queueFamilyIndex = queueFamilyIndex;
        m_queueIndex = queueIndex;

        vkGetDeviceQueue(m_device.GetHandle(), m_queueFamilyIndex, m_queueIndex, &m_queue);
    }

    void VulkanQueue::EnqueueSubmission(VulkanSubmission&& submission)
    {
        assert(&submission.queue == this);

        std::lock_guard<std::mutex> lockGuard(m_mutex);
        m_pendingSubmissions.push_back(std::move(submission));
    }

    bool VulkanQueue::CanSubmit(const VulkanSubmission& submission, const VulkanSubmittedBinarySemaphoreMap& submittedSignalSemaphores) const
    {
        assert(submission.waitSemaphores.size() == submission.waitStages.size());

        for (const std::shared_ptr<VulkanSemaphore>& pWaitSemaphore : submission.waitSemaphores) {
            if (pWaitSemaphore->IsSignaledOutsideSubmission()) {
                continue;
            }
            if (!submittedSignalSemaphores.contains(pWaitSemaphore->GetHandle())) {
                return false;
            }
        }
        return true;
    }

    uint32_t VulkanQueue::SubmitPendingSubmissions(VulkanSubmittedBinarySemaphoreMap& submittedSignalSemaphores)
    {
        std::lock_guard<std::mutex> lockGuard(m_mutex);

        uint32_t numSubmitted = 0;
        while (!m_pendingSubmissions.empty()) {
            VulkanSubmission& submission = m_pendingSubmissions.front();

            // 队首未满足即停止：后面的提交即使条件满足也必须等它
            if (!CanSubmit(submission, submittedSignalSemaphores)) {
                break;
            }

            // 等待的信号量已被本提交消费，从注册表移除
            for (const std::shared_ptr<VulkanSemaphore>& pWaitSemaphore : submission.waitSemaphores) {
                if (!pWaitSemaphore->IsSignaledOutsideSubmission()) {
                    submittedSignalSemaphores.erase(pWaitSemaphore->GetHandle());
                }
            }

            SubmitSubmission(submission, submittedSignalSemaphores);

            m_pendingCompletions.push_back(std::move(submission));
            m_pendingSubmissions.pop_front();
            ++numSubmitted;
        }

        return numSubmitted;
    }

    void VulkanQueue::SubmitSubmission(VulkanSubmission& submission, VulkanSubmittedBinarySemaphoreMap& submittedSignalSemaphores)
    {
        // 空提交：没有任何 GPU 工作，不占围栏，值取上一个，跟随之前的工作完成
        if (submission.waitSemaphores.empty() &&
            submission.commandBuffers.empty() &&
            submission.signalSemaphores.empty()) {
            submission.pendingSubmissionTimelineValue = m_nextSubmissionTimelineValue - 1;
            submission.pendingFence = nullptr;
            return;
        }

        std::vector<VkSemaphore> waitSemaphoreHandles;
        waitSemaphoreHandles.reserve(submission.waitSemaphores.size());
        for (const std::shared_ptr<VulkanSemaphore>& pWaitSemaphore : submission.waitSemaphores) {
            waitSemaphoreHandles.push_back(pWaitSemaphore->GetHandle());
        }

        std::vector<VkCommandBuffer> commandBufferHandles;
        commandBufferHandles.reserve(submission.commandBuffers.size());
        for (VulkanCommandBuffer* pCommandBuffer : submission.commandBuffers) {
            assert(pCommandBuffer->GetCommandPool().GetQueueFamilyIndex() == m_queueFamilyIndex);
            commandBufferHandles.push_back(pCommandBuffer->GetHandle());
        }

        std::vector<VkSemaphore> signalSemaphoreHandles;
        signalSemaphoreHandles.reserve(submission.signalSemaphores.size());
        for (const std::shared_ptr<VulkanSemaphore>& pSignalSemaphore : submission.signalSemaphores) {
            signalSemaphoreHandles.push_back(pSignalSemaphore->GetHandle());
        }

        VkSubmitInfo submitInfo = {};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.waitSemaphoreCount = static_cast<uint32_t>(waitSemaphoreHandles.size());
        submitInfo.pWaitSemaphores = waitSemaphoreHandles.data();
        submitInfo.pWaitDstStageMask = submission.waitStages.data();
        submitInfo.commandBufferCount = static_cast<uint32_t>(commandBufferHandles.size());
        submitInfo.pCommandBuffers = commandBufferHandles.data();
        submitInfo.signalSemaphoreCount = static_cast<uint32_t>(signalSemaphoreHandles.size());
        submitInfo.pSignalSemaphores = signalSemaphoreHandles.data();

        // 围栏模拟时间线信号量：一次 vkQueueSubmit 只能带一个围栏，所以每个提交单独提交
        submission.pendingSubmissionTimelineValue = m_nextSubmissionTimelineValue;
        submission.pendingFence = m_device.GetFenceManager().AcquireFence();
        assert(submission.pendingFence != nullptr);

        if (vkQueueSubmit(m_queue, 1, &submitInfo, submission.pendingFence->GetHandle()) != VK_SUCCESS) {
            // 提交失败：不登记 signal（否则等待方永远等不到、队首永久阻塞），归还围栏，
            // 降级为跟随之前的工作完成
            m_device.GetFenceManager().ReleaseFence(submission.pendingFence);
            submission.pendingSubmissionTimelineValue = m_nextSubmissionTimelineValue - 1;
            assert(false && "vkQueueSubmit failed");
            return;
        }

        // 登记本次信号：等待这些信号量的其他队列的提交，从现在起可以提交
        for (const std::shared_ptr<VulkanSemaphore>& pSignalSemaphore : submission.signalSemaphores) {
            submittedSignalSemaphores[pSignalSemaphore->GetHandle()] = { submission.pendingSubmissionTimelineValue, this };
        }

        ++m_nextSubmissionTimelineValue;
    }

    uint32_t VulkanQueue::ProcessCompletedSubmissions(uint64_t timeout)
    {
        std::lock_guard<std::mutex> lockGuard(m_mutex);

        uint32_t numCompleted = 0;
        uint64_t waitTimeout = timeout;
        bool bCompleted = false;
        do {
            bCompleted = false;
            if (m_pendingCompletions.empty()) {
                break;
            }

            VulkanSubmission& submission = m_pendingCompletions.front();

            if (submission.pendingFence == nullptr) {
                // 空提交 / 提交失败的提交没有围栏：能成为队首说明之前的工作都已完成
                assert(submission.pendingSubmissionTimelineValue <= m_completedSubmissionTimelineValue);
                bCompleted = true;
            }
            else {
                bCompleted = (waitTimeout == 0) ?
                    m_device.GetFenceManager().IsFenceSignaled(submission.pendingFence) :
                    m_device.GetFenceManager().WaitForFence(submission.pendingFence, waitTimeout);
                // 只在队首阻塞一次，后续提交只轮询
                waitTimeout = 0;

                if (bCompleted) {
                    // 同一队列的提交按序完成，completed 值只会向前推进
                    assert(m_completedSubmissionTimelineValue < submission.pendingSubmissionTimelineValue);
                    m_completedSubmissionTimelineValue = submission.pendingSubmissionTimelineValue;
                }
            }

            if (bCompleted) {
                CompleteSubmission(submission);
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

    void VulkanQueue::CompleteSubmission(VulkanSubmission& submission)
    {
        // 命令缓冲已在 GPU 上执行完：Reset 后归还其所属命令池
        for (VulkanCommandBuffer* pCommandBuffer : submission.commandBuffers) {
            pCommandBuffer->Reset();
            pCommandBuffer->GetCommandPool().ReleaseCommandBuffer(pCommandBuffer);
        }
        submission.commandBuffers.clear();

        // 围栏归还 FenceManager（内部 Reset 并回收，调用后指针置空）
        if (submission.pendingFence != nullptr) {
            m_device.GetFenceManager().ReleaseFence(submission.pendingFence);
        }

        // 释放对信号量的引用（句柄销毁留给之后的延迟删除队列）
        submission.waitSemaphores.clear();
        submission.waitStages.clear();
        submission.signalSemaphores.clear();
    }
}
