# CMakeList.txt: DollsEngine 的 CMake 项目，在此处包括源代码并定义
# 项目特定的逻辑。
#

# 添加Vulkan平台宏定义
set(VOLK_STATIC_DEFINES
        $<$<PLATFORM_ID:Windows>:VK_USE_PLATFORM_WIN32_KHR>
        $<$<PLATFORM_ID:Linux>:VK_USE_PLATFORM_XLIB_KHR>
        $<$<PLATFORM_ID:Darwin>:VK_USE_PLATFORM_MACOS_MVK>
)
add_subdirectory(../External/volk ${CMAKE_CURRENT_BINARY_DIR}/volk)
add_subdirectory(../External/glfw ${CMAKE_CURRENT_BINARY_DIR}/glfw)
add_subdirectory(../External/VulkanMemoryAllocator ${CMAKE_CURRENT_BINARY_DIR}/VulkanMemoryAllocator)

# 将源代码添加到此项目的可执行文件。
add_executable(DollsEngine
        Core/Core.h
        Core/Hash/Hash.h
        Core/Event/Event.h
        RHI/RHI.h
        RHI/RHIResource.h
        RHI/RHITexture.cpp
        RHI/RHITexture.h
        RHI/RHIRenderPass.cpp
        RHI/RHIRenderPass.h
        RHI/RHIPresenter.cpp
        RHI/RHIPresenter.h
        RHI/RHICommandContext.cpp
        RHI/RHICommandContext.h
        RHI/RHIRuntime.cpp
        RHI/RHIRuntime.h
        RHI/VulkanRHI/VulkanAPI.h
        RHI/VulkanRHI/VulkanAPI.cpp
        RHI/VulkanRHI/VulkanPlatform.h
        RHI/VulkanRHI/Platforms/VulkanNativePlatform.h
        RHI/VulkanRHI/VulkanRHI.h
        RHI/VulkanRHI/VulkanRHI.cpp
        RHI/VulkanRHI/VulkanRHIUtilities.cpp
        RHI/VulkanRHI/VulkanRHIUtilities.h
        RHI/VulkanRHI/VulkanInstance.h
        RHI/VulkanRHI/VulkanInstance.cpp
        RHI/VulkanRHI/VulkanPhysicalDevice.cpp
        RHI/VulkanRHI/VulkanPhysicalDevice.h
        RHI/VulkanRHI/VulkanDevice.h
        RHI/VulkanRHI/VulkanDevice.cpp
        RHI/VulkanRHI/VulkanQueue.h
        RHI/VulkanRHI/VulkanQueue.cpp
        RHI/VulkanRHI/VulkanCommandBuffer.cpp
        RHI/VulkanRHI/VulkanCommandBuffer.h
        RHI/VulkanRHI/VulkanCommandPool.cpp
        RHI/VulkanRHI/VulkanCommandPool.h
        RHI/VulkanRHI/VulkanFence.cpp
        RHI/VulkanRHI/VulkanFence.h
        RHI/VulkanRHI/VulkanSemaphore.cpp
        RHI/VulkanRHI/VulkanSemaphore.h
        RHI/VulkanRHI/VulkanSwapchain.cpp
        RHI/VulkanRHI/VulkanSwapchain.h
        RHI/VulkanRHI/VulkanTexture.cpp
        RHI/VulkanRHI/VulkanTexture.h
        RHI/VulkanRHI/VulkanTextureView.cpp
        RHI/VulkanRHI/VulkanTextureView.h
        RHI/VulkanRHI/VulkanRenderPass.cpp
        RHI/VulkanRHI/VulkanRenderPass.h
        RHI/VulkanRHI/VulkanFramebuffer.cpp
        RHI/VulkanRHI/VulkanFramebuffer.h
        RHI/VulkanRHI/VulkanPresenter.cpp
        RHI/VulkanRHI/VulkanPresenter.h
        RHI/VulkanRHI/VulkanCommandContext.cpp
        RHI/VulkanRHI/VulkanCommandContext.h
        Engine/Engine.h
        Engine/Engine.cpp
        Application/Application.h
        Application/Application.cpp
        Application/Window.h
        Application/WindowEvents.h
        Application/PlatformService.h
        Application/Platforms/NativeWindow.h
        Application/Platforms/NativePlatformService.h
        main.cpp
        RHI/VulkanRHI/VulkanTextureView.cpp
        RHI/VulkanRHI/VulkanTextureView.h
)

if (WIN32)
    target_sources(DollsEngine PRIVATE
            Core/Windows/WindowsAPI.h
            Application/Platforms/Windows/WindowsWindow.cpp
            Application/Platforms/Windows/WindowsWindow.h
            Application/Platforms/Windows/WindowsPlatformService.h
            Application/Platforms/Windows/WindowsPlatformService.cpp
            RHI/VulkanRHI/Platforms/Windows/VulkanWindowsPlatform.h
            RHI/VulkanRHI/Platforms/Windows/VulkanWindowsPlatform.cpp
    )
endif()

target_compile_definitions(DollsEngine PRIVATE
        $<$<CONFIG:DEBUG>:DOLLS_DEBUG>
)
target_compile_definitions(DollsEngine PRIVATE
        $<$<PLATFORM_ID:Windows>:DOLLS_PLATFORM_WINDOWS>
)

target_link_libraries(DollsEngine PRIVATE volk)

target_compile_definitions(DollsEngine PRIVATE GLFW_INCLUDE_NONE)
target_link_libraries(DollsEngine PRIVATE glfw)

target_link_libraries(DollsEngine PRIVATE VulkanMemoryAllocator)

if (CMAKE_VERSION VERSION_GREATER 3.12)
    set_property(TARGET DollsEngine PROPERTY CXX_STANDARD 20)
endif()

# TODO: 如有需要，请添加测试并安装目标。
