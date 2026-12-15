#pragma once

#include <vulkan/vulkan.h>
#include <cstdint>
#include <cstddef>
#include <sstream>

static uint32_t findGraphicsMemoryType(
    VkPhysicalDevice gpu,
    uint32_t typeBits,
    VkMemoryPropertyFlags requiredFlags
) {
    VkPhysicalDeviceMemoryProperties memoryProperties{};
    vkGetPhysicalDeviceMemoryProperties(gpu, &memoryProperties);

    for (uint32_t i = 0; i < memoryProperties.memoryTypeCount; i++) {
        if ((typeBits & (1u << i)) &&
            (memoryProperties.memoryTypes[i].propertyFlags & requiredFlags)
                == requiredFlags) {
            return i;
        }
    }

    return UINT32_MAX;
}

static bool runGraphicsRenderingTest(
    VkPhysicalDevice gpu,
    VkDevice device,
    VkQueue graphicsQueue,
    uint32_t queueFamilyIndex,
    std::ostringstream& info
) {
    info << "\n[GRAPHICS RENDERING TEST]\n";

    const VkFormat imageFormat = VK_FORMAT_R8G8B8A8_UNORM;

    VkFormatProperties formatProperties{};
    vkGetPhysicalDeviceFormatProperties(
        gpu,
        imageFormat,
        &formatProperties
    );

    const VkFormatFeatureFlags requiredFeatures =
        VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT |
        VK_FORMAT_FEATURE_TRANSFER_SRC_BIT;

    if ((formatProperties.optimalTilingFeatures & requiredFeatures)
        != requiredFeatures) {
        info << "Image Format Support: FAIL\n";
        info << "Graphics Rendering Result: FAIL\n";
        return false;
    }

    info << "Image Format Support: PASS\n";
    info << "Format: VK_FORMAT_R8G8B8A8_UNORM\n";

    const uint32_t width = 64;
    const uint32_t height = 64;

    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory imageMemory = VK_NULL_HANDLE;

    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.format = imageFormat;
    imageInfo.extent = {width, height, 1};
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage =
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    if (vkCreateImage(device, &imageInfo, nullptr, &image) != VK_SUCCESS) {
        info << "Render Target Creation: FAIL\n";
        info << "Graphics Rendering Result: FAIL\n";
        return false;
    }

    VkMemoryRequirements imageRequirements{};
    vkGetImageMemoryRequirements(device, image, &imageRequirements);

    uint32_t imageMemoryType = findGraphicsMemoryType(
        gpu,
        imageRequirements.memoryTypeBits,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT
    );

    if (imageMemoryType == UINT32_MAX) {
        info << "Render Target Memory Type: FAIL\n";
        vkDestroyImage(device, image, nullptr);
        info << "Graphics Rendering Result: FAIL\n";
        return false;
    }

    VkMemoryAllocateInfo imageAllocation{};
    imageAllocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    imageAllocation.allocationSize = imageRequirements.size;
    imageAllocation.memoryTypeIndex = imageMemoryType;

    if (vkAllocateMemory(
        device, &imageAllocation, nullptr, &imageMemory
    ) != VK_SUCCESS) {
        info << "Render Target Memory Allocation: FAIL\n";
        vkDestroyImage(device, image, nullptr);
        info << "Graphics Rendering Result: FAIL\n";
        return false;
    }

    VkResult imageBindResult =
        vkBindImageMemory(device, image, imageMemory, 0);

    if (imageBindResult != VK_SUCCESS) {
        info << "Render Target Memory Binding: FAIL\n";
        info << "VkResult: " << imageBindResult << "\n";
        vkFreeMemory(device, imageMemory, nullptr);
        vkDestroyImage(device, image, nullptr);
        info << "Graphics Rendering Result: FAIL\n";
        return false;
    }

    info << "Render Target Creation: PASS\n";
    info << "Render Target Size: 64 x 64\n";
    info << "Render Target Memory: PASS\n";

    VkImageView imageView = VK_NULL_HANDLE;
    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = imageFormat;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 1;

    if (vkCreateImageView(
        device, &viewInfo, nullptr, &imageView
    ) != VK_SUCCESS) {
        info << "Image View Creation: FAIL\n";
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        info << "Graphics Rendering Result: FAIL\n";
        return false;
    }

    info << "Image View Creation: PASS\n";

    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = imageFormat;
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;

    VkAttachmentReference colorReference{};
    colorReference.attachment = 0;
    colorReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorReference;

    VkSubpassDependency dependencies[2]{};

    dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    dependencies[0].dstSubpass = 0;
    dependencies[0].srcStageMask = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
    dependencies[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependencies[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    dependencies[1].srcSubpass = 0;
    dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    dependencies[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependencies[1].dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT;
    dependencies[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dependencies[1].dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments = &colorAttachment;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 2;
    renderPassInfo.pDependencies = dependencies;

    VkRenderPass renderPass = VK_NULL_HANDLE;

    if (vkCreateRenderPass(
        device, &renderPassInfo, nullptr, &renderPass
    ) != VK_SUCCESS) {
        info << "Render Pass Creation: FAIL\n";
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        info << "Graphics Rendering Result: FAIL\n";
        return false;
    }

    info << "Render Pass Creation: PASS\n";

    VkShaderModuleCreateInfo vertexShaderInfo{};
    vertexShaderInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    vertexShaderInfo.codeSize = triangleVertSpvSize;
    vertexShaderInfo.pCode = triangleVertSpv;

    VkShaderModule vertexShader = VK_NULL_HANDLE;

    if (vkCreateShaderModule(
        device, &vertexShaderInfo, nullptr, &vertexShader
    ) != VK_SUCCESS) {
        info << "Vertex Shader Module: FAIL\n";
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    info << "Vertex Shader Module: PASS\n";

    VkShaderModuleCreateInfo fragmentShaderInfo{};
    fragmentShaderInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    fragmentShaderInfo.codeSize = triangleFragSpvSize;
    fragmentShaderInfo.pCode = triangleFragSpv;

    VkShaderModule fragmentShader = VK_NULL_HANDLE;

    if (vkCreateShaderModule(
        device, &fragmentShaderInfo, nullptr, &fragmentShader
    ) != VK_SUCCESS) {
        info << "Fragment Shader Module: FAIL\n";
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    info << "Fragment Shader Module: PASS\n";

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;

    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;

    if (vkCreatePipelineLayout(
        device, &pipelineLayoutInfo, nullptr, &pipelineLayout
    ) != VK_SUCCESS) {
        info << "Pipeline Layout: FAIL\n";
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    info << "Pipeline Layout: PASS\n";

    VkFramebufferCreateInfo framebufferInfo{};
    framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    framebufferInfo.renderPass = renderPass;
    framebufferInfo.attachmentCount = 1;
    framebufferInfo.pAttachments = &imageView;
    framebufferInfo.width = 64;
    framebufferInfo.height = 64;
    framebufferInfo.layers = 1;

    VkFramebuffer framebuffer = VK_NULL_HANDLE;

    if (vkCreateFramebuffer(
        device, &framebufferInfo, nullptr, &framebuffer
    ) != VK_SUCCESS) {
        info << "Framebuffer Creation: FAIL\n";
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        info << "Graphics Rendering Result: FAIL\n";
        return false;
    }

    info << "Framebuffer Creation: PASS\n";
    VkPipelineShaderStageCreateInfo shaderStages[2]{};
    shaderStages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    shaderStages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    shaderStages[0].module = vertexShader;
    shaderStages[0].pName = "main";
    shaderStages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    shaderStages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    shaderStages[1].module = fragmentShader;
    shaderStages[1].pName = "main";

    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkViewport viewport{};
    viewport.width = 64.0f;
    viewport.height = 64.0f;
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;

    VkRect2D scissor{};
    scissor.extent.width = 64;
    scissor.extent.height = 64;

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.pViewports = &viewport;
    viewportState.scissorCount = 1;
    viewportState.pScissors = &scissor;

    VkPipelineRasterizationStateCreateInfo rasterization{};
    rasterization.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterization.polygonMode = VK_POLYGON_MODE_FILL;
    rasterization.cullMode = VK_CULL_MODE_NONE;
    rasterization.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterization.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState blendAttachment{};
    blendAttachment.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo blending{};
    blending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blending.attachmentCount = 1;
    blending.pAttachments = &blendAttachment;

    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = shaderStages;
    pipelineInfo.pVertexInputState = &vertexInput;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterization;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pColorBlendState = &blending;
    pipelineInfo.layout = pipelineLayout;
    pipelineInfo.renderPass = renderPass;
    pipelineInfo.subpass = 0;

    VkPipeline graphicsPipeline = VK_NULL_HANDLE;

    if (vkCreateGraphicsPipelines(
        device, VK_NULL_HANDLE, 1, &pipelineInfo,
        nullptr, &graphicsPipeline
    ) != VK_SUCCESS) {
        info << "Graphics Pipeline Creation: FAIL\n";
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        info << "Graphics Rendering Result: FAIL\n";
        return false;
    }

    info << "Graphics Pipeline Creation: PASS\n";

    const VkDeviceSize pixelBufferSize = 64 * 64 * 4;

    VkBuffer readbackBuffer = VK_NULL_HANDLE;
    VkDeviceMemory readbackMemory = VK_NULL_HANDLE;

    VkBufferCreateInfo readbackInfo{};
    readbackInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    readbackInfo.size = pixelBufferSize;
    readbackInfo.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    readbackInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateBuffer(
        device, &readbackInfo, nullptr, &readbackBuffer
    ) != VK_SUCCESS) {
        info << "Readback Buffer Creation: FAIL\n";
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    VkMemoryRequirements readbackRequirements{};
    vkGetBufferMemoryRequirements(
        device, readbackBuffer, &readbackRequirements
    );

    uint32_t readbackMemoryType = findGraphicsMemoryType(
        gpu,
        readbackRequirements.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
        VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
    );

    if (readbackMemoryType == UINT32_MAX) {
        info << "Readback Memory Type: FAIL\n";
        vkDestroyBuffer(device, readbackBuffer, nullptr);
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    VkMemoryAllocateInfo readbackAllocation{};
    readbackAllocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    readbackAllocation.allocationSize = readbackRequirements.size;
    readbackAllocation.memoryTypeIndex = readbackMemoryType;

    if (vkAllocateMemory(
        device, &readbackAllocation, nullptr, &readbackMemory
    ) != VK_SUCCESS) {
        info << "Readback Memory Allocation: FAIL\n";
        vkDestroyBuffer(device, readbackBuffer, nullptr);
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    if (vkBindBufferMemory(
        device, readbackBuffer, readbackMemory, 0
    ) != VK_SUCCESS) {
        info << "Readback Memory Binding: FAIL\n";
        vkDestroyBuffer(device, readbackBuffer, nullptr);
        vkFreeMemory(device, readbackMemory, nullptr);
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    info << "Readback Buffer Creation: PASS\n";

    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkCommandPoolCreateInfo commandPoolInfo{};
    commandPoolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    commandPoolInfo.queueFamilyIndex = queueFamilyIndex;
    commandPoolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;

    if (vkCreateCommandPool(
        device, &commandPoolInfo, nullptr, &commandPool
    ) != VK_SUCCESS) {
                info << "Graphics Command Pool: FAIL\n";
        vkDestroyBuffer(device, readbackBuffer, nullptr);
        vkFreeMemory(device, readbackMemory, nullptr);
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    VkCommandBufferAllocateInfo commandBufferInfo{};
    commandBufferInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    commandBufferInfo.commandPool = commandPool;
    commandBufferInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    commandBufferInfo.commandBufferCount = 1;

    if (vkAllocateCommandBuffers(
        device, &commandBufferInfo, &commandBuffer
    ) != VK_SUCCESS) {
        info << "Graphics Command Buffer: FAIL\n";
        vkDestroyCommandPool(device, commandPool, nullptr);
        vkDestroyBuffer(device, readbackBuffer, nullptr);
        vkFreeMemory(device, readbackMemory, nullptr);
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    info << "Graphics Command Buffer: PASS\n";

    VkFence renderFence = VK_NULL_HANDLE;
    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;

    if (vkCreateFence(
        device, &fenceInfo, nullptr, &renderFence
    ) != VK_SUCCESS) {
        info << "Graphics Fence Creation: FAIL\n";
        vkDestroyCommandPool(device, commandPool, nullptr);
        vkDestroyBuffer(device, readbackBuffer, nullptr);
        vkFreeMemory(device, readbackMemory, nullptr);
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    info << "Graphics Fence Creation: PASS\n";

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
        info << "Graphics Command Recording: FAIL\n";
        vkDestroyFence(device, renderFence, nullptr);
        vkDestroyCommandPool(device, commandPool, nullptr);
        vkDestroyBuffer(device, readbackBuffer, nullptr);
        vkFreeMemory(device, readbackMemory, nullptr);
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    VkClearValue clearValue{};
    clearValue.color.float32[0] = 0.0f;
    clearValue.color.float32[1] = 0.0f;
    clearValue.color.float32[2] = 0.0f;
    clearValue.color.float32[3] = 1.0f;

    VkRenderPassBeginInfo renderBegin{};
    renderBegin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderBegin.renderPass = renderPass;
    renderBegin.framebuffer = framebuffer;
    renderBegin.renderArea.offset = {0, 0};
    renderBegin.renderArea.extent = {64, 64};
    renderBegin.clearValueCount = 1;
    renderBegin.pClearValues = &clearValue;

    vkCmdBeginRenderPass(
        commandBuffer, &renderBegin, VK_SUBPASS_CONTENTS_INLINE
    );

    vkCmdBindPipeline(
        commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, graphicsPipeline
    );

    vkCmdDraw(commandBuffer, 3, 1, 0, 0);
    vkCmdEndRenderPass(commandBuffer);

    info << "GPU Draw Command Recording: PASS\n";

    VkBufferImageCopy copyRegion{};
    copyRegion.bufferOffset = 0;
    copyRegion.bufferRowLength = 0;
    copyRegion.bufferImageHeight = 0;
    copyRegion.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    copyRegion.imageSubresource.mipLevel = 0;
    copyRegion.imageSubresource.baseArrayLayer = 0;
    copyRegion.imageSubresource.layerCount = 1;
    copyRegion.imageOffset = {0, 0, 0};
    copyRegion.imageExtent = {64, 64, 1};

    vkCmdCopyImageToBuffer(
        commandBuffer,
        image,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        readbackBuffer,
        1,
        &copyRegion
    );

    VkBufferMemoryBarrier readbackBarrier{};
    readbackBarrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
    readbackBarrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    readbackBarrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    readbackBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    readbackBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    readbackBarrier.buffer = readbackBuffer;
    readbackBarrier.offset = 0;
    readbackBarrier.size = pixelBufferSize;

    vkCmdPipelineBarrier(
        commandBuffer,
        VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_PIPELINE_STAGE_HOST_BIT,
        0,
        0, nullptr,
        1, &readbackBarrier,
        0, nullptr
    );

    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        info << "Graphics Command Buffer Finalization: FAIL\n";
        vkDestroyFence(device, renderFence, nullptr);
        vkDestroyCommandPool(device, commandPool, nullptr);
        vkDestroyBuffer(device, readbackBuffer, nullptr);
        vkFreeMemory(device, readbackMemory, nullptr);
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    info << "GPU Readback Command Recording: PASS\n";

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;

    if (vkQueueSubmit(graphicsQueue, 1, &submitInfo, renderFence) != VK_SUCCESS) {
        info << "Graphics Queue Submission: FAIL\n";
        vkDestroyFence(device, renderFence, nullptr);
        vkDestroyCommandPool(device, commandPool, nullptr);
        vkDestroyBuffer(device, readbackBuffer, nullptr);
        vkFreeMemory(device, readbackMemory, nullptr);
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    info << "Graphics Queue Submission: PASS\n";

    VkResult waitResult = vkWaitForFences(
        device, 1, &renderFence, VK_TRUE, UINT64_MAX
    );

    if (waitResult != VK_SUCCESS) {
        info << "Graphics GPU Completion: FAIL\n";
        info << "VkResult: " << waitResult << "\n";
        vkDeviceWaitIdle(device);
        vkDestroyFence(device, renderFence, nullptr);
        vkDestroyCommandPool(device, commandPool, nullptr);
        vkDestroyBuffer(device, readbackBuffer, nullptr);
        vkFreeMemory(device, readbackMemory, nullptr);
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    info << "Graphics GPU Completion: PASS\n";

    void* mappedPixels = nullptr;
    VkResult mapResult = vkMapMemory(
        device, readbackMemory, 0, pixelBufferSize, 0, &mappedPixels
    );

    if (mapResult != VK_SUCCESS) {
        info << "GPU Readback Memory Mapping: FAIL\n";
        info << "VkResult: " << mapResult << "\n";
        vkDestroyFence(device, renderFence, nullptr);
        vkDestroyCommandPool(device, commandPool, nullptr);
        vkDestroyBuffer(device, readbackBuffer, nullptr);
        vkFreeMemory(device, readbackMemory, nullptr);
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragmentShader, nullptr);
        vkDestroyShaderModule(device, vertexShader, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroyImageView(device, imageView, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, imageMemory, nullptr);
        return false;
    }

    const uint8_t* pixels = static_cast<const uint8_t*>(mappedPixels);
    size_t centerOffset = (32 * 64 + 32) * 4;

    uint32_t red = pixels[centerOffset];
    uint32_t green = pixels[centerOffset + 1];
    uint32_t blue = pixels[centerOffset + 2];
    uint32_t alpha = pixels[centerOffset + 3];

    info << "Center Pixel: "
         << red << ", "
         << green << ", "
         << blue << ", "
         << alpha << "\n";

    bool pixelPass =
        red >= 49 && red <= 53 &&
        green >= 177 && green <= 181 &&
        blue >= 253 && blue <= 255 &&
        alpha == 255;

    vkUnmapMemory(device, readbackMemory);

    info << "GPU Readback Memory Mapping: PASS\n";
    info << "Graphics Pixel Validation: "
         << (pixelPass ? "PASS" : "FAIL") << "\n";
    info << "Graphics Rendering Result: "
         << (pixelPass ? "PASS" : "FAIL") << "\n";








    vkDestroyFence(device, renderFence, nullptr);
    vkDestroyCommandPool(device, commandPool, nullptr);
    vkDestroyBuffer(device, readbackBuffer, nullptr);
    vkFreeMemory(device, readbackMemory, nullptr);
    vkDestroyPipeline(device, graphicsPipeline, nullptr);
    vkDestroyFramebuffer(device, framebuffer, nullptr);
    vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
    vkDestroyShaderModule(device, fragmentShader, nullptr);
    vkDestroyShaderModule(device, vertexShader, nullptr);
    vkDestroyRenderPass(device, renderPass, nullptr);
    vkDestroyImageView(device, imageView, nullptr);
    vkDestroyImage(device, image, nullptr);
    vkFreeMemory(device, imageMemory, nullptr);

    return pixelPass;
}
