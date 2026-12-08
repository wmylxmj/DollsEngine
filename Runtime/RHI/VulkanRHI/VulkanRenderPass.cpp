#include "VulkanRenderPass.h"

#include "VulkanRHIUtils.h"
#include "VulkanTexture.h"
#include "VulkanDevice.h"

namespace DollsEngine
{
    namespace
    {
        bool AreAttachmentDescriptionsEqual(const VkAttachmentDescription& lhs, const VkAttachmentDescription& rhs)
        {
            return lhs.flags == rhs.flags &&
                   lhs.format == rhs.format &&
                   lhs.samples == rhs.samples &&
                   lhs.loadOp == rhs.loadOp &&
                   lhs.storeOp == rhs.storeOp &&
                   lhs.stencilLoadOp == rhs.stencilLoadOp &&
                   lhs.stencilStoreOp == rhs.stencilStoreOp &&
                   lhs.initialLayout == rhs.initialLayout &&
                   lhs.finalLayout == rhs.finalLayout;
        }

        bool AreAttachmentReferencesEqual(const std::vector<VkAttachmentReference>& lhs,
                                          const std::vector<VkAttachmentReference>& rhs)
        {
            if (lhs.size() != rhs.size()) return false;
            for (size_t index = 0; index < lhs.size(); ++index) {
                if (lhs[index].attachment != rhs[index].attachment) return false;
                if (lhs[index].layout != rhs[index].layout) return false;
            }
            return true;
        }

        bool AreAttachmentReferencesEqual(const VkAttachmentReference& lhs, const VkAttachmentReference& rhs)
        {
            return lhs.attachment == rhs.attachment && lhs.layout == rhs.layout;
        }
    }

