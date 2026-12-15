
#include <jni.h>
#include <vulkan/vulkan.h>
#include <string>
#include <vector>
#include <sstream>

extern "C"
JNIEXPORT jstring JNICALL
Java_com_malicompatibility_MainActivity_getGpuInfo(
        JNIEnv* env,
        jobject /* this */) {

    std::ostringstream info;

    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "MaliCompatibility";
    appInfo.apiVersion = VK_API_VERSION_1_0;

    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;

    VkInstance instance = VK_NULL_HANDLE;

    VkResult result = vkCreateInstance(
        &createInfo, nullptr, &instance
    );

    if (result != VK_SUCCESS) {
        return env->NewStringUTF(
            "ERROR: Vulkan instance creation failed."
        );
    }

    uint32_t deviceCount = 0;

    result = vkEnumeratePhysicalDevices(
        instance, &deviceCount, nullptr
    );

    if (result != VK_SUCCESS || deviceCount == 0) {
        vkDestroyInstance(instance, nullptr);
        return env->NewStringUTF(
            "ERROR: No Vulkan GPU detected."
        );
    }

    std::vector<VkPhysicalDevice> devices(deviceCount);

    result = vkEnumeratePhysicalDevices(
        instance, &deviceCount, devices.data()
    );

    if (result != VK_SUCCESS) {
        vkDestroyInstance(instance, nullptr);
        return env->NewStringUTF(
            "ERROR: GPU enumeration failed."
        );
    }

    VkPhysicalDevice gpu = devices[0];

        uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(
        gpu, &queueFamilyCount, nullptr
    );

    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(
        gpu, &queueFamilyCount, queueFamilies.data()
    );

    uint32_t selectedQueueFamily = UINT32_MAX;

    for (uint32_t i = 0; i < queueFamilyCount; i++) {
        if (queueFamilies[i].queueCount > 0 &&
            (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) {
            selectedQueueFamily = i;
            break;
        }
    }

    if (selectedQueueFamily == UINT32_MAX) {
        vkDestroyInstance(instance, nullptr);
        return env->NewStringUTF("No graphics queue family available.");
    }
    float queuePriority = 1.0f;

    VkDeviceQueueCreateInfo queueCreateInfo{};
    queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueCreateInfo.queueFamilyIndex = selectedQueueFamily;
    queueCreateInfo.queueCount = 1;
    queueCreateInfo.pQueuePriorities = &queuePriority;

    VkDeviceCreateInfo deviceCreateInfo{};
    deviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    deviceCreateInfo.queueCreateInfoCount = 1;
    deviceCreateInfo.pQueueCreateInfos = &queueCreateInfo;

    VkDevice logicalDevice = VK_NULL_HANDLE;

    VkResult deviceResult = vkCreateDevice(
        gpu, &deviceCreateInfo, nullptr, &logicalDevice
    );

    if (deviceResult != VK_SUCCESS) {
        vkDestroyInstance(instance, nullptr);
        return env->NewStringUTF("Logical Device Creation: FAIL");
    }

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(gpu, &properties);

    VkPhysicalDeviceFeatures features{};
    vkGetPhysicalDeviceFeatures(gpu, &features);

    info << "=== MALI COMPATIBILITY ===\n\n";

    info << "[GPU INFORMATION]\n";
    info << "GPU: " << properties.deviceName << "\n";
    info << "Vendor ID: " << properties.vendorID << "\n";
    info << "Device ID: " << properties.deviceID << "\n";
    info << "Driver Version: " << properties.driverVersion << "\n";

    info << "Vulkan API: "
         << VK_VERSION_MAJOR(properties.apiVersion) << "."
         << VK_VERSION_MINOR(properties.apiVersion) << "."
         << VK_VERSION_PATCH(properties.apiVersion) << "\n\n";

    info << "[GPU LIMITS]\n";
    info << "Max 2D Texture: "
         << properties.limits.maxImageDimension2D << "\n";

    info << "Max 3D Texture: "
         << properties.limits.maxImageDimension3D << "\n";

    info << "Max Cube Texture: "
         << properties.limits.maxImageDimensionCube << "\n";

    info << "Max Bound Descriptor Sets: "
         << properties.limits.maxBoundDescriptorSets << "\n";

    info << "Max Compute Workgroup Invocations: "
         << properties.limits.maxComputeWorkGroupInvocations << "\n\n";

    info << "[QUEUE FAMILIES]\n";

    uint32_t queueCount = 0;

    vkGetPhysicalDeviceQueueFamilyProperties(
        gpu, &queueCount, nullptr
    );

    std::vector<VkQueueFamilyProperties> queues(queueCount);

    vkGetPhysicalDeviceQueueFamilyProperties(
        gpu, &queueCount, queues.data()
    );

    for (uint32_t i = 0; i < queueCount; i++) {
        info << "Queue " << i << ": "
             << queues[i].queueCount << " queues";

        if (queues[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)
            info << " [GRAPHICS]";

        if (queues[i].queueFlags & VK_QUEUE_COMPUTE_BIT)
            info << " [COMPUTE]";

        if (queues[i].queueFlags & VK_QUEUE_TRANSFER_BIT)
            info << " [TRANSFER]";

        info << "\n";
    }

    info << "\n[GPU MEMORY]\n";

    VkPhysicalDeviceMemoryProperties memory{};

    vkGetPhysicalDeviceMemoryProperties(gpu, &memory);

    info << "Memory Heaps: " << memory.memoryHeapCount << "\n";

    for (uint32_t i = 0; i < memory.memoryHeapCount; i++) {
        double sizeMB =
            static_cast<double>(memory.memoryHeaps[i].size)
            / (1024.0 * 1024.0);

        info << "Heap " << i << ": "
             << static_cast<unsigned long long>(sizeMB)
             << " MB";

        if (memory.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)
            info << " [DEVICE LOCAL]";

        info << "\n";
    }

    info << "\n[FEATURE SUPPORT]\n";

    info << "Geometry Shader: "
         << (features.geometryShader ? "YES" : "NO") << "\n";

    info << "Tessellation Shader: "
         << (features.tessellationShader ? "YES" : "NO") << "\n";

    info << "Texture Compression ASTC LDR: "
         << (features.textureCompressionASTC_LDR ? "YES" : "NO") << "\n";

    info << "Texture Compression BC: "
         << (features.textureCompressionBC ? "YES" : "NO") << "\n";

    info << "Texture Compression ETC2: "
         << (features.textureCompressionETC2 ? "YES" : "NO") << "\n";

    info << "Shader Int64: "
         << (features.shaderInt64 ? "YES" : "NO") << "\n";

    info << "Multi Draw Indirect: "
         << (features.multiDrawIndirect ? "YES" : "NO") << "\n";

    info << "\n[DEVICE EXTENSIONS]\n";

    uint32_t extensionCount = 0;

    result = vkEnumerateDeviceExtensionProperties(
        gpu, nullptr, &extensionCount, nullptr
    );

    if (result == VK_SUCCESS && extensionCount > 0) {
        std::vector<VkExtensionProperties> extensions(
            extensionCount
        );

        result = vkEnumerateDeviceExtensionProperties(
            gpu, nullptr, &extensionCount, extensions.data()
        );

        if (result == VK_SUCCESS) {
            info << "Extension Count: " << extensionCount << "\n";

            for (uint32_t i = 0; i < extensionCount; i++) {
                info << "- " << extensions[i].extensionName << "\n";
            }
        }
    } else {
        info << "Extension enumeration failed.\n";
    }
    info << "\n[VULKAN BUFFER TEST]\n";

    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = 1024;
    bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
                       VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkBuffer testBuffer = VK_NULL_HANDLE;

    VkResult bufferResult = vkCreateBuffer(
        logicalDevice,
        &bufferInfo,
        nullptr,
        &testBuffer
    );

    if (bufferResult == VK_SUCCESS) {
        info << "Buffer Creation: PASS\n";
        info << "Buffer Size: 1024 bytes\n";

        VkMemoryRequirements memRequirements{};
        vkGetBufferMemoryRequirements(
            logicalDevice,
            testBuffer,
            &memRequirements
        );

        info << "Required Memory Size: "
             << memRequirements.size << " bytes\n";
        info << "Memory Alignment: "
             << memRequirements.alignment << " bytes\n";
        info << "Memory Type Bits: "
             << memRequirements.memoryTypeBits << "\n";

        VkPhysicalDeviceMemoryProperties memoryProperties{};
        vkGetPhysicalDeviceMemoryProperties(
            gpu,
            &memoryProperties
        );

        uint32_t memoryTypeIndex = UINT32_MAX;

        for (uint32_t i = 0; i < memoryProperties.memoryTypeCount; i++) {
            if ((memRequirements.memoryTypeBits & (1u << i)) &&
                (memoryProperties.memoryTypes[i].propertyFlags &
                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) &&
                (memoryProperties.memoryTypes[i].propertyFlags &
                 VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) {
                memoryTypeIndex = i;
                break;
            }
        }

        VkDeviceMemory bufferMemory = VK_NULL_HANDLE;

        if (memoryTypeIndex != UINT32_MAX) {
            info << "Compatible Memory Type: "
                 << memoryTypeIndex << "\n";

            VkMemoryAllocateInfo allocInfo{};
            allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            allocInfo.allocationSize = memRequirements.size;
            allocInfo.memoryTypeIndex = memoryTypeIndex;

            VkResult allocResult = vkAllocateMemory(
                logicalDevice,
                &allocInfo,
                nullptr,
                &bufferMemory
            );

            if (allocResult == VK_SUCCESS) {
                info << "Memory Allocation: PASS\n";

                VkResult bindResult = vkBindBufferMemory(
                    logicalDevice,
                    testBuffer,
                    bufferMemory,
                    0
                );

                if (bindResult == VK_SUCCESS) {
                    info << "Buffer Memory Binding: PASS\n";

                    void* mappedData = nullptr;
                    VkResult mapResult = vkMapMemory(
                        logicalDevice,
                        bufferMemory,
                        0,
                        memRequirements.size,
                        0,
                        &mappedData
                    );

                    if (mapResult == VK_SUCCESS) {
                        uint32_t* testData = static_cast<uint32_t*>(mappedData);
                        testData[0] = 0x12345678;

                        if (testData[0] == 0x12345678) {
                            info << "Memory Mapping: PASS\n";
                            info << "CPU Write/Read Test: PASS\n";
                        } else {
                            info << "CPU Write/Read Test: FAIL\n";
                        }

                        vkUnmapMemory(logicalDevice, bufferMemory);
                    } else {
                        info << "Memory Mapping: FAIL\n";
                        info << "VkResult: " << mapResult << "\n";
                    }
                } else {
                    info << "Buffer Memory Binding: FAIL\n";
                    info << "VkResult: " << bindResult << "\n";
                }
            } else {
                info << "Memory Allocation: FAIL\n";
                info << "VkResult: " << allocResult << "\n";
            }
        } else {
            info << "Compatible Memory Type: NOT FOUND\n";
        }

        vkDestroyBuffer(logicalDevice, testBuffer, nullptr);

        if (bufferMemory != VK_NULL_HANDLE) {
            vkFreeMemory(logicalDevice, bufferMemory, nullptr);
        }
    } else {
        info << "Buffer Creation: FAIL\n";
        info << "VkResult: " << bufferResult << "\n";
    }

    vkDestroyDevice(logicalDevice, nullptr);
    vkDestroyInstance(instance, nullptr);

    return env->NewStringUTF(info.str().c_str());
}
