#include <jni.h>
#include <vulkan/vulkan.h>
#include <string>
#include <vector>

extern "C"
JNIEXPORT jstring JNICALL
Java_com_malicompatibility_MainActivity_getGpuInfo(
        JNIEnv* env,
        jobject /* this */) {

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
        return env->NewStringUTF("Vulkan instance creation failed.");
    }

    uint32_t count = 0;

    result = vkEnumeratePhysicalDevices(
        instance, &count, nullptr
    );

    if (result != VK_SUCCESS || count == 0) {
        vkDestroyInstance(instance, nullptr);
        return env->NewStringUTF("No Vulkan GPU detected.");
    }

    std::vector<VkPhysicalDevice> devices(count);

    result = vkEnumeratePhysicalDevices(
        instance, &count, devices.data()
    );

    if (result != VK_SUCCESS) {
        vkDestroyInstance(instance, nullptr);
        return env->NewStringUTF("GPU enumeration failed.");
    }

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(devices[0], &properties);

    std::string info =
        "GPU: " + std::string(properties.deviceName) +
        "\nVulkan API: " +
        std::to_string(VK_VERSION_MAJOR(properties.apiVersion)) +
        "." +
        std::to_string(VK_VERSION_MINOR(properties.apiVersion)) +
        "." +
        std::to_string(VK_VERSION_PATCH(properties.apiVersion));

    vkDestroyInstance(instance, nullptr);

    return env->NewStringUTF(info.c_str());
}
