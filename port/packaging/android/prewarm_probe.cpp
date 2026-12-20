// A warm probe reads the pack header, file metadata and completion stamp. A cache
// miss loads the game library and creates the logical device and shader modules.
#include <jni.h>
#include <vulkan/vulkan.h>
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "../../shaders/shader_pack.h"
#include "../../sdk/d3d/pipeline_cache.h"
#include "../../sdk/d3d/vulkan_profile.h"

namespace {
uint64_t mix(uint64_t hash, const void *bytes, size_t length)
{
    const auto *p = static_cast<const unsigned char *>(bytes);
    while (length--) hash = (hash ^ *p++) * UINT64_C(1099511628211);
    return hash;
}

uint64_t file_identity(uint64_t hash, const std::string &path)
{
    struct stat st = {};
    stat(path.c_str(), &st);
    const uint64_t identity[] = {st.st_ino, (uint64_t)st.st_size, (uint64_t)st.st_ctim.tv_sec,
                                 (uint64_t)st.st_ctim.tv_nsec, (uint64_t)st.st_mtim.tv_sec,
                                 (uint64_t)st.st_mtim.tv_nsec};
    return mix(mix(hash, path.c_str(), path.size() + 1), identity, sizeof(identity));
}

struct Driver {
    uint64_t identity = 0;
    std::string error;
};

// Use a 1.0 instance on older Android loaders so their physical devices can still
// be named. Only call the 1.1+ query functions after both version checks pass.
Driver probe_driver()
{
    uint32_t loader = VK_API_VERSION_1_0;
    auto enumerate_version = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
        vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkEnumerateInstanceVersion"));
    if (enumerate_version) enumerate_version(&loader);
    VkApplicationInfo app = {VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion = loader < VK_API_VERSION_1_3 ? loader : VK_API_VERSION_1_3;
    VkInstanceCreateInfo info = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    info.pApplicationInfo = &app;
    VkInstance instance;
    if (vkCreateInstance(&info, nullptr, &instance) != VK_SUCCESS)
        return {0, "Android could not start Vulkan. Check for a system update and restart your phone."};
    uint32_t extension_count = 0;
    vkEnumerateInstanceExtensionProperties(nullptr, &extension_count, nullptr);
    std::vector<VkExtensionProperties> instance_extensions(extension_count);
    bool surface = false, android_surface = false;
    if (extension_count && vkEnumerateInstanceExtensionProperties(nullptr, &extension_count, instance_extensions.data()) == VK_SUCCESS) {
        for (const auto &e : instance_extensions) {
            surface |= !strcmp(e.extensionName, VK_KHR_SURFACE_EXTENSION_NAME);
            android_surface |= !strcmp(e.extensionName, "VK_KHR_android_surface");
        }
    }
    Driver result = {0, "Android could not find a Vulkan GPU. Check for a system update and restart your phone."};
    uint32_t count = 0;
    vkEnumeratePhysicalDevices(instance, &count, nullptr);
    std::vector<VkPhysicalDevice> devices(count);
    if (count && vkEnumeratePhysicalDevices(instance, &count, devices.data()) == VK_SUCCESS) {
        for (auto device : devices) {
            VkPhysicalDeviceProperties p;
            vkGetPhysicalDeviceProperties(device, &p);
            const char *missing = nullptr;
            if (p.apiVersion < VK_API_VERSION_1_1 || loader < VK_API_VERSION_1_1) {
                missing = "Vulkan 1.1";
            } else {
                uint32_t effective_api = loader < p.apiVersion ? loader : p.apiVersion;
                if (effective_api > VK_API_VERSION_1_3) effective_api = VK_API_VERSION_1_3;
                uint32_t n = 0;
                vkEnumerateDeviceExtensionProperties(device, nullptr, &n, nullptr);
                std::vector<VkExtensionProperties> extensions(n);
                auto has_ext = [&](const char *name) {
                    for (const auto &e : extensions)
                        if (!strcmp(e.extensionName, name)) return true;
                    return false;
                };
                if (n) vkEnumerateDeviceExtensionProperties(device, nullptr, &n, extensions.data());
                const bool swapchain = has_ext(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
                const bool has_scalar = effective_api >= VK_API_VERSION_1_2 ||
                                        has_ext(VK_EXT_SCALAR_BLOCK_LAYOUT_EXTENSION_NAME);
                const bool has_dyn_render = effective_api >= VK_API_VERSION_1_3 ||
                                            has_ext(VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME);
                const bool has_sync2 = effective_api >= VK_API_VERSION_1_3 ||
                                       has_ext(VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME);
                const bool has_demote = effective_api >= VK_API_VERSION_1_3 ||
                                        has_ext(VK_EXT_SHADER_DEMOTE_TO_HELPER_INVOCATION_EXTENSION_NAME);
                const bool has_eds1 = effective_api >= VK_API_VERSION_1_3 ||
                                      has_ext(VK_EXT_EXTENDED_DYNAMIC_STATE_EXTENSION_NAME);
                const bool has_eds2 = effective_api >= VK_API_VERSION_1_3 ||
                                      has_ext(VK_EXT_EXTENDED_DYNAMIC_STATE_2_EXTENSION_NAME);
                const bool has_bda = effective_api >= VK_API_VERSION_1_2 ||
                                     has_ext(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME);

                s_device_features f;
                chain_features_for_version(&f, effective_api, has_scalar, has_dyn_render, has_sync2, has_demote,
                                           has_eds1, has_eds2, has_bda);
                vkGetPhysicalDeviceFeatures2(device, &f.features);
                normalize_features(&f, effective_api);

                VkPhysicalDeviceDescriptorIndexingProperties indexing = {};
                if (effective_api >= VK_API_VERSION_1_2) {
                    indexing.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_PROPERTIES;
                    VkPhysicalDeviceProperties2 props = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &indexing};
                    vkGetPhysicalDeviceProperties2(device, &props);
                }
                n = 0;
                vkGetPhysicalDeviceQueueFamilyProperties(device, &n, nullptr);
                std::vector<VkQueueFamilyProperties> queues(n);
                vkGetPhysicalDeviceQueueFamilyProperties(device, &n, queues.data());
                bool graphics = false;
                for (const auto &q : queues) graphics |= vulkan_profile::graphics_compute(q);
                if (!graphics) missing = "a combined graphics and compute queue";
                if (!missing) missing = vulkan_profile::format_requirement(device, vkGetPhysicalDeviceFormatProperties);
                if (!missing && !surface) missing = "screen presentation (VK_KHR_surface)";
                if (!missing && !android_surface) missing = "Android screen presentation (VK_KHR_android_surface)";
                if (!missing && !swapchain) missing = "screen presentation (VK_KHR_swapchain)";
                if (!missing)
                    missing = vulkan_profile::requirement(f, p.limits, indexing, vulkan_profile::performance, effective_api);
            }
            if (missing) {
                if (!result.identity) {
                    char detail[640];
                    snprintf(detail, sizeof(detail),
                             "Your GPU (%s, Vulkan %u.%u) lacks %s. Check for an Android system update, or use another device.",
                             p.deviceName, VK_VERSION_MAJOR(p.apiVersion), VK_VERSION_MINOR(p.apiVersion), missing);
                    result.error = detail;
                }
                continue;
            }
            const uint32_t id[] = {p.vendorID, p.deviceID, p.driverVersion};
            uint64_t hash = result.identity ? result.identity : UINT64_C(14695981039346656037);
            result.identity = mix(mix(hash, id, sizeof(id)), p.pipelineCacheUUID, VK_UUID_SIZE);
            result.error.clear();
        }
    }
    vkDestroyInstance(instance, nullptr);
    return result;
}

std::string path(JNIEnv *env, jstring value)
{
    const char *text = env->GetStringUTFChars(value, nullptr);
    if (!text) return {};
    std::string result(text);
    env->ReleaseStringUTFChars(value, text);
    return result;
}
}

extern "C" JNIEXPORT jlong JNICALL Java_io_github_summers_1aaron_halo3odst_PipelinePrewarm_probe(
    JNIEnv *env, jclass, jstring packPath, jstring dataPath, jstring contentPath, jstring apkPath)
{
    const auto pack = path(env, packPath), data = path(env, dataPath), content = path(env, contentPath);
    const auto apk = path(env, apkPath);
    if (env->ExceptionCheck()) return 0;
    union { s_shader_pack_file_header source; s_shader_pack_file_header_v3 original; } header = {};
    FILE *f = fopen(pack.c_str(), "rb");
    const size_t size = f ? fread(&header, 1, sizeof(header), f) : 0;
    if (f) fclose(f);
    if (size < sizeof(header.source) || header.source.magic != SHADER_PACK_MAGIC) {
        env->ThrowNew(env->FindClass("java/io/IOException"), "Cannot read the selected shader pack.");
        return 0;
    }
    if (header.source.version != SHADER_PACK_VERSION) {
        env->ThrowNew(env->FindClass("io/github/summers_aaron/halo3odst/PipelinePrewarm$IncompatibleGpu"),
                      "Android supports Performance shaders only.");
        return 0;
    }
    static Driver driver;
    if (!driver.identity) driver = probe_driver();
    if (!driver.identity) {
        env->ThrowNew(env->FindClass("io/github/summers_aaron/halo3odst/PipelinePrewarm$IncompatibleGpu"),
                      driver.error.c_str());
        return 0;
    }
    const uint32_t crc = header.source.table_crc32;
    char seed[64], cache[64];
    pipeline_seed_filename(seed, 0, crc);
    vulkan_cache_filename(cache, 0, crc);
    // The APK identity covers both its seed and renderer code. Updater/importer publish external files by rename.
    uint64_t stamp = file_identity(file_identity(driver.identity, apk), pack);
    stamp = file_identity(stamp, pack.substr(0, pack.rfind('/') + 1) + seed);
    stamp = file_identity(stamp, content + "/" + seed) | 1;
    const auto cache_path = data + "/" + cache;
    f = fopen(cache_path.c_str(), "rb");
    if (f) {
        const bool warm = read_pipeline_stamp(cache_path.c_str(), f) == stamp;
        fclose(f);
        if (warm) return 0;
    }
    return (jlong)stamp;
}
