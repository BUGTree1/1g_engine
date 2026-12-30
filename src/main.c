#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>

#include <vulkan/vulkan.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

#define UNUSED(v) (void)(v)
#define ARR_LEN(arr) (sizeof(arr) / sizeof(arr[0]))

#define ASSERT_SDL(c, msg) if(c) { error_sdl(msg); }
#define ASSERT_VULKAN(r, msg) assert_vulkan(r, msg);

#define BAKED_START(asset) (_binary_##asset##_start)
#define BAKED_END(asset) (_binary_##asset##_end)
#define BAKED_SIZE(asset) (BAKED_END(asset) - BAKED_START(asset))

#define BAKED_ASSET(asset) \
extern const uint8_t BAKED_START(asset)[];\
extern const uint8_t BAKED_END(asset)[];

BAKED_ASSET(vertex_vert_glsl);
BAKED_ASSET(fragment_frag_glsl);

void error(const char* msg) {
    fprintf(stderr, "Error: %s!\n", msg);
    exit(1);
}
void error_sdl(const char* msg) {
    fprintf(stderr, "Error: %s!\nSDL_Error: %s\n", msg, SDL_GetError());
    exit(1);
}
void error_vulkan(VkResult result, const char* msg) {
    fprintf(stderr, "Error: %s!\nVulkan error code: %d\n", msg, result);
    exit(1);
}
void assert_vulkan(VkResult result, const char* msg) {
    if(result != VK_SUCCESS) {
        error_vulkan(result, msg);
    }
}

