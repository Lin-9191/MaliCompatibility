#include "vulkan_present.h"
#include "graphics_shader_spv.h"

#include <cstring>

static bool hasInstanceExtension(const char* name) {
    uint32_t count = 0;

    if (vkEnumerateInstanceExtensionProperties(
            nullptr, &count, nullptr) != VK_SUCCESS) {
        return false;
    }

    std::vector<VkExtensionProperties> extensions(count);

    if (vkEnumerateInstanceExtensionProperties(
            nullptr, &count, extensions.data()) != VK_SUCCESS) {
        return false;
    }

    for (const auto& extension : extensions) {
        if (std::strcmp(extension.extensionName, name) == 0) {
            return true;
        }
    }

    return false;
}

bool initializeVulkanPresentation(
    VulkanPresentState& state,
    JNIEnv* env,
    jobject surface
) {
    if (state.initialized || surface == nullptr) {
        return false;
    }

    if (!hasInstanceExtension(VK_KHR_SURFACE_EXTENSION_NAME) ||
        !hasInstanceExtension(VK_KHR_ANDROID_SURFACE_EXTENSION_NAME)) {
        return false;
    }

    const char* instanceExtensions[] = {
        VK_KHR_SURFACE_EXTENSION_NAME,
        VK_KHR_ANDROID_SURFACE_EXTENSION_NAME
    };

    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "MaliCompatibility Presentation";
    appInfo.apiVersion = VK_API_VERSION_1_0;

    VkInstanceCreateInfo instanceInfo{};
    instanceInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    instanceInfo.pApplicationInfo = &appInfo;
    instanceInfo.enabledExtensionCount = 2;
    instanceInfo.ppEnabledExtensionNames = instanceExtensions;

    if (vkCreateInstance(
            &instanceInfo, nullptr, &state.instance) != VK_SUCCESS) {
        state.instance = VK_NULL_HANDLE;
        return false;
    }

    state.window = ANativeWindow_fromSurface(env, surface);

    if (state.window == nullptr) {
        destroyVulkanPresentation(state);
        return false;
    }

    VkAndroidSurfaceCreateInfoKHR surfaceInfo{};
    surfaceInfo.sType =
        VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
    surfaceInfo.window = state.window;

    auto createAndroidSurface =
        reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(
            vkGetInstanceProcAddr(
                state.instance, "vkCreateAndroidSurfaceKHR"));

    if (createAndroidSurface == nullptr ||
        createAndroidSurface(
            state.instance,
            &surfaceInfo,
            nullptr,
            &state.surface) != VK_SUCCESS) {
        destroyVulkanPresentation(state);
        return false;
    }

    auto getSurfaceSupport =
        reinterpret_cast<PFN_vkGetPhysicalDeviceSurfaceSupportKHR>(
            vkGetInstanceProcAddr(
                state.instance, "vkGetPhysicalDeviceSurfaceSupportKHR"));

    if (getSurfaceSupport == nullptr) {
        destroyVulkanPresentation(state);
        return false;
    }

    uint32_t deviceCount = 0;
    if (vkEnumeratePhysicalDevices(
            state.instance, &deviceCount, nullptr) != VK_SUCCESS ||
        deviceCount == 0) {
        destroyVulkanPresentation(state);
        return false;
    }

    std::vector<VkPhysicalDevice> devices(deviceCount);
    if (vkEnumeratePhysicalDevices(
            state.instance, &deviceCount, devices.data()) != VK_SUCCESS) {
        destroyVulkanPresentation(state);
        return false;
    }

    for (VkPhysicalDevice gpu : devices) {
        uint32_t familyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(
            gpu, &familyCount, nullptr);

        std::vector<VkQueueFamilyProperties> families(familyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(
            gpu, &familyCount, families.data());

        for (uint32_t i = 0; i < familyCount; ++i) {
            if (families[i].queueCount == 0 ||
                !(families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) {
                continue;
            }

            VkBool32 canPresent = VK_FALSE;
            if (getSurfaceSupport(
                    gpu, i, state.surface, &canPresent) != VK_SUCCESS ||
                canPresent != VK_TRUE) {
                continue;
            }

            uint32_t extensionCount = 0;
            if (vkEnumerateDeviceExtensionProperties(
                    gpu, nullptr, &extensionCount, nullptr) != VK_SUCCESS) {
                continue;
            }

            std::vector<VkExtensionProperties> extensions(extensionCount);
            if (vkEnumerateDeviceExtensionProperties(
                    gpu, nullptr, &extensionCount,
                    extensions.data()) != VK_SUCCESS) {
                continue;
            }

            bool hasSwapchain = false;
            for (const auto& extension : extensions) {
                if (std::strcmp(
                        extension.extensionName,
                        VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0) {
                    hasSwapchain = true;
                    break;
                }
            }

            if (!hasSwapchain) {
                continue;
            }

            state.physicalDevice = gpu;
            state.graphicsQueueFamily = i;
            state.presentQueueFamily = i;
            break;
        }

        if (state.physicalDevice != VK_NULL_HANDLE) {
            break;
        }
    }

    if (state.physicalDevice == VK_NULL_HANDLE) {
        destroyVulkanPresentation(state);
        return false;
    }

    const float priority = 1.0f;

    VkDeviceQueueCreateInfo queueInfo{};
    queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueInfo.queueFamilyIndex = state.graphicsQueueFamily;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &priority;

    const char* deviceExtensions[] = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME
    };

    VkDeviceCreateInfo deviceInfo{};
    deviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    deviceInfo.queueCreateInfoCount = 1;
    deviceInfo.pQueueCreateInfos = &queueInfo;
    deviceInfo.enabledExtensionCount = 1;
    deviceInfo.ppEnabledExtensionNames = deviceExtensions;

    if (vkCreateDevice(
            state.physicalDevice, &deviceInfo, nullptr,
            &state.device) != VK_SUCCESS) {
        destroyVulkanPresentation(state);
        return false;
    }

    vkGetDeviceQueue(
        state.device, state.graphicsQueueFamily, 0,
        &state.graphicsQueue);

    state.presentQueue = state.graphicsQueue;

    if (state.graphicsQueue == VK_NULL_HANDLE) {
        destroyVulkanPresentation(state);
        return false;
    }

    VkSurfaceCapabilitiesKHR capabilities{};
    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
            state.physicalDevice, state.surface,
            &capabilities) != VK_SUCCESS) {
        destroyVulkanPresentation(state);
        return false;
    }

    uint32_t formatCount = 0;
    if (vkGetPhysicalDeviceSurfaceFormatsKHR(
            state.physicalDevice, state.surface,
            &formatCount, nullptr) != VK_SUCCESS ||
        formatCount == 0) {
        destroyVulkanPresentation(state);
        return false;
    }

    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    if (vkGetPhysicalDeviceSurfaceFormatsKHR(
            state.physicalDevice, state.surface,
            &formatCount, formats.data()) != VK_SUCCESS) {
        destroyVulkanPresentation(state);
        return false;
    }

    VkSurfaceFormatKHR selectedFormat = formats[0];

    for (const auto& format : formats) {
        if (format.format == VK_FORMAT_R8G8B8A8_UNORM &&
            format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            selectedFormat = format;
            break;
        }

        if (format.format == VK_FORMAT_B8G8R8A8_UNORM &&
            format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            selectedFormat = format;
        }
    }

    state.swapchainFormat = selectedFormat.format;

    if (capabilities.currentExtent.width != UINT32_MAX) {
        state.swapchainExtent = capabilities.currentExtent;
    } else {
        uint32_t width = static_cast<uint32_t>(
            ANativeWindow_getWidth(state.window));
        uint32_t height = static_cast<uint32_t>(
            ANativeWindow_getHeight(state.window));

        if (width == 0 || height == 0) {
            destroyVulkanPresentation(state);
            return false;
        }

        state.swapchainExtent.width =
            width < capabilities.minImageExtent.width
                ? capabilities.minImageExtent.width
                : width > capabilities.maxImageExtent.width
                    ? capabilities.maxImageExtent.width : width;

        state.swapchainExtent.height =
            height < capabilities.minImageExtent.height
                ? capabilities.minImageExtent.height
                : height > capabilities.maxImageExtent.height
                    ? capabilities.maxImageExtent.height : height;
    }

    uint32_t imageCount = capabilities.minImageCount + 1;
    if (capabilities.maxImageCount > 0 &&
        imageCount > capabilities.maxImageCount) {
        imageCount = capabilities.maxImageCount;
    }

    VkCompositeAlphaFlagBitsKHR compositeAlpha =
        VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;

    if (!(capabilities.supportedCompositeAlpha & compositeAlpha)) {
        const VkCompositeAlphaFlagBitsKHR choices[] = {
            VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
        };

        bool foundAlpha = false;
        for (auto choice : choices) {
            if (capabilities.supportedCompositeAlpha & choice) {
                compositeAlpha = choice;
                foundAlpha = true;
                break;
            }
        }

        if (!foundAlpha) {
            destroyVulkanPresentation(state);
            return false;
        }
    }

    VkSwapchainCreateInfoKHR swapchainInfo{};
    swapchainInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    swapchainInfo.surface = state.surface;
    swapchainInfo.minImageCount = imageCount;
    swapchainInfo.imageFormat = selectedFormat.format;
    swapchainInfo.imageColorSpace = selectedFormat.colorSpace;
    swapchainInfo.imageExtent = state.swapchainExtent;
    swapchainInfo.imageArrayLayers = 1;
    swapchainInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    swapchainInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    swapchainInfo.preTransform = capabilities.currentTransform;
    swapchainInfo.compositeAlpha = compositeAlpha;
    swapchainInfo.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    swapchainInfo.clipped = VK_TRUE;

    if (vkCreateSwapchainKHR(
            state.device, &swapchainInfo, nullptr,
            &state.swapchain) != VK_SUCCESS) {
        destroyVulkanPresentation(state);
        return false;
    }

    uint32_t actualImageCount = 0;
    if (vkGetSwapchainImagesKHR(
            state.device, state.swapchain,
            &actualImageCount, nullptr) != VK_SUCCESS ||
        actualImageCount == 0) {
        destroyVulkanPresentation(state);
        return false;
    }

    state.swapchainImages.resize(actualImageCount);
    if (vkGetSwapchainImagesKHR(
            state.device, state.swapchain,
            &actualImageCount, state.swapchainImages.data()) != VK_SUCCESS) {
        destroyVulkanPresentation(state);
        return false;
    }

    state.imageViews.resize(state.swapchainImages.size());

    for (size_t i = 0; i < state.swapchainImages.size(); ++i) {
        VkImageViewCreateInfo viewInfo{};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = state.swapchainImages[i];
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = state.swapchainFormat;
        viewInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        viewInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        viewInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        viewInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
        viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        viewInfo.subresourceRange.baseMipLevel = 0;
        viewInfo.subresourceRange.levelCount = 1;
        viewInfo.subresourceRange.baseArrayLayer = 0;
        viewInfo.subresourceRange.layerCount = 1;

        if (vkCreateImageView(
                state.device, &viewInfo, nullptr,
                &state.imageViews[i]) != VK_SUCCESS) {
            destroyVulkanPresentation(state);
            return false;
        }
    }

    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = state.swapchainFormat;
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference colorReference{};
    colorReference.attachment = 0;
    colorReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorReference;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments = &colorAttachment;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &dependency;

    if (vkCreateRenderPass(
            state.device, &renderPassInfo, nullptr,
            &state.renderPass) != VK_SUCCESS) {
        destroyVulkanPresentation(state);
        return false;
    }

    state.framebuffers.resize(state.imageViews.size());

    for (size_t i = 0; i < state.imageViews.size(); ++i) {
        VkImageView attachments[] = {
            state.imageViews[i]
        };

        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = state.renderPass;
        framebufferInfo.attachmentCount = 1;
        framebufferInfo.pAttachments = attachments;
        framebufferInfo.width = state.swapchainExtent.width;
        framebufferInfo.height = state.swapchainExtent.height;
        framebufferInfo.layers = 1;

        if (vkCreateFramebuffer(
                state.device, &framebufferInfo, nullptr,
                &state.framebuffers[i]) != VK_SUCCESS) {
            destroyVulkanPresentation(state);
            return false;
        }
    }

    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = state.graphicsQueueFamily;

    if (vkCreateCommandPool(
            state.device, &poolInfo, nullptr,
            &state.commandPool) != VK_SUCCESS) {
        destroyVulkanPresentation(state);
        return false;
    }

    state.commandBuffers.resize(state.framebuffers.size());

    VkCommandBufferAllocateInfo commandInfo{};
    commandInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    commandInfo.commandPool = state.commandPool;
    commandInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    commandInfo.commandBufferCount =
        static_cast<uint32_t>(state.commandBuffers.size());

    if (vkAllocateCommandBuffers(
            state.device, &commandInfo,
            state.commandBuffers.data()) != VK_SUCCESS) {
        destroyVulkanPresentation(state);
        return false;
    }

    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    if (vkCreateSemaphore(
            state.device, &semaphoreInfo, nullptr,
            &state.imageAvailable) != VK_SUCCESS ||
        vkCreateSemaphore(
            state.device, &semaphoreInfo, nullptr,
            &state.renderFinished) != VK_SUCCESS) {
        destroyVulkanPresentation(state);
        return false;
    }

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    if (vkCreateFence(
            state.device, &fenceInfo, nullptr,
            &state.inFlightFence) != VK_SUCCESS) {
        destroyVulkanPresentation(state);
        return false;
    }

    VkShaderModuleCreateInfo shaderInfo{};
    shaderInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;

    VkShaderModule vertexShader = VK_NULL_HANDLE;
    VkShaderModule fragmentShader = VK_NULL_HANDLE;

    shaderInfo.codeSize = sizeof(triangleVertSpv);
    shaderInfo.pCode = triangleVertSpv;

    if (vkCreateShaderModule(
            state.device, &shaderInfo, nullptr,
            &vertexShader) != VK_SUCCESS) {
        destroyVulkanPresentation(state);
        return false;
    }

    shaderInfo.codeSize = sizeof(triangleFragSpv);
    shaderInfo.pCode = triangleFragSpv;

    if (vkCreateShaderModule(
            state.device, &shaderInfo, nullptr,
            &fragmentShader) != VK_SUCCESS) {
        vkDestroyShaderModule(state.device, vertexShader, nullptr);
        destroyVulkanPresentation(state);
        return false;
    }

    VkPipelineLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;

    if (vkCreatePipelineLayout(
            state.device, &layoutInfo, nullptr,
            &state.pipelineLayout) != VK_SUCCESS) {
        vkDestroyShaderModule(state.device, fragmentShader, nullptr);
        vkDestroyShaderModule(state.device, vertexShader, nullptr);
        destroyVulkanPresentation(state);
        return false;
    }

    VkPipelineShaderStageCreateInfo shaderStages[2]{};

    shaderStages[0].sType =
        VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    shaderStages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    shaderStages[0].module = vertexShader;
    shaderStages[0].pName = "main";

    shaderStages[1].sType =
        VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    shaderStages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    shaderStages[1].module = fragmentShader;
    shaderStages[1].pName = "main";

    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType =
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType =
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkViewport viewport{};
    viewport.width = static_cast<float>(state.swapchainExtent.width);
    viewport.height = static_cast<float>(state.swapchainExtent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;

    VkRect2D scissor{};
    scissor.extent = state.swapchainExtent;

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType =
        VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.pViewports = &viewport;
    viewportState.scissorCount = 1;
    viewportState.pScissors = &scissor;

    VkPipelineRasterizationStateCreateInfo rasterization{};
    rasterization.sType =
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterization.polygonMode = VK_POLYGON_MODE_FILL;
    rasterization.cullMode = VK_CULL_MODE_NONE;
    rasterization.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterization.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType =
        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState blendAttachment{};
    blendAttachment.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo blending{};
    blending.sType =
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blending.attachmentCount = 1;
    blending.pAttachments = &blendAttachment;

    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType =
        VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = shaderStages;
    pipelineInfo.pVertexInputState = &vertexInput;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterization;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pColorBlendState = &blending;
    pipelineInfo.layout = state.pipelineLayout;
    pipelineInfo.renderPass = state.renderPass;
    pipelineInfo.subpass = 0;

    VkResult pipelineResult = vkCreateGraphicsPipelines(
        state.device, VK_NULL_HANDLE, 1, &pipelineInfo,
        nullptr, &state.graphicsPipeline);

    vkDestroyShaderModule(state.device, fragmentShader, nullptr);
    vkDestroyShaderModule(state.device, vertexShader, nullptr);

    if (pipelineResult != VK_SUCCESS) {
        destroyVulkanPresentation(state);
        return false;
    }

    state.initialized = true;
    return true;
}

void destroyVulkanPresentation(VulkanPresentState& state) {
    if (state.device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(state.device);

        if (state.graphicsPipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(
                state.device, state.graphicsPipeline, nullptr);
            state.graphicsPipeline = VK_NULL_HANDLE;
        }

        if (state.pipelineLayout != VK_NULL_HANDLE) {
            vkDestroyPipelineLayout(
                state.device, state.pipelineLayout, nullptr);
            state.pipelineLayout = VK_NULL_HANDLE;
        }

        for (VkFramebuffer framebuffer : state.framebuffers) {
            if (framebuffer != VK_NULL_HANDLE) {
                vkDestroyFramebuffer(
                    state.device, framebuffer, nullptr);
            }
        }
        state.framebuffers.clear();

        for (VkImageView view : state.imageViews) {
            if (view != VK_NULL_HANDLE) {
                vkDestroyImageView(
                    state.device, view, nullptr);
            }
        }
        state.imageViews.clear();

        if (state.renderPass != VK_NULL_HANDLE) {
            vkDestroyRenderPass(
                state.device, state.renderPass, nullptr);
            state.renderPass = VK_NULL_HANDLE;
        }

        if (state.swapchain != VK_NULL_HANDLE) {
            vkDestroySwapchainKHR(
                state.device, state.swapchain, nullptr);
            state.swapchain = VK_NULL_HANDLE;
        }

        state.swapchainImages.clear();

        if (state.inFlightFence != VK_NULL_HANDLE) {
            vkDestroyFence(
                state.device, state.inFlightFence, nullptr);
            state.inFlightFence = VK_NULL_HANDLE;
        }

        if (state.renderFinished != VK_NULL_HANDLE) {
            vkDestroySemaphore(
                state.device, state.renderFinished, nullptr);
            state.renderFinished = VK_NULL_HANDLE;
        }

        if (state.imageAvailable != VK_NULL_HANDLE) {
            vkDestroySemaphore(
                state.device, state.imageAvailable, nullptr);
            state.imageAvailable = VK_NULL_HANDLE;
        }

        if (state.commandPool != VK_NULL_HANDLE) {
            vkDestroyCommandPool(
                state.device, state.commandPool, nullptr);
            state.commandPool = VK_NULL_HANDLE;
        }

        state.commandBuffers.clear();

        vkDestroyDevice(state.device, nullptr);
        state.device = VK_NULL_HANDLE;
    }

    if (state.surface != VK_NULL_HANDLE &&
        state.instance != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(state.instance, state.surface, nullptr);
        state.surface = VK_NULL_HANDLE;
    }

    if (state.instance != VK_NULL_HANDLE) {
        vkDestroyInstance(state.instance, nullptr);
        state.instance = VK_NULL_HANDLE;
    }

    if (state.window != nullptr) {
        ANativeWindow_release(state.window);
        state.window = nullptr;
    }

    state.initialized = false;
}

bool renderVulkanFrame(VulkanPresentState& state) {
    if (!state.initialized ||
        state.device == VK_NULL_HANDLE ||
        state.swapchain == VK_NULL_HANDLE ||
        state.graphicsPipeline == VK_NULL_HANDLE ||
        state.commandBuffers.empty()) {
        return false;
    }

    auto failAndDestroy = [&state]() {
        destroyVulkanPresentation(state);
        return false;
    };

    if (vkWaitForFences(
            state.device, 1, &state.inFlightFence,
            VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
        return failAndDestroy();
    }

    uint32_t imageIndex = 0;

    VkResult acquireResult = vkAcquireNextImageKHR(
        state.device,
        state.swapchain,
        UINT64_MAX,
        state.imageAvailable,
        VK_NULL_HANDLE,
        &imageIndex
    );

    if (acquireResult != VK_SUCCESS &&
        acquireResult != VK_SUBOPTIMAL_KHR) {
        return failAndDestroy();
    }

    if (imageIndex >= state.commandBuffers.size() ||
        imageIndex >= state.framebuffers.size()) {
        return failAndDestroy();
    }

    if (vkResetFences(
            state.device, 1, &state.inFlightFence) != VK_SUCCESS) {
        return failAndDestroy();
    }

    VkCommandBuffer commandBuffer = state.commandBuffers[imageIndex];

    if (vkResetCommandBuffer(commandBuffer, 0) != VK_SUCCESS) {
        return failAndDestroy();
    }

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    if (vkBeginCommandBuffer(
            commandBuffer, &beginInfo) != VK_SUCCESS) {
        return failAndDestroy();
    }

    VkClearValue clearColor{};
    clearColor.color.float32[0] = 0.04f;
    clearColor.color.float32[1] = 0.04f;
    clearColor.color.float32[2] = 0.07f;
    clearColor.color.float32[3] = 1.0f;

    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType =
        VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = state.renderPass;
    renderPassInfo.framebuffer = state.framebuffers[imageIndex];
    renderPassInfo.renderArea.offset = {0, 0};
    renderPassInfo.renderArea.extent = state.swapchainExtent;
    renderPassInfo.clearValueCount = 1;
    renderPassInfo.pClearValues = &clearColor;

    vkCmdBeginRenderPass(
        commandBuffer,
        &renderPassInfo,
        VK_SUBPASS_CONTENTS_INLINE
    );

    vkCmdBindPipeline(
        commandBuffer,
        VK_PIPELINE_BIND_POINT_GRAPHICS,
        state.graphicsPipeline
    );

    vkCmdDraw(commandBuffer, 3, 1, 0, 0);

    vkCmdEndRenderPass(commandBuffer);

    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        return failAndDestroy();
    }

    VkPipelineStageFlags waitStage =
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = &state.imageAvailable;
    submitInfo.pWaitDstStageMask = &waitStage;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = &state.renderFinished;

    if (vkQueueSubmit(
            state.graphicsQueue, 1, &submitInfo,
            state.inFlightFence) != VK_SUCCESS) {
        return failAndDestroy();
    }

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = &state.renderFinished;
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = &state.swapchain;
    presentInfo.pImageIndices = &imageIndex;

    VkResult presentResult =
        vkQueuePresentKHR(state.presentQueue, &presentInfo);

    if (vkQueueWaitIdle(state.presentQueue) != VK_SUCCESS) {
        return failAndDestroy();
    }

    if (presentResult != VK_SUCCESS &&
        presentResult != VK_SUBOPTIMAL_KHR) {
        return failAndDestroy();
    }

    return true;
}
