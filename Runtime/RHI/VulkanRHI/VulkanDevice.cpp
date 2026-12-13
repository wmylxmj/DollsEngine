#include "VulkanDevice.h"

#include <cstring>
#include <optional>

namespace DollsEngine
{
    VulkanDevice::VulkanDevice() :
        m_graphicsQueue(*this),
        m_computeQueue(*this),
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

    VulkanCommandPool *VulkanDevice::AcquireCommandPool(uint32_t queueFamilyIndex)
    {
        std::lock_guard<std::mutex> lockGuard(m_commandPoolMutex);

        VulkanCommandPool* pCommandPool = nullptr;

        if (!m_availableCommandPools[queueFamilyIndex].empty()) {
            pCommandPool = m_availableCommandPools[queueFamilyIndex].front();
            m_availableCommandPools[queueFamilyIndex].pop();
        }

        if (pCommandPool == nullptr) {
            std::unique_ptr<VulkanCommandPool> pNewCommandPool = std::make_unique<VulkanCommandPool>(*this);
            pNewCommandPool->Create(queueFamilyIndex);
            pCommandPool = pNewCommandPool.get();
            m_commandPools[queueFamilyIndex].push_back(std::move(pNewCommandPool));
        }

        return pCommandPool;
    }

    void VulkanDevice::ReleaseCommandPool(VulkanCommandPool* pCommandPool)
    {
        std::lock_guard<std::mutex> lockGuard(m_commandPoolMutex);
        m_availableCommandPools[pCommandPool->GetQueueFamilyIndex()].push(pCommandPool);
    }

}