    void VulkanRenderPassDescription::Initialize(const RHIRenderPassBeginInfo &renderPassBeginInfo)
    {
        m_attachmentDescriptions.clear();

        m_colorAttachmentReferences.clear();
        m_colorResolveAttachmentReferences.clear();
        m_hasColorResolveAttachments = false;
        for (const auto & colorAttachmentInfo : renderPassBeginInfo.colorAttachmentInfos) {
            if (colorAttachmentInfo.pTexture == nullptr) continue;

            const uint32_t sampleCount = colorAttachmentInfo.pTexture->GetSampleCount();

            VkAttachmentDescription attachmentDescription = {};
            attachmentDescription.format = ConvertToVkFormat(colorAttachmentInfo.pTexture->GetPixelFormat());
            attachmentDescription.samples = static_cast<VkSampleCountFlagBits>(sampleCount);
            attachmentDescription.loadOp = ConvertToVkAttachmentLoadOp(colorAttachmentInfo.loadOp);
            attachmentDescription.storeOp = ConvertToVkAttachmentStoreOp(colorAttachmentInfo.storeOp);
            attachmentDescription.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            attachmentDescription.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            attachmentDescription.initialLayout = attachmentDescription.loadOp == VK_ATTACHMENT_LOAD_OP_CLEAR ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            attachmentDescription.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            m_attachmentDescriptions.push_back(attachmentDescription);

            VkAttachmentReference attachmentReference = {};
            attachmentReference.attachment = static_cast<uint32_t>(m_attachmentDescriptions.size() - 1);
            attachmentReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            m_colorAttachmentReferences.push_back(attachmentReference);

            VkAttachmentReference resolveAttachmentReference = { VK_ATTACHMENT_UNUSED, VK_IMAGE_LAYOUT_UNDEFINED };
            if (sampleCount > 1 && colorAttachmentInfo.pResolveTexture != nullptr) {
                VkAttachmentDescription resolveAttachmentDescription = attachmentDescription;
                resolveAttachmentDescription.samples = VK_SAMPLE_COUNT_1_BIT;
                resolveAttachmentDescription.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
                resolveAttachmentDescription.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
                m_attachmentDescriptions.push_back(resolveAttachmentDescription);

                resolveAttachmentReference.attachment = static_cast<uint32_t>(m_attachmentDescriptions.size() - 1);
                resolveAttachmentReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
                m_hasColorResolveAttachments = true;
            }
            m_colorResolveAttachmentReferences.push_back(resolveAttachmentReference);
        }

        m_depthStencilAttachmentReference = { VK_ATTACHMENT_UNUSED, VK_IMAGE_LAYOUT_UNDEFINED };
        m_depthStencilResolveAttachmentReference = { VK_ATTACHMENT_UNUSED, VK_IMAGE_LAYOUT_UNDEFINED };
        const RHIRenderingDepthStencilAttachmentInfo& depthStencilAttachmentInfo = renderPassBeginInfo.depthStencilAttachmentInfo;
        if (depthStencilAttachmentInfo.pTexture != nullptr) {
            const uint32_t sampleCount = depthStencilAttachmentInfo.pTexture->GetSampleCount();

            VkAttachmentDescription depthStencilAttachmentDescription = {};
            depthStencilAttachmentDescription.format = ConvertToVkFormat(depthStencilAttachmentInfo.pTexture->GetPixelFormat());
            depthStencilAttachmentDescription.samples = static_cast<VkSampleCountFlagBits>(sampleCount);
            depthStencilAttachmentDescription.loadOp = ConvertToVkAttachmentLoadOp(depthStencilAttachmentInfo.depthLoadOp);
            depthStencilAttachmentDescription.storeOp = ConvertToVkAttachmentStoreOp(depthStencilAttachmentInfo.depthStoreOp);
            depthStencilAttachmentDescription.stencilLoadOp = ConvertToVkAttachmentLoadOp(depthStencilAttachmentInfo.stencilLoadOp);
            depthStencilAttachmentDescription.stencilStoreOp = ConvertToVkAttachmentStoreOp(depthStencilAttachmentInfo.stencilStoreOp);

            const bool needsLoad = depthStencilAttachmentDescription.loadOp == VK_ATTACHMENT_LOAD_OP_LOAD || depthStencilAttachmentDescription.stencilLoadOp == VK_ATTACHMENT_LOAD_OP_LOAD;
            depthStencilAttachmentDescription.initialLayout = needsLoad ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
            depthStencilAttachmentDescription.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            m_attachmentDescriptions.push_back(depthStencilAttachmentDescription);

            m_depthStencilAttachmentReference = {};
            m_depthStencilAttachmentReference.attachment = static_cast<uint32_t>(m_attachmentDescriptions.size() - 1);
            m_depthStencilAttachmentReference.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

            if (sampleCount > 1 && depthStencilAttachmentInfo.pResolveTexture != nullptr) {
                VkAttachmentDescription resolveAttachmentDescription = depthStencilAttachmentDescription;
                resolveAttachmentDescription.samples = VK_SAMPLE_COUNT_1_BIT;
                resolveAttachmentDescription.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
                resolveAttachmentDescription.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
                resolveAttachmentDescription.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
                resolveAttachmentDescription.stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE;
                m_attachmentDescriptions.push_back(resolveAttachmentDescription);

                m_depthStencilResolveAttachmentReference.attachment = static_cast<uint32_t>(m_attachmentDescriptions.size() - 1);
                m_depthStencilResolveAttachmentReference.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            }
        }
    }

    bool VulkanRenderPassDescription::operator==(const VulkanRenderPassDescription& other) const
    {
        if (m_attachmentDescriptions.size() != other.m_attachmentDescriptions.size()) return false;
        for (size_t index = 0; index < m_attachmentDescriptions.size(); ++index) {
            if (!AreAttachmentDescriptionsEqual(m_attachmentDescriptions[index], other.m_attachmentDescriptions[index])) return false;
        }

        if (!AreAttachmentReferencesEqual(m_colorAttachmentReferences, other.m_colorAttachmentReferences)) return false;
        if (!AreAttachmentReferencesEqual(m_colorResolveAttachmentReferences, other.m_colorResolveAttachmentReferences)) return false;
        if (!AreAttachmentReferencesEqual(m_depthStencilAttachmentReference, other.m_depthStencilAttachmentReference)) return false;
        if (!AreAttachmentReferencesEqual(m_depthStencilResolveAttachmentReference, other.m_depthStencilResolveAttachmentReference)) return false;
        if (m_hasColorResolveAttachments != other.m_hasColorResolveAttachments) return false;

        return true;
    }

