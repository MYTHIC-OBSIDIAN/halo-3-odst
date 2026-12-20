// port/sdk/d3d/vulkan_swapchain.cpp: window-system surfaces, swapchain lifecycle, Android preTransform
// rotation detection, and hardened acquire/present/surface-loss recovery.
#include "vulkan_internal.h"
#include "gpu_crt.h"
#include "gpu_host.h"

static VkResult surface_created(s_vulkan_backend *backend, VkResult result, const char *function)
{
    if (result != VK_SUCCESS) {
        vulkan_log(backend, "vulkan: %s failed: %s", function, vulkan_result_string(result));
        return result;
    }
    VkBool32 supported = VK_FALSE;
    backend->vk.vkGetPhysicalDeviceSurfaceSupportKHR(backend->physical_device, backend->queue_family, backend->surface,
                                                     &supported);
    if (!supported) {
        vulkan_log(backend, "vulkan: the graphics queue cannot present to this surface");
        vulkan_surface_destroy(backend);
        return VK_ERROR_INCOMPATIBLE_DISPLAY_KHR;
    }
    return VK_SUCCESS;
}

static bool surface_available(s_vulkan_backend *backend, uint32_t window_system, bool has_create_function)
{
    if (!backend->presentation || backend->window_system != window_system || !has_create_function) {
        vulkan_log(backend, "vulkan: no presentation for this window system (the backend was created for %u)",
                   backend->window_system);
        return false;
    }
    if (backend->surface != VK_NULL_HANDLE) {
        vulkan_log(backend, "vulkan: the backend already has a surface");
        return false;
    }
    return true;
}

extern "C" VkResult vulkan_surface_create_win32(s_vulkan_backend *backend, void *hinstance, void *hwnd)
{
    if (!surface_available(backend, k_vulkan_window_system_win32, backend->vk.vkCreateWin32SurfaceKHR != 0))
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    VkWin32SurfaceCreateInfoKHR create = {};
    create.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
    create.hinstance = hinstance;
    create.hwnd = hwnd;
    return surface_created(backend, backend->vk.vkCreateWin32SurfaceKHR(backend->instance, &create, 0, &backend->surface),
                           "vkCreateWin32SurfaceKHR");
}

extern "C" VkResult vulkan_surface_create_xlib(s_vulkan_backend *backend, void *display, unsigned long window)
{
    if (!surface_available(backend, k_vulkan_window_system_xlib, backend->vk.vkCreateXlibSurfaceKHR != 0))
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    VkXlibSurfaceCreateInfoKHR create = {};
    create.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
    create.dpy = (struct _XDisplay *)display;
    create.window = window;
    return surface_created(backend, backend->vk.vkCreateXlibSurfaceKHR(backend->instance, &create, 0, &backend->surface),
                           "vkCreateXlibSurfaceKHR");
}

extern "C" VkResult vulkan_surface_create_xcb(s_vulkan_backend *backend, void *connection, uint32_t window)
{
    if (!surface_available(backend, k_vulkan_window_system_xcb, backend->vk.vkCreateXcbSurfaceKHR != 0))
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    VkXcbSurfaceCreateInfoKHR create = {};
    create.sType = VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR;
    create.connection = (struct xcb_connection_t *)connection;
    create.window = window;
    return surface_created(backend, backend->vk.vkCreateXcbSurfaceKHR(backend->instance, &create, 0, &backend->surface),
                           "vkCreateXcbSurfaceKHR");
}

extern "C" VkResult vulkan_surface_create_wayland(s_vulkan_backend *backend, void *display, void *surface)
{
    if (!surface_available(backend, k_vulkan_window_system_wayland, backend->vk.vkCreateWaylandSurfaceKHR != 0))
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    VkWaylandSurfaceCreateInfoKHR create = {};
    create.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR;
    create.display = (struct wl_display *)display;
    create.surface = (struct wl_surface *)surface;
    return surface_created(backend,
                           backend->vk.vkCreateWaylandSurfaceKHR(backend->instance, &create, 0, &backend->surface),
                           "vkCreateWaylandSurfaceKHR");
}

extern "C" VkResult vulkan_surface_create_android(s_vulkan_backend *backend, void *window)
{
    if (!window || !surface_available(backend, k_vulkan_window_system_android, backend->vk.vkCreateAndroidSurfaceKHR != 0))
        return VK_ERROR_INITIALIZATION_FAILED;
    VkAndroidSurfaceCreateInfoKHR create = {};
    create.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
    create.window = static_cast<ANativeWindow *>(window);
    return surface_created(backend, backend->vk.vkCreateAndroidSurfaceKHR(backend->instance, &create, 0, &backend->surface),
                           "vkCreateAndroidSurfaceKHR");
}

extern "C" VkResult vulkan_surface_create_headless(s_vulkan_backend *backend)
{
    if (!surface_available(backend, k_vulkan_window_system_headless,
                           backend->vk.vkCreateHeadlessSurfaceEXT != 0))
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    VkHeadlessSurfaceCreateInfoEXT create = {};
    create.sType = VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT;
    return surface_created(backend, backend->vk.vkCreateHeadlessSurfaceEXT(backend->instance, &create, 0, &backend->surface),
                           "vkCreateHeadlessSurfaceEXT");
}

extern "C" void vulkan_surface_destroy(s_vulkan_backend *backend)
{
    if (backend->surface == VK_NULL_HANDLE)
        return;
    vulkan_swapchain_destroy(backend);
    backend->vk.vkDestroySurfaceKHR(backend->instance, backend->surface, 0);
    backend->surface = VK_NULL_HANDLE;
}

static void release_swapchain_images(s_vulkan_backend *backend)
{
    backend->image_pass_epoch++;
    for (uint32_t i = 0; i < backend->swapchain_image_count; i++) {
        if (backend->swapchain_views && backend->swapchain_views[i] != VK_NULL_HANDLE)
            backend->vk.vkDestroyImageView(backend->device, backend->swapchain_views[i], 0);
        backend->vk.vkDestroySemaphore(backend->device, backend->present_semaphores[i], 0);
    }
    free(backend->swapchain_images);
    free(backend->swapchain_views);
    free(backend->swapchain_layouts);
    free(backend->present_semaphores);
    backend->swapchain_images = 0;
    backend->swapchain_views = 0;
    backend->swapchain_layouts = 0;
    backend->present_semaphores = 0;
    backend->swapchain_image_count = 0;
    backend->swapchain_width = 0;
    backend->swapchain_height = 0;
    backend->swapchain_format = 0;
    backend->swapchain_pre_transform = 0;
    backend->swapchain_transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
}

