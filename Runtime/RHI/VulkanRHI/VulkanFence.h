#pragma once

#include "VulkanAPI.h"

namespace DollsEngine
{
    class VulkanFence {

    private:
        VkFence m_fence = VK_NULL_HANDLE;
    };
}