    void VulkanRenderPassCompatibilityDescription::Initialize(const VulkanRenderPassDescription& description)
    {
        const std::vector<VkAttachmentDescription>& attachmentDescriptions = description.GetAttachmentDescriptions();

        m_attachmentFormats.resize(attachmentDescriptions.size());
        m_attachmentSamples.resize(attachmentDescriptions.size());
        m_attachmentFlags.resize(attachmentDescriptions.size());

        for (size_t index = 0; index < attachmentDescriptions.size(); ++index) {
            m_attachmentFormats[index] = attachmentDescriptions[index].format;
            m_attachmentSamples[index] = attachmentDescriptions[index].samples;
            m_attachmentFlags[index] = attachmentDescriptions[index].flags;
        }

        const std::vector<VkAttachmentReference>& colorAttachmentReferences = description.GetColorAttachmentReferences();
        m_colorAttachmentIndices.resize(colorAttachmentReferences.size());
        for (size_t index = 0; index < colorAttachmentReferences.size(); ++index) {
            m_colorAttachmentIndices[index] = colorAttachmentReferences[index].attachment;
        }

        const std::vector<VkAttachmentReference>& colorResolveAttachmentReferences = description.GetColorResolveAttachmentReferences();
        m_colorResolveAttachmentIndices.resize(colorResolveAttachmentReferences.size());
        for (size_t index = 0; index < colorResolveAttachmentReferences.size(); ++index) {
            m_colorResolveAttachmentIndices[index] = colorResolveAttachmentReferences[index].attachment;
        }

        m_depthStencilAttachmentIndex = description.HasDepthStencilAttachment()
            ? description.GetDepthStencilAttachmentReference().attachment
            : VK_ATTACHMENT_UNUSED;

        m_depthStencilResolveAttachmentIndex = description.HasDepthStencilResolveAttachment()
            ? description.GetDepthStencilResolveAttachmentReference().attachment
            : VK_ATTACHMENT_UNUSED;
    }

    bool VulkanRenderPassCompatibilityDescription::HasColorResolveAttachments() const
    {
        for (uint32_t attachment : m_colorResolveAttachmentIndices) {
            if (attachment != VK_ATTACHMENT_UNUSED) {
                return true;
            }
        }

        return false;
    }

    bool VulkanRenderPassCompatibilityDescription::operator==(
        const VulkanRenderPassCompatibilityDescription& other) const
    {
        if (m_attachmentFormats != other.m_attachmentFormats) return false;
        if (m_attachmentSamples != other.m_attachmentSamples) return false;
        if (m_attachmentFlags != other.m_attachmentFlags) return false;
        if (m_colorAttachmentIndices != other.m_colorAttachmentIndices) return false;
        if (m_colorResolveAttachmentIndices != other.m_colorResolveAttachmentIndices) return false;
        if (m_depthStencilAttachmentIndex != other.m_depthStencilAttachmentIndex) return false;
        if (m_depthStencilResolveAttachmentIndex != other.m_depthStencilResolveAttachmentIndex) return false;

        return true;
    }

    VulkanRenderPass::VulkanRenderPass(VulkanDevice& device)
        : m_device(device)
    {
    }

    bool VulkanRenderPass::Create(const VulkanRenderPassDescription &description)
    {
        if (m_renderPass != VK_NULL_HANDLE) return false;

        const std::vector<VkAttachmentDescription>& attachmentDescriptions = description.GetAttachmentDescriptions();
        if (attachmentDescriptions.empty()) return false;

        const std::vector<VkAttachmentReference>& colorAttachmentReferences = description.GetColorAttachmentReferences();
        const std::vector<VkAttachmentReference>& colorResolveAttachmentReferences = description.GetColorResolveAttachmentReferences();

        VkSubpassDescription subpassDescription = {};
        subpassDescription.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpassDescription.colorAttachmentCount = static_cast<uint32_t>(colorAttachmentReferences.size());
        subpassDescription.pColorAttachments = colorAttachmentReferences.data();
        if (description.HasColorResolveAttachments()) {
            subpassDescription.pResolveAttachments = colorResolveAttachmentReferences.data();
        }
        if (description.HasDepthStencilAttachment()) {
            subpassDescription.pDepthStencilAttachment = &description.GetDepthStencilAttachmentReference();
        }

        VkRenderPassCreateInfo renderPassCreateInfo = {};
        renderPassCreateInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        renderPassCreateInfo.attachmentCount = static_cast<uint32_t>(attachmentDescriptions.size());
        renderPassCreateInfo.pAttachments = attachmentDescriptions.data();
        renderPassCreateInfo.subpassCount = 1;
        renderPassCreateInfo.pSubpasses = &subpassDescription;

        if (vkCreateRenderPass(m_device.GetHandle(), &renderPassCreateInfo, nullptr, &m_renderPass) != VK_SUCCESS) {
            return false;
        }

        return true;
    }
}