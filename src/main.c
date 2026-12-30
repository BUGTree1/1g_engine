#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>

#define UNUSED(v) (void)(v)
#define ARR_LEN(arr) (sizeof(arr) / sizeof(arr[0]))

void error(const char* msg) {
    fprintf(stderr, "%s\n", msg);
    exit(1);
}

void error_sdl(const char* msg) {
    fprintf(stderr, "%s\nSDL_Error: %s\n", msg, SDL_GetError());
    exit(1);
}

int main(int argc, char* argv[]) {
    UNUSED(argc); UNUSED(argv);

    if (!SDL_Init(SDL_INIT_VIDEO)) error_sdl("Failed to initizalize SDL3!\n");
    SDL_Window* window = SDL_CreateWindow("1G Engine", 800, 600, SDL_WINDOW_VULKAN);
    if (!window) error_sdl("Failed to create the window!\n");

    Uint32 ext_count = 0;
    const char* const* extensions = SDL_Vulkan_GetInstanceExtensions(&ext_count);
    VkInstanceCreateInfo ici = {0};
    ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ici.enabledExtensionCount = ext_count;
    ici.ppEnabledExtensionNames = extensions;
    
    VkInstance instance;
    vkCreateInstance(&ici, NULL, &instance);

    VkSurfaceKHR surface;
    SDL_Vulkan_CreateSurface(window, instance, NULL, &surface);

    uint32_t gpu_count = 0;
    vkEnumeratePhysicalDevices(instance, &gpu_count, NULL);
    VkPhysicalDevice* physical_devices = malloc(sizeof(VkPhysicalDevice) * gpu_count);
    vkEnumeratePhysicalDevices(instance, &gpu_count, physical_devices);

    VkPhysicalDevice physical_device;
    bool found_physical_device = false;
    for(uint32_t i = 0; i < gpu_count; i++) {
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(physical_devices[i], &properties);
        printf("Device %d: %s\n", i, properties.deviceName);
        if(properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
            printf("Selected device %d: %s!\n", i, properties.deviceName);
            physical_device = physical_devices[i];
            found_physical_device = true;
            break;
        }
    }
    if(!found_physical_device) {
        if(gpu_count > 0) {
            printf("Could not find a dedicated GPU so selected the device 0!\n");
            physical_device = physical_devices[0];
        } else {
            error("Could not find any Vulkan capable GPUs in your system!");
        }
    }
    free(physical_devices);

    VkSurfaceCapabilitiesKHR caps;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical_device, surface, &caps);

    uint32_t fmt_count = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &fmt_count, NULL);
    VkSurfaceFormatKHR* formats = malloc(sizeof(VkSurfaceFormatKHR) * fmt_count);
    vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &fmt_count, formats);
    VkSurfaceFormatKHR format;
    bool found_format = false;
    for(uint32_t i = 0; i < fmt_count; i++) {
        printf("Format %d: %d, %d\n", i, formats[i].format, formats[i].colorSpace);
        if(formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR && (
           formats[i].format == VK_FORMAT_B8G8R8A8_SRGB ||
           formats[i].format == VK_FORMAT_R8G8B8A8_SRGB
           )) {
            printf("Selected format %d: %d, %d!\n", i, formats[i].format, formats[i].colorSpace);
            format = formats[i];
            found_format = true;
            break;
        }
    }
    if(!found_format) {
        if(fmt_count > 0) {
            printf("Could not find a 8bit RGBA/BGRA sRGB format so selected the format 0!\n");
            format = formats[0];
        } else {
            error("Could not find any Vulkan surface formats for your GPU!");
        }
    }
    free(formats);

    VkExtent2D extent = caps.currentExtent;

    uint32_t qf_count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &qf_count, NULL);
    VkQueueFamilyProperties* qf_props = malloc(sizeof(VkQueueFamilyProperties) * qf_count);
    vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &qf_count, qf_props);
    
    uint32_t queue_family_idx = 0;
    for (uint32_t i = 0; i < qf_count; i++) {
        if (qf_props[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
            queue_family_idx = i;
            break;
        }
    }
    free(qf_props);

    float queue_priority = 1.0f;
    VkDeviceQueueCreateInfo qci = {0};
    qci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    qci.queueFamilyIndex = queue_family_idx;
    qci.queueCount = 1;
    qci.pQueuePriorities = &queue_priority;

    const char* device_exts[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    VkDeviceCreateInfo dci = {0};
    dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    dci.enabledExtensionCount = 1;
    dci.ppEnabledExtensionNames = device_exts;

    VkDevice device;
    vkCreateDevice(physical_device, &dci, NULL, &device);
    
    VkQueue queue;
    vkGetDeviceQueue(device, queue_family_idx, 0, &queue);

    uint32_t present_mode_count;
    vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device, surface, &present_mode_count, NULL);
    VkPresentModeKHR* present_modes = malloc(sizeof(VkPresentModeKHR) * present_mode_count);
    vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device, surface, &present_mode_count, present_modes);
    VkPresentModeKHR present_modes_priority[] = {VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_FIFO_KHR};
    VkPresentModeKHR present_mode;
    bool found_present_mode = false;
    for(uint32_t p = 0; p < ARR_LEN(present_modes_priority) && !found_present_mode; p++) {
        for(uint32_t i = 0; i < present_mode_count && !found_present_mode; i++) {
            if(present_modes[i] == present_modes_priority[p]) {
                printf("Selected present mode %d: %d!\n", i, present_modes[i]);
                present_mode = present_modes[i];
                found_present_mode = true;
            }
        }
    }
    if(!found_present_mode) {
        if(present_mode_count > 0) {
            printf("Could not find a immediate/mailbox/fifo present mode so selected the present mode 0!\n");
            present_mode = present_modes[0];
        } else {
            error("Could not find any Vulkan present modes for your this window on your GPU!");
        }
    }
    free(present_modes);

    VkSwapchainCreateInfoKHR sci = {0};
    sci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    sci.surface = surface;
    sci.minImageCount = caps.minImageCount;
    sci.imageFormat = format.format;
    sci.imageColorSpace = format.colorSpace;
    sci.imageExtent = extent;
    sci.imageArrayLayers = 1;
    sci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    sci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    sci.preTransform = caps.currentTransform;
    sci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR; // Treat this window as opaque always for optimization
    sci.presentMode = present_mode;
    sci.clipped = VK_TRUE;

    VkSwapchainKHR swapchain;
    vkCreateSwapchainKHR(device, &sci, NULL, &swapchain);

    uint32_t img_count = 0;
    vkGetSwapchainImagesKHR(device, swapchain, &img_count, NULL);
    VkImage* images = malloc(sizeof(VkImage) * img_count);
    vkGetSwapchainImagesKHR(device, swapchain, &img_count, images);

    VkImageView* views = malloc(sizeof(VkImageView) * img_count);
    for (uint32_t i = 0; i < img_count; i++) {
        VkImageViewCreateInfo ivci = {0};
        ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        ivci.image = images[i];
        ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
        ivci.format = format.format;
        ivci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        ivci.subresourceRange.levelCount = 1;
        ivci.subresourceRange.layerCount = 1;
        vkCreateImageView(device, &ivci, NULL, &views[i]);
    }

    VkAttachmentDescription attachment = {0};
    attachment.format = format.format;
    attachment.samples = VK_SAMPLE_COUNT_1_BIT;
    attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference color_ref = {0};
    color_ref.attachment = 0;
    color_ref.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass = {0};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &color_ref;

    VkRenderPassCreateInfo rpci = {0};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = 1;
    rpci.pAttachments = &attachment;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &subpass;

    VkRenderPass render_pass;
    vkCreateRenderPass(device, &rpci, NULL, &render_pass);

    VkFramebuffer *framebuffers = malloc(sizeof(VkFramebuffer) * img_count);
    for (uint32_t i = 0; i < img_count; i++) {
        VkFramebufferCreateInfo fbci = {0};
        fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fbci.renderPass = render_pass;
        fbci.attachmentCount = 1;
        fbci.pAttachments = &views[i];
        fbci.width = extent.width;
        fbci.height = extent.height;
        fbci.layers = 1;
        vkCreateFramebuffer(device, &fbci, NULL, &framebuffers[i]);
    }

    VkCommandPoolCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    cpci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    cpci.queueFamilyIndex = queue_family_idx;
    VkCommandPool cmd_pool;
    vkCreateCommandPool(device, &cpci, NULL, &cmd_pool);

    VkCommandBufferAllocateInfo cbai = {0};
    cbai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cbai.commandPool = cmd_pool;
    cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbai.commandBufferCount = 1;
    VkCommandBuffer cmd;
    vkAllocateCommandBuffers(device, &cbai, &cmd);

    VkSemaphoreCreateInfo sci_sem = {0};
    sci_sem.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkFenceCreateInfo fci = {0};
    fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    VkSemaphore img_available, render_finished;
    VkFence in_flight;
    vkCreateSemaphore(device, &sci_sem, NULL, &img_available);
    vkCreateSemaphore(device, &sci_sem, NULL, &render_finished);
    vkCreateFence(device, &fci, NULL, &in_flight);

    uint32_t vertex_count = 3;
    uint32_t instance_count = 1;
    float vertices[] = {0, 0, 0};

    VkBuffer vertex_buffer;
    VkBufferCreateInfo vertex_buffer_info = {0};
    vertex_buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    vertex_buffer_info.flags = 0;
    vertex_buffer_info.size = sizeof(vertices);
    vertex_buffer_info.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    vertex_buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    vertex_buffer_info.queueFamilyIndexCount = 1;
    vertex_buffer_info.pQueueFamilyIndices = &queue_family_idx;
    vkCreateBuffer(device, &vertex_buffer_info, NULL, &vertex_buffer);

    

    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) running = false;
        }

        vkWaitForFences(device, 1, &in_flight, VK_TRUE, UINT64_MAX);
        vkResetFences(device, 1, &in_flight);

        uint32_t img_index;
        vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, img_available, VK_NULL_HANDLE, &img_index);

        vkResetCommandBuffer(cmd, 0);
        VkCommandBufferBeginInfo begin_info = {0};
        begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        vkBeginCommandBuffer(cmd, &begin_info);

        VkClearValue clear_color = {{{0.0f, 0.0f, 1.0f, 1.0f}}};
        VkRenderPassBeginInfo rpbi = {0};
        rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpbi.renderPass = render_pass;
        rpbi.framebuffer = framebuffers[img_index];
        rpbi.renderArea.extent = extent;
        rpbi.clearValueCount = 1;
        rpbi.pClearValues = &clear_color;

        vkCmdBeginRenderPass(cmd, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
        //vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);

        // TODO: add things to render pass

        VkDeviceSize offsets[] = {0};
        vkCmdBindVertexBuffers(cmd, 0, 1, &vertex_buffer, offsets);
        
        vkCmdDraw(cmd, vertex_count, instance_count, 0, 0);

        vkCmdEndRenderPass(cmd);
        vkEndCommandBuffer(cmd);

        VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        VkSubmitInfo submit_info = {0};
        submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submit_info.waitSemaphoreCount = 1;
        submit_info.pWaitSemaphores = &img_available;
        submit_info.pWaitDstStageMask = &wait_stage;
        submit_info.commandBufferCount = 1;
        submit_info.pCommandBuffers = &cmd;
        submit_info.signalSemaphoreCount = 1;
        submit_info.pSignalSemaphores = &render_finished;

        vkQueueSubmit(queue, 1, &submit_info, in_flight);

        VkPresentInfoKHR present_info = {0};
        present_info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        present_info.waitSemaphoreCount = 1;
        present_info.pWaitSemaphores = &render_finished;
        present_info.swapchainCount = 1;
        present_info.pSwapchains = &swapchain;
        present_info.pImageIndices = &img_index;

        vkQueuePresentKHR(queue, &present_info);
    }

    vkDeviceWaitIdle(device);

    vkDestroySemaphore(device, img_available, NULL);
    vkDestroySemaphore(device, render_finished, NULL);
    vkDestroyFence(device, in_flight, NULL);
    vkDestroyCommandPool(device, cmd_pool, NULL);
    for (uint32_t i = 0; i < img_count; i++) {
        vkDestroyFramebuffer(device, framebuffers[i], NULL);
        vkDestroyImageView(device, views[i], NULL);
    }
    free(framebuffers);
    free(views);
    free(images);
    vkDestroyRenderPass(device, render_pass, NULL);
    vkDestroySwapchainKHR(device, swapchain, NULL);
    vkDestroyDevice(device, NULL);
    vkDestroySurfaceKHR(instance, surface, NULL);
    vkDestroyInstance(instance, NULL);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
