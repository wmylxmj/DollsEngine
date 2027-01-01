#include "VulkanDevice.h"

#include <cstring>
#include <optional>

namespace DollsEngine
{
    VulkanDevice::VulkanDevice() :
        m_graphicsQueue(*this, VulkanCommandQueueType::Graphics),
        m_computeQueue(*this, VulkanCommandQueueType::Compute),
        m_commandPoolManager(*this),
        m_fenceManager(*this),
        m_renderPassCache(*this),
        m_framebufferCache(*this) {}

    bool VulkanDevice::Create(VulkanPhysicalDevice physicalDevice)
    {
        m_physicalDevice = physicalDevice;

        VkDeviceCreateInfo deviceCreateInfo = {};
        deviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;

        VkPhysicalDeviceFeatures physicalDeviceFeatures = {};
        deviceCreateInfo.pEnabledFeatures = &physicalDeviceFeatures;

        deviceCreateInfo.enabledLayerCount = 0;
        deviceCreateInfo.ppEnabledLayerNames = nullptr;

        FlagExtensionsSupported(nullptr);
        m_supportedExtensions.clear();
        for (const auto& preferredExtension : m_preferredExtensions) {
            if (preferredExtension.first) {
                m_supportedExtensions.push_back(preferredExtension.second);
            }
        }
        deviceCreateInfo.enabledExtensionCount = static_cast<uint32_t>(m_supportedExtensions.size());
        deviceCreateInfo.ppEnabledExtensionNames = m_supportedExtensions.data();

        std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;


        uint32_t queueFamilyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(m_physicalDevice.GetHandle(), &queueFamilyCount, nullptr);

        std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(m_physicalDevice.GetHandle(), &queueFamilyCount, queueFamilies.data());

        std::optional<uint32_t> graphicsQueueFamilyIndex;
        std::optional<uint32_t> computeQueueFamilyIndex;

        for (uint32_t i = 0; i < queueFamilyCount; ++i) {
            const auto& queueFamily = queueFamilies[i];
            if (queueFamily.queueFlags & VK_QUEUE_GRAPHICS_BIT) {
                if (!graphicsQueueFamilyIndex.has_value()) {
                    graphicsQueueFamilyIndex = i;
                }
            }
            if (queueFamily.queueFlags & VK_QUEUE_COMPUTE_BIT) {
                if (!computeQueueFamilyIndex.has_value() &&
                    graphicsQueueFamilyIndex != i) {
                    computeQueueFamilyIndex = i;
                }
            }

            if (graphicsQueueFamilyIndex == i || computeQueueFamilyIndex == i) {
                float queuePriority = 1.0f;

                VkDeviceQueueCreateInfo queueCreateInfo{};
                queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
                queueCreateInfo.queueFamilyIndex = i;
                queueCreateInfo.queueCount = 1;
                queueCreateInfo.pQueuePriorities = &queuePriority;
                queueCreateInfos.push_back(queueCreateInfo);
            }
        }

        if (!graphicsQueueFamilyIndex.has_value()) {
            return false;
        }

        deviceCreateInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size());
        deviceCreateInfo.pQueueCreateInfos = queueCreateInfos.data();

        if (vkCreateDevice(m_physicalDevice.GetHandle(), &deviceCreateInfo, nullptr, &m_device) != VK_SUCCESS) {
            return false;
        }
        volkLoadDevice(m_device);

        m_graphicsQueue.Initialize(graphicsQueueFamilyIndex.value(), 0);
        if (computeQueueFamilyIndex.has_value()) {
            m_computeQueue.Initialize(computeQueueFamilyIndex.value(), 0);
        }

        return true;
    }

    VulkanQueue* VulkanDevice::GetCommandQueue(VulkanCommandQueueType type)
    {
        switch (type) {
        case VulkanCommandQueueType::Graphics:
            return &m_graphicsQueue;
        case VulkanCommandQueueType::Compute:
            return &m_computeQueue;
        default:
            // 设备没有这种类型的命令队列
            return nullptr;
        }
    }

    std::vector<std::pair<VulkanCommandQueueType, VulkanQueue*>> VulkanDevice::GetValidCommandQueues()
    {
        std::vector<std::pair<VulkanCommandQueueType, VulkanQueue*>> validCommandQueues;

        // 类型直接取自队列自身，保证与队列对象一致
        if (m_graphicsQueue.IsValid()) {
            validCommandQueues.emplace_back(m_graphicsQueue.GetQueueType(), &m_graphicsQueue);
        }
        if (m_computeQueue.IsValid()) {
            validCommandQueues.emplace_back(m_computeQueue.GetQueueType(), &m_computeQueue);
        }

        return validCommandQueues;
    }

    void VulkanDevice::FlagExtensionsSupported(const char *layerName) {
        uint32_t extensionCount;
        vkEnumerateDeviceExtensionProperties(m_physicalDevice.GetHandle(), layerName, &extensionCount, nullptr);

        std::vector<VkExtensionProperties> availableExtensions(extensionCount);
        vkEnumerateDeviceExtensionProperties(m_physicalDevice.GetHandle(), layerName, &extensionCount, availableExtensions.data());

        for (auto& preferredExtension : m_preferredExtensions) {
            if (preferredExtension.first) {
                continue;
            }
            for (const auto& availableExtension : availableExtensions) {
                if (strcmp(preferredExtension.second, availableExtension.extensionName) == 0) {
                    preferredExtension.first = true;
                    break;
                }
            }
        }
    }

}