extern "C" VkResult vulkan_swapchain_create(s_vulkan_backend *backend, uint32_t width, uint32_t height, uint32_t vsync)
{
    s_vulkan_functions &vk = backend->vk;
    if (backend->surface == VK_NULL_HANDLE || vk.vkCreateSwapchainKHR == 0) {
        vulkan_log(backend, "vulkan: vulkan_swapchain_create without a surface");
        return VK_ERROR_SURFACE_LOST_KHR;
    }
    VkSurfaceCapabilitiesKHR capabilities;
    VkResult result = vk.vkGetPhysicalDeviceSurfaceCapabilitiesKHR(backend->physical_device, backend->surface, &capabilities);
    if (result != VK_SUCCESS) {
        vulkan_log(backend, "vulkan: surface capabilities: %s", vulkan_result_string(result));
        return result;
    }
    if ((capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) == 0) {
        vulkan_log(backend, "vulkan: the surface's images cannot be blitted to (no TRANSFER_DST usage)");
        return VK_ERROR_FORMAT_NOT_SUPPORTED;
    }
    // Format: B8G8R8A8 or R8G8B8A8 UNORM (the game does its own gamma), else whatever comes first.
    uint32_t format_count = 0;
    vk.vkGetPhysicalDeviceSurfaceFormatsKHR(backend->physical_device, backend->surface, &format_count, 0);
    VkSurfaceFormatKHR *formats = (VkSurfaceFormatKHR *)calloc(format_count + 1, sizeof(VkSurfaceFormatKHR));
    if (formats == 0)
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    vk.vkGetPhysicalDeviceSurfaceFormatsKHR(backend->physical_device, backend->surface, &format_count, formats);
    if (format_count == 0) {
        free(formats);
        vulkan_log(backend, "vulkan: the surface reports no formats");
        return VK_ERROR_FORMAT_NOT_SUPPORTED;
    }
    VkSurfaceFormatKHR surface_format = formats[0];
    for (uint32_t i = 0; i < format_count; i++)
        if ((formats[i].format == VK_FORMAT_B8G8R8A8_UNORM || formats[i].format == VK_FORMAT_R8G8B8A8_UNORM) &&
            formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            surface_format = formats[i];
            break;
        }
    free(formats);
    // Present mode: FIFO (always there) with vsync; otherwise IMMEDIATE (avoids Windows DWM/Optimus MAILBOX caps
    // and minimizes latency), else MAILBOX, else FIFO.
    VkPresentModeKHR present_mode = VK_PRESENT_MODE_FIFO_KHR;
    if (!vsync) {
        uint32_t mode_count = 0;
        vk.vkGetPhysicalDeviceSurfacePresentModesKHR(backend->physical_device, backend->surface, &mode_count, 0);
        VkPresentModeKHR *modes = (VkPresentModeKHR *)calloc(mode_count + 1, sizeof(VkPresentModeKHR));
        if (modes != 0) {
            vk.vkGetPhysicalDeviceSurfacePresentModesKHR(backend->physical_device, backend->surface, &mode_count, modes);
            for (uint32_t i = 0; i < mode_count; i++)
                if (modes[i] == VK_PRESENT_MODE_IMMEDIATE_KHR ||
                    (modes[i] == VK_PRESENT_MODE_MAILBOX_KHR && present_mode == VK_PRESENT_MODE_FIFO_KHR))
                    present_mode = modes[i];
            free(modes);
        }
    }
    VkExtent2D extent = capabilities.currentExtent;
    if (extent.width == 0xffffffffu) {
        uint32_t ew = width, eh = height;
        const uint32_t max_w = capabilities.maxImageExtent.width;
        const uint32_t max_h = capabilities.maxImageExtent.height;
        if (ew > max_w && max_w != 0u) {
            eh = (uint32_t)(((uint64_t)eh * max_w + ew / 2u) / (ew != 0u ? ew : 1u));
            ew = max_w;
        }
        if (eh > max_h && max_h != 0u) {
            ew = (uint32_t)(((uint64_t)ew * max_h + eh / 2u) / (eh != 0u ? eh : 1u));
            eh = max_h;
        }
        extent.width = ew < capabilities.minImageExtent.width ? capabilities.minImageExtent.width
                       : ew > max_w ? max_w : ew;
        extent.height = eh < capabilities.minImageExtent.height ? capabilities.minImageExtent.height
                        : eh > max_h ? max_h : eh;
    }
    // Minimized windows (Windows DWM, Wayland, Android pause) report 0x0 extent; avoid illegal 0x0 swapchains.
    if (extent.width == 0u || extent.height == 0u)
        return VK_NOT_READY;

    uint32_t image_count = capabilities.minImageCount + 1;
    if (image_count < backend->frame_count + 1u)
        image_count = backend->frame_count + 1u;
    if (capabilities.maxImageCount != 0 && image_count > capabilities.maxImageCount)
        image_count = capabilities.maxImageCount;
    VkCompositeAlphaFlagBitsKHR composite = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if ((capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) == 0)
        composite = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;

    VkSurfaceTransformFlagBitsKHR pre_transform =
        (capabilities.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) != 0
            ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR
            : capabilities.currentTransform;
    uint32_t pre_transform_mode = 0u;
    if (backend->window_system == k_vulkan_window_system_android && backend->pre_transform_enabled != 0) {
        const VkSurfaceTransformFlagBitsKHR ct = capabilities.currentTransform;
        if ((capabilities.supportedTransforms & ct) != 0 &&
            (ct == VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR ||
             ct == VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR ||
             ct == VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR ||
             ct == VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR)) {
            pre_transform = ct;
            if (ct == VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR) pre_transform_mode = 1u;
            else if (ct == VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR) pre_transform_mode = 2u;
            else if (ct == VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR) pre_transform_mode = 3u;
        }
    }
    if ((pre_transform_mode == 1u || pre_transform_mode == 3u) &&
        capabilities.currentExtent.width != 0xffffffffu) {
        const uint32_t tmp = extent.width;
        extent.width = extent.height;
        extent.height = tmp;
        if (extent.width < capabilities.minImageExtent.width) extent.width = capabilities.minImageExtent.width;
        if (extent.width > capabilities.maxImageExtent.width) extent.width = capabilities.maxImageExtent.width;
        if (extent.height < capabilities.minImageExtent.height) extent.height = capabilities.minImageExtent.height;
        if (extent.height > capabilities.maxImageExtent.height) extent.height = capabilities.maxImageExtent.height;
    }

    const uint32_t want_color_att =
        (capabilities.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) != 0
            ? (uint32_t)VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT
            : 0u;

    VkSwapchainCreateInfoKHR create = {};
    create.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    create.surface = backend->surface;
    create.minImageCount = image_count;
    create.imageFormat = surface_format.format;
    create.imageColorSpace = surface_format.colorSpace;
    create.imageExtent = extent;
    create.imageArrayLayers = 1;
    create.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | want_color_att;
    create.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    create.preTransform = pre_transform;
    create.compositeAlpha = composite;
    create.presentMode = present_mode;
    create.clipped = VK_TRUE;
    create.oldSwapchain = backend->swapchain;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    if (backend->swapchain != VK_NULL_HANDLE) {
        vulkan_submit_worker_drain(backend);
        vk.vkDeviceWaitIdle(backend->device);
    }
    result = vk.vkCreateSwapchainKHR(backend->device, &create, 0, &swapchain);
    vulkan_swapchain_destroy(backend);
    if (result != VK_SUCCESS) {
        vulkan_log(backend, "vulkan: vkCreateSwapchainKHR failed: %s", vulkan_result_string(result));
        return result;
    }
    backend->swapchain = swapchain;
    backend->swapchain_format = surface_format.format;
    backend->swapchain_width = extent.width;
    backend->swapchain_height = extent.height;
    backend->swapchain_pre_transform = pre_transform_mode;
    backend->swapchain_transform = pre_transform;

    uint32_t count = 0;
    vk.vkGetSwapchainImagesKHR(backend->device, swapchain, &count, 0);
    backend->swapchain_images = (VkImage *)calloc(count + 1, sizeof(VkImage));
    backend->swapchain_views = (VkImageView *)calloc(count + 1, sizeof(VkImageView));
    backend->swapchain_layouts = (uint32_t *)calloc(count + 1, sizeof(uint32_t));
    backend->present_semaphores = (VkSemaphore *)calloc(count + 1, sizeof(VkSemaphore));
    if (backend->swapchain_images == 0 || backend->swapchain_views == 0 || backend->swapchain_layouts == 0 ||
        backend->present_semaphores == 0) {
        vulkan_swapchain_destroy(backend);
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    vk.vkGetSwapchainImagesKHR(backend->device, swapchain, &count, backend->swapchain_images);
    VkSemaphoreCreateInfo semaphore = {};
    semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    for (uint32_t i = 0; i < count; i++) {
        backend->swapchain_layouts[i] = VK_IMAGE_LAYOUT_UNDEFINED;
        if (want_color_att != 0u) {
            VkImageViewCreateInfo view_ci = {};
            view_ci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            view_ci.image = backend->swapchain_images[i];
            view_ci.viewType = VK_IMAGE_VIEW_TYPE_2D;
            view_ci.format = surface_format.format;
            view_ci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            view_ci.subresourceRange.levelCount = 1;
            view_ci.subresourceRange.layerCount = 1;
            result = vk.vkCreateImageView(backend->device, &view_ci, 0, &backend->swapchain_views[i]);
        } else {
            result = VK_SUCCESS;
        }
        if (result == VK_SUCCESS)
            result = vk.vkCreateSemaphore(backend->device, &semaphore, 0, &backend->present_semaphores[i]);
        backend->swapchain_image_count = i + 1;
        if (result != VK_SUCCESS) {
            vulkan_swapchain_destroy(backend);
            return result;
        }
    }
    vulkan_log(backend, "vulkan: swapchain %ux%u, %u images, format %u, present mode %u, preTransform %u",
               extent.width, extent.height, count, surface_format.format, present_mode, pre_transform_mode);
    return VK_SUCCESS;
}

extern "C" void vulkan_swapchain_destroy(s_vulkan_backend *backend)
{
    if (backend->swapchain == VK_NULL_HANDLE && backend->swapchain_image_count == 0)
        return;
    vulkan_submit_worker_drain(backend);
    backend->vk.vkDeviceWaitIdle(backend->device);
    release_swapchain_images(backend);
    if (backend->swapchain != VK_NULL_HANDLE)
        backend->vk.vkDestroySwapchainKHR(backend->device, backend->swapchain, 0);
    backend->swapchain = VK_NULL_HANDLE;
    backend->present_image = VULKAN_NO_IMAGE;
    for (uint32_t i = 0; i < backend->frame_count; i++)
        backend->frames[i].acquired_image = VULKAN_NO_IMAGE;
    if (backend->submit_worker.monitor) {
        port_gpu_monitor_lock(backend->submit_worker.monitor);
        backend->submit_worker.last_present_result = VK_SUCCESS;
        backend->submit_worker.last_present_swapchain = VK_NULL_HANDLE;
        backend->submit_worker.failed_signal_semaphore = VK_NULL_HANDLE;
        port_gpu_monitor_unlock(backend->submit_worker.monitor);
    } else {
        backend->submit_worker.last_present_result = VK_SUCCESS;
        backend->submit_worker.last_present_swapchain = VK_NULL_HANDLE;
        backend->submit_worker.failed_signal_semaphore = VK_NULL_HANDLE;
    }
}

extern "C" VkResult vulkan_swapchain_acquire(s_vulkan_backend *backend, uint32_t *out_image_index)
{
    if (!backend->recording || backend->swapchain == VK_NULL_HANDLE) {
        vulkan_log(backend, "vulkan: vulkan_swapchain_acquire needs a swapchain and a frame being recorded");
        return VK_ERROR_UNKNOWN;
    }
    s_vulkan_frame &frame = backend->frames[backend->frame_index];
    if (frame.acquired_image != VULKAN_NO_IMAGE) {
        if (out_image_index != 0)
            *out_image_index = frame.acquired_image;
        return VK_SUCCESS;
    }
    uint32_t image = 0;
    vulkan_submit_worker_drain(backend);
    // Android can stop consuming buffers while the activity is losing its window.
    const uint64_t timeout = backend->window_system == k_vulkan_window_system_android ? 50000000ull : ~0ull;
    VkResult result = backend->vk.vkAcquireNextImageKHR(backend->device, backend->swapchain, timeout,
                                                        frame.acquire_semaphore, VK_NULL_HANDLE, &image);
    if (result == VK_TIMEOUT)
        return VK_NOT_READY;
    if (result == VK_ERROR_DEVICE_LOST)
        vulkan_report_device_loss(backend);
    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
        return result;
    frame.acquired_image = image;
    if (out_image_index != 0)
        *out_image_index = image;
    return result;
}

extern "C" VkResult vulkan_swapchain_present(s_vulkan_backend *backend)
{
    uint32_t image = backend->present_image;
    if (image == VULKAN_NO_IMAGE || backend->swapchain == VK_NULL_HANDLE) {
        vulkan_log(backend, "vulkan: vulkan_swapchain_present without an acquired image in the last frame");
        return VK_ERROR_UNKNOWN;
    }
    backend->present_image = VULKAN_NO_IMAGE;
    if (backend->submit_worker.thread != nullptr) {
        s_vulkan_backend::s_vulkan_submit_job job = {};
        job.kind = 1;
        job.wait_semaphore = backend->present_semaphores[image];
        job.swapchain = backend->swapchain;
        job.present_image = image;
        vulkan_submit_worker_post(backend, job);
        auto &sw = backend->submit_worker;
        port_gpu_monitor_lock(sw.monitor);
        const VkResult prev = sw.last_present_swapchain == backend->swapchain ? sw.last_present_result : VK_SUCCESS;
        sw.last_present_result = VK_SUCCESS;
        sw.last_present_swapchain = VK_NULL_HANDLE;
        port_gpu_monitor_unlock(sw.monitor);
        return prev;
    }
    VkPresentInfoKHR present = {};
    present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &backend->present_semaphores[image];
    present.swapchainCount = 1;
    present.pSwapchains = &backend->swapchain;
    present.pImageIndices = &image;
    const VkResult res = backend->vk.vkQueuePresentKHR(backend->queue, &present);
    if (res == VK_ERROR_DEVICE_LOST)
        vulkan_report_device_loss(backend);
    return res;
}

extern "C" uint32_t vulkan_swapchain_transform_changed(s_vulkan_backend *backend)
{
    // Only apply Android preTransform when pre_transform_enabled (dynamic_rendering + policy) is active.
    // On Vulkan 1.1 or ODST_VULKAN_PRE_TRANSFORM=0, swapchain preTransform intentionally stays IDENTITY
    // while Android landscape currentTransform is ROTATE_90/270; returning 1 here would trigger
    // create_swapchain() + vkDeviceWaitIdle() on every single VK_SUBOPTIMAL_KHR present.
    if (!backend || !backend->dynamic_rendering || !backend->pre_transform_enabled ||
        backend->surface == VK_NULL_HANDLE || backend->swapchain == VK_NULL_HANDLE ||
        !backend->vk.vkGetPhysicalDeviceSurfaceCapabilitiesKHR)
        return 0u;
    VkSurfaceCapabilitiesKHR caps = {};
    if (backend->vk.vkGetPhysicalDeviceSurfaceCapabilitiesKHR(backend->physical_device, backend->surface, &caps) !=
        VK_SUCCESS)
        return 0u;
    const VkSurfaceTransformFlagBitsKHR ct = caps.currentTransform;
    if (caps.supportedTransforms != 0 && (caps.supportedTransforms & ct) == 0)
        return 0u;
    if (ct != VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR &&
        ct != VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR &&
        ct != VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR &&
        ct != VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR)
        return 0u;
    return ct != backend->swapchain_transform ? 1u : 0u;
}
