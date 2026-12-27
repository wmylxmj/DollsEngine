//
// Created by 13973 on 26-10-11.
//

#include "VulkanCommandBuffer.h"

#include "VulkanDevice.h"
#include "VulkanCommandPool.h"

namespace DollsEngine
{
    VulkanCommandBuffer::VulkanCommandBuffer(VulkanDevice &device, VulkanCommandPool &commandPool) :
        m_device(device),
        m_commandPool(commandPool)
    {

    }

    bool VulkanCommandBuffer::Create(VkCommandBufferLevel commandBufferLevel)
    {
        m_commandBufferLevel = commandBufferLevel;

        VkCommandBufferAllocateInfo allocateInfo = {};
        allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocateInfo.commandPool = m_commandPool.GetHandle();
        allocateInfo.level = commandBufferLevel;
        allocateInfo.commandBufferCount = 1;

        if (vkAllocateCommandBuffers(m_device.GetHandle(), &allocateInfo, &m_commandBuffer) != VK_SUCCESS)
        {
            return false;
        }

        return true;
    }

    bool VulkanCommandBuffer::Reset()
    {
        if (m_commandBuffer == VK_NULL_HANDLE) {
            return false;
        }

        return vkResetCommandBuffer(m_commandBuffer, 0) == VK_SUCCESS;
    }


}