int main(int argc, char* argv[]) {
    UNUSED(argc); UNUSED(argv);

    ASSERT_SDL(!SDL_Init(SDL_INIT_VIDEO), "Failed to initizalize SDL3");
    SDL_Window* window = SDL_CreateWindow("1G Engine", 800, 600, SDL_WINDOW_VULKAN);
    ASSERT_SDL(!window, "Failed to create the window");

    Uint32 ext_count = 0;
    const char* const* extensions = SDL_Vulkan_GetInstanceExtensions(&ext_count);
    VkInstanceCreateInfo ici = {0};
    ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ici.pNext = NULL;
    ici.enabledExtensionCount = ext_count;
    ici.ppEnabledExtensionNames = extensions;
    
    VkInstance instance;
    ASSERT_VULKAN(vkCreateInstance(&ici, NULL, &instance), "Failed to create the vulkan instance");

    VkSurfaceKHR surface;
    ASSERT_SDL(!SDL_Vulkan_CreateSurface(window, instance, NULL, &surface), "Failed to create the SDL Vulkan Surface");

    uint32_t gpu_count = 0;
    ASSERT_VULKAN(vkEnumeratePhysicalDevices(instance, &gpu_count, NULL), "Failed to enumerate the Vulkan physical devices");
    VkPhysicalDevice* physical_devices = malloc(sizeof(VkPhysicalDevice) * gpu_count);
    ASSERT_VULKAN(vkEnumeratePhysicalDevices(instance, &gpu_count, physical_devices), "Failed to enumerate the Vulkan physical devices");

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
    ASSERT_VULKAN(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical_device, surface, &caps), "Failed to get the Vulkan physical surface capabilites");

    uint32_t fmt_count = 0;
    ASSERT_VULKAN(vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &fmt_count, NULL), "Failed to get the Vulkan physical device surface formats");
    VkSurfaceFormatKHR* formats = malloc(sizeof(VkSurfaceFormatKHR) * fmt_count);
    ASSERT_VULKAN(vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &fmt_count, formats), "Failed to get the Vulkan physical device surface formats");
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
    qci.pNext = NULL;
    qci.queueFamilyIndex = queue_family_idx;
    qci.queueCount = 1;
    qci.pQueuePriorities = &queue_priority;

    const char* device_exts[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    VkDeviceCreateInfo dci = {0};
    dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dci.pNext = NULL;
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    dci.enabledExtensionCount = 1;
    dci.ppEnabledExtensionNames = device_exts;

    VkDevice device;
    ASSERT_VULKAN(vkCreateDevice(physical_device, &dci, NULL, &device), "Failed to create the Vulkan device");
    
    VkQueue queue;
    vkGetDeviceQueue(device, queue_family_idx, 0, &queue);

    uint32_t present_mode_count;
    ASSERT_VULKAN(vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device, surface, &present_mode_count, NULL), "Failed to get the Vulkan physical device surface present modes");
    VkPresentModeKHR* present_modes = malloc(sizeof(VkPresentModeKHR) * present_mode_count);
    ASSERT_VULKAN(vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device, surface, &present_mode_count, present_modes), "Failed to get the Vulkan physical device surface present modes");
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
    sci.pNext = NULL;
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
    ASSERT_VULKAN(vkCreateSwapchainKHR(device, &sci, NULL, &swapchain), "Failed to create the Vulkan swapchain");

    uint32_t img_count = 0;
    ASSERT_VULKAN(vkGetSwapchainImagesKHR(device, swapchain, &img_count, NULL), "Failed to get the Vulkan swapchain images");
    VkImage* images = malloc(sizeof(VkImage) * img_count);
    ASSERT_VULKAN(vkGetSwapchainImagesKHR(device, swapchain, &img_count, images), "Failed to get the Vulkan swapchain images");

    VkImageView* views = malloc(sizeof(VkImageView) * img_count);
    for (uint32_t i = 0; i < img_count; i++) {
        VkImageViewCreateInfo ivci = {0};
        ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        ivci.pNext = NULL;
        ivci.image = images[i];
        ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
        ivci.format = format.format;
        ivci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        ivci.subresourceRange.levelCount = 1;
        ivci.subresourceRange.layerCount = 1;
        ASSERT_VULKAN(vkCreateImageView(device, &ivci, NULL, &views[i]), "Failed to create the Vulkan Image view");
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
    // TODO: no depth/stencil attachments (remember about VkPipelineDepthStencilStateCreateInfo)

    VkRenderPassCreateInfo rpci = {0};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.pNext = NULL;
    rpci.attachmentCount = 1;
    rpci.pAttachments = &attachment;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &subpass;

    VkRenderPass render_pass;
    ASSERT_VULKAN(vkCreateRenderPass(device, &rpci, NULL, &render_pass), "Failed to create the Vulkan render pass");

    VkFramebuffer *framebuffers = malloc(sizeof(VkFramebuffer) * img_count);
    for (uint32_t i = 0; i < img_count; i++) {
        VkFramebufferCreateInfo fbci = {0};
        fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fbci.pNext = NULL;
        fbci.renderPass = render_pass;
        fbci.attachmentCount = 1;
        fbci.pAttachments = &views[i];
        fbci.width = extent.width;
        fbci.height = extent.height;
        fbci.layers = 1;
        ASSERT_VULKAN(vkCreateFramebuffer(device, &fbci, NULL, &framebuffers[i]), "Failed to create the Vulkan framebuffer");
    }

    VkCommandPoolCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    cpci.pNext = NULL;
    cpci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    cpci.queueFamilyIndex = queue_family_idx;
    VkCommandPool cmd_pool;
    ASSERT_VULKAN(vkCreateCommandPool(device, &cpci, NULL, &cmd_pool), "Failed to create the Vulkan command pool");

    VkCommandBufferAllocateInfo cbai = {0};
    cbai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cbai.pNext = NULL;
    cbai.commandPool = cmd_pool;
    cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbai.commandBufferCount = 1;
    VkCommandBuffer cmd;
    ASSERT_VULKAN(vkAllocateCommandBuffers(device, &cbai, &cmd), "Failed to allocate the Vulkan command buffers");

    VkSemaphoreCreateInfo sci_sem = {0};
    sci_sem.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkFenceCreateInfo fci = {0};
    fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fci.pNext = NULL;
    fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    VkSemaphore img_available, render_finished;
    VkFence in_flight;
    ASSERT_VULKAN(vkCreateSemaphore(device, &sci_sem, NULL, &img_available), "Failed to create the Vulkan semaphore");
    ASSERT_VULKAN(vkCreateSemaphore(device, &sci_sem, NULL, &render_finished), "Failed to create the Vulkan semaphore");
    ASSERT_VULKAN(vkCreateFence(device, &fci, NULL, &in_flight), "Failed to create the Vulkan fence");

    assert(BAKED_SIZE(vertex_vert_glsl) % sizeof(uint32_t) == 0);
    VkShaderModuleCreateInfo vertex_shader_info = {0};
    vertex_shader_info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    vertex_shader_info.pNext = NULL;
    vertex_shader_info.flags = 0;
    vertex_shader_info.codeSize = BAKED_SIZE(vertex_vert_glsl); // in bytes
    vertex_shader_info.pCode = (uint32_t*)BAKED_START(vertex_vert_glsl); // aligned to uint32_t
    VkShaderModule vertex_shader;
    ASSERT_VULKAN(vkCreateShaderModule(device, &vertex_shader_info, NULL, &vertex_shader), "Failed to create the Vulkan shader module");

    assert(BAKED_SIZE(fragment_frag_glsl) % sizeof(uint32_t) == 0);
    VkShaderModuleCreateInfo fragment_shader_info = {0};
    fragment_shader_info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    fragment_shader_info.pNext = NULL;
    fragment_shader_info.flags = 0;
    fragment_shader_info.codeSize = BAKED_SIZE(fragment_frag_glsl); // in bytes
    fragment_shader_info.pCode = (uint32_t*)BAKED_START(fragment_frag_glsl); // aligned to uint32_t
    VkShaderModule fragment_shader;
    ASSERT_VULKAN(vkCreateShaderModule(device, &fragment_shader_info, NULL, &fragment_shader), "Failed to create the Vulkan shader module");

    VkDynamicState dynamic_states[] = {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR
    };
    
    VkPipelineDynamicStateCreateInfo dynamic_state_info = {0};
    dynamic_state_info.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic_state_info.pNext = NULL;
    dynamic_state_info.flags = 0;
    dynamic_state_info.dynamicStateCount = 2;
    dynamic_state_info.pDynamicStates = dynamic_states;

    VkPipelineShaderStageCreateInfo vertex_stage_info = {0};
    vertex_stage_info.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertex_stage_info.pNext = NULL;
    vertex_stage_info.flags = 0;
    vertex_stage_info.stage = VK_SHADER_STAGE_VERTEX_BIT;
    vertex_stage_info.module = vertex_shader;
    vertex_stage_info.pName = "main"; // entry point name of the shader
    vertex_stage_info.pSpecializationInfo = NULL;

    VkPipelineShaderStageCreateInfo fragment_stage_info = {0};
    fragment_stage_info.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragment_stage_info.pNext = NULL;
    fragment_stage_info.flags = 0;
    fragment_stage_info.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    fragment_stage_info.module = fragment_shader;
    fragment_stage_info.pName = "main"; // entry point name of the shader
    fragment_stage_info.pSpecializationInfo = NULL;

    VkPipelineShaderStageCreateInfo pipeline_stages[] = {vertex_stage_info, fragment_stage_info};

    VkVertexInputBindingDescription vertex_input_bind_descriptions[] = {
        {
            0, // binding number (Shader buffer slot)
            sizeof(float) * 3, // Vertex size
            VK_VERTEX_INPUT_RATE_VERTEX // Shader gets only one vertice data (not the whole instance/object)
        }
    };

    VkVertexInputAttributeDescription vertex_input_attribute_descriptions[] = {
        {
            0, // Shader input location
            0, // binding number (Shader buffer slot)
            VK_FORMAT_R32G32B32_SFLOAT,
            0 // offset from element start in bytes
        }
    };

    VkPipelineVertexInputStateCreateInfo vertex_input_info = {0};
    vertex_input_info.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertex_input_info.pNext = NULL;
    vertex_input_info.flags = 0;
    vertex_input_info.vertexBindingDescriptionCount = ARR_LEN(vertex_input_bind_descriptions);
    vertex_input_info.pVertexBindingDescriptions = vertex_input_bind_descriptions;
    vertex_input_info.vertexAttributeDescriptionCount = ARR_LEN(vertex_input_attribute_descriptions);
    vertex_input_info.pVertexAttributeDescriptions = vertex_input_attribute_descriptions;

    VkPipelineInputAssemblyStateCreateInfo input_assembly_info = {0};
    input_assembly_info.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    input_assembly_info.pNext = NULL;
    input_assembly_info.flags = 0;
    input_assembly_info.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    input_assembly_info.primitiveRestartEnable = VK_FALSE;

    VkPipelineViewportStateCreateInfo viewport_info = {0};
    viewport_info.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport_info.pNext = NULL;
    viewport_info.flags = 0;
    viewport_info.viewportCount = 1;
    viewport_info.pViewports = NULL; // because VK_DYNAMIC_STATE_VIEWPORT
    viewport_info.scissorCount = 1;
    viewport_info.pScissors = NULL; // because VK_DYNAMIC_STATE_SCISSOR

    VkPipelineRasterizationStateCreateInfo rasterization_info = {0};
    rasterization_info.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterization_info.pNext = NULL;
    rasterization_info.flags = 0;
    rasterization_info.depthClampEnable = VK_FALSE;
    rasterization_info.rasterizerDiscardEnable = VK_FALSE;
    rasterization_info.polygonMode = VK_POLYGON_MODE_FILL;
    rasterization_info.cullMode = VK_CULL_MODE_BACK_BIT;
    rasterization_info.frontFace = VK_FRONT_FACE_CLOCKWISE;
    rasterization_info.depthBiasEnable = VK_FALSE;
    rasterization_info.depthBiasConstantFactor = 0.0f;
    rasterization_info.depthBiasClamp = 0.0f;
    rasterization_info.depthBiasSlopeFactor = 0.0f;
    rasterization_info.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisample_info = {0};
    multisample_info.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample_info.pNext = NULL;
    multisample_info.flags = 0;
    multisample_info.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    multisample_info.sampleShadingEnable = VK_FALSE;
    multisample_info.minSampleShading = 1.0f;
    multisample_info.pSampleMask = NULL;
    multisample_info.alphaToCoverageEnable = VK_FALSE;
    multisample_info.alphaToOneEnable = VK_FALSE;

    VkPipelineColorBlendAttachmentState color_blend_attachment = {0};
    color_blend_attachment.blendEnable = VK_TRUE;
    color_blend_attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    color_blend_attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    color_blend_attachment.colorBlendOp = VK_BLEND_OP_ADD;
    color_blend_attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    color_blend_attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    color_blend_attachment.alphaBlendOp = VK_BLEND_OP_ADD;
    color_blend_attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo color_blend_info = {0};
    color_blend_info.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    color_blend_info.pNext = NULL;
    color_blend_info.flags = 0;
    color_blend_info.logicOpEnable = VK_FALSE;
    color_blend_info.logicOp = VK_LOGIC_OP_CLEAR;
    color_blend_info.attachmentCount = 1; // Equal to Subpass color attachments
    color_blend_info.pAttachments = &color_blend_attachment;
    color_blend_info.blendConstants[0] = 0.0f;
    color_blend_info.blendConstants[1] = 0.0f;
    color_blend_info.blendConstants[2] = 0.0f;
    color_blend_info.blendConstants[3] = 0.0f;

    VkPipelineLayoutCreateInfo pipeline_layout_info = {0};
    pipeline_layout_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipeline_layout_info.pNext = NULL;
    pipeline_layout_info.flags = 0;
    pipeline_layout_info.setLayoutCount = 0;
    pipeline_layout_info.pSetLayouts = NULL; // No big shader uniforms yet (>128bytes)
    pipeline_layout_info.pushConstantRangeCount = 0;
    pipeline_layout_info.pPushConstantRanges = NULL; // No small shader uniforms yet (<128bytes)
    VkPipelineLayout pipeline_layout;
    ASSERT_VULKAN(vkCreatePipelineLayout(device, &pipeline_layout_info, NULL, &pipeline_layout), "Failed to create the Vulkan pipeline layout");

    VkPipelineCacheCreateInfo pipeline_cache_info = {0};
    pipeline_cache_info.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
    pipeline_cache_info.pNext = NULL;
    pipeline_cache_info.flags = 0;
    pipeline_cache_info.initialDataSize = 0;
    pipeline_cache_info.pInitialData = NULL;
    VkPipelineCache pipeline_cache;
    ASSERT_VULKAN(vkCreatePipelineCache(device, &pipeline_cache_info, NULL, &pipeline_cache), "Failed to create the Vulkan pipeline cache");

    VkGraphicsPipelineCreateInfo pipeline_info = {0};
    pipeline_info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipeline_info.pNext = NULL;
    pipeline_info.flags = 0;
    pipeline_info.stageCount = ARR_LEN(pipeline_stages);
    pipeline_info.pStages = pipeline_stages;
    pipeline_info.pVertexInputState = &vertex_input_info;
    pipeline_info.pInputAssemblyState = &input_assembly_info;
    pipeline_info.pTessellationState = NULL; // No tessellation shaders
    pipeline_info.pViewportState = &viewport_info;
    pipeline_info.pRasterizationState = &rasterization_info;
    pipeline_info.pMultisampleState = &multisample_info;
    pipeline_info.pDepthStencilState = NULL;
    pipeline_info.pColorBlendState = &color_blend_info;
    pipeline_info.pDynamicState = &dynamic_state_info;
    pipeline_info.layout = pipeline_layout;
    pipeline_info.renderPass = render_pass;
    pipeline_info.subpass = 0;
    pipeline_info.basePipelineHandle = VK_NULL_HANDLE;
    pipeline_info.basePipelineIndex = -1;
    VkPipeline pipeline;
    ASSERT_VULKAN(vkCreateGraphicsPipelines(device, pipeline_cache, 1, &pipeline_info, NULL, &pipeline), "Failed to create the Vulkan pipeline");

    vkDestroyShaderModule(device, vertex_shader, NULL);
    vkDestroyShaderModule(device, fragment_shader, NULL);

    VkPhysicalDeviceMemoryProperties mem_props;
    vkGetPhysicalDeviceMemoryProperties(physical_device, &mem_props);

    uint32_t vertex_count = 3;
    uint32_t instance_count = 1;
    float vertices[] = {
        -0.5f,  0.5f, 0.0f,
         0.0f, -0.5f, 0.0f,
         0.5f,  0.5f, 0.0f
    };

    VkBuffer vertex_buffer;
    VkBufferCreateInfo vertex_buffer_info = {0};
    vertex_buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    vertex_buffer_info.pNext = NULL;
    vertex_buffer_info.flags = 0;
    vertex_buffer_info.size = sizeof(vertices);
    vertex_buffer_info.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    vertex_buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    vertex_buffer_info.queueFamilyIndexCount = 1;
    vertex_buffer_info.pQueueFamilyIndices = &queue_family_idx;
    ASSERT_VULKAN(vkCreateBuffer(device, &vertex_buffer_info, NULL, &vertex_buffer), "Failed to create the Vulkan buffer");

    VkMemoryRequirements mem_reqs;
    vkGetBufferMemoryRequirements(device, vertex_buffer, &mem_reqs);

    uint32_t buffer_memory_type_idx;
    bool found_memory_type = false;
    for (uint32_t i = 0; i < mem_props.memoryTypeCount; i++) {
        bool is_supported_by_buffer = (mem_reqs.memoryTypeBits & (1 << i)) != 0;
        bool has_required_flags     = (mem_props.memoryTypes[i].propertyFlags & (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) == (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

        if (is_supported_by_buffer && has_required_flags) {
            buffer_memory_type_idx = i;
            found_memory_type = true;
            break;
        }
    }
    if(!found_memory_type) {
        error("Could not find a valid Vulkan memory type");
    }
    
    VkMemoryAllocateInfo alloc_info = {0};
    alloc_info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    alloc_info.pNext = NULL;
    alloc_info.allocationSize = mem_reqs.size;
    alloc_info.memoryTypeIndex = buffer_memory_type_idx;
    VkDeviceMemory vertex_buffer_memory;
    ASSERT_VULKAN(vkAllocateMemory(device, &alloc_info, NULL, &vertex_buffer_memory), "Failed to allocate the Vulkan buffer memory");
    
    ASSERT_VULKAN(vkBindBufferMemory(device, vertex_buffer, vertex_buffer_memory, 0), "Failed to bind the Vulkan buffer to the memory");
    
    void* mapped_data;
    vkMapMemory(device, vertex_buffer_memory, 0, sizeof(vertices), 0, &mapped_data);
    memcpy(mapped_data, vertices, sizeof(vertices));
    vkUnmapMemory(device, vertex_buffer_memory);

    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) running = false;
        }

        ASSERT_VULKAN(vkWaitForFences(device, 1, &in_flight, VK_TRUE, UINT64_MAX), "Failed to wait for the Vulkan fence");
        ASSERT_VULKAN(vkResetFences(device, 1, &in_flight), "Failed to reset the Vulkan fence");

        //TODO: Fix window resizing

        uint32_t img_index;
        ASSERT_VULKAN(vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, img_available, VK_NULL_HANDLE, &img_index), "Failed to aquire the next Vulkan image");

        ASSERT_VULKAN(vkResetCommandBuffer(cmd, 0), "Failed to reset the Vulkan command buffer");
        VkCommandBufferBeginInfo begin_info = {0};
        begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        ASSERT_VULKAN(vkBeginCommandBuffer(cmd, &begin_info), "Failed to begin the Vulkan command buffer");

        VkClearValue clear_color = {{{0.002f, 0.002f, 0.02f, 1.0f}}};
        VkRenderPassBeginInfo rpbi = {0};
        rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpbi.renderPass = render_pass;
        rpbi.framebuffer = framebuffers[img_index];
        rpbi.renderArea.extent = extent;
        rpbi.clearValueCount = 1;
        rpbi.pClearValues = &clear_color;

        vkCmdBeginRenderPass(cmd, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        VkViewport viewport = {
            0.0f,                 // x
            0.0f,                 // y
            (float)extent.width,  // width
            (float)extent.height, // height
            0.0f,                 // minDepth
            1.0f                  // maxDepth
        };
        vkCmdSetViewport(cmd, 0, 1, &viewport);
        
        VkRect2D scissor = {
            {0, 0}, // offset
            extent  // extent
        };
        vkCmdSetScissor(cmd, 0, 1, &scissor);

        VkDeviceSize offsets[] = {0};
        vkCmdBindVertexBuffers(cmd, 0, 1, &vertex_buffer, offsets);
        
        vkCmdDraw(cmd, vertex_count, instance_count, 0, 0);

        vkCmdEndRenderPass(cmd);
        ASSERT_VULKAN(vkEndCommandBuffer(cmd), "Failed to end the Vulkan command buffer");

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

        ASSERT_VULKAN(vkQueueSubmit(queue, 1, &submit_info, in_flight), "Failed to submit the Vulkan queue");

        VkPresentInfoKHR present_info = {0};
        present_info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        present_info.waitSemaphoreCount = 1;
        present_info.pWaitSemaphores = &render_finished;
        present_info.swapchainCount = 1;
        present_info.pSwapchains = &swapchain;
        present_info.pImageIndices = &img_index;

        ASSERT_VULKAN(vkQueuePresentKHR(queue, &present_info), "Failed to present the Vulkan queue");
    }

    ASSERT_VULKAN(vkDeviceWaitIdle(device), "Failed to wait for the Vulkan device");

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
