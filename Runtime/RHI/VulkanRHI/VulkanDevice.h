#pragma once

#include "VulkanAPI.h"
#include "VulkanPhysicalDevice.h"
#include "VulkanQueue.h"
#include "VulkanCommandPool.h"
#include "VulkanFence.h"
#include "VulkanRenderPass.h"
#include "VulkanFramebuffer.h"

#include <vector>
#include <utility>

namespace DollsEngine
{
	class VulkanDevice
	{
	public:
		VulkanDevice();

        void AddPreferredExtension(const char* extensionName) { m_preferredExtensions.emplace_back(false, extensionName); }

		bool Create(VulkanPhysicalDevice physicalDevice);
		VkDevice GetHandle() const { return m_device; }

		VulkanPhysicalDevice GetPhysicalDevice() const { return m_physicalDevice; }

		// 按类型取命令队列对象；设备没有这种类型的命令队列时返回 nullptr（不检查 IsValid）
		VulkanQueue* GetCommandQueue(VulkanCommandQueueType type);

		// 所有已 Initialize（IsValid）的命令队列，供提交调度器遍历
		std::vector<std::pair<VulkanCommandQueueType, VulkanQueue*>> GetValidCommandQueues();

		VulkanCommandPoolManager& GetCommandPoolManager() { return m_commandPoolManager; }

		VulkanFenceManager& GetFenceManager() { return m_fenceManager; }

		VulkanRenderPassCache& GetRenderPassCache() { return m_renderPassCache; }
		VulkanFramebufferCache& GetFramebufferCache() { return m_framebufferCache; }

	private:
		void FlagExtensionsSupported(const char* layerName = nullptr);

		std::vector<std::pair<bool, const char*>> m_preferredExtensions;
		std::vector<const char*> m_supportedExtensions;

		VkDevice m_device;

		VulkanPhysicalDevice m_physicalDevice;

		VulkanQueue m_graphicsQueue;
		VulkanQueue m_computeQueue;

		VulkanCommandPoolManager m_commandPoolManager;
		VulkanFenceManager m_fenceManager;

		VulkanRenderPassCache m_renderPassCache;
		VulkanFramebufferCache m_framebufferCache;
	};
}
