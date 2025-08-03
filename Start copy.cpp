#define GLFW_INCLUDE_VULKAN
#include "Start.h"
#include <iostream>
//#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>
#include <vector>
#include <set>
#include <algorithm>
#include <fstream>

Start::Start() {
}

void Start::run() {
    
    initWindow();
    initVulkan();
    mainLoop();
    cleanup();
}

void recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex,std::vector<VkFramebuffer> swapChainFramebuffers,VkExtent2D swapChainExtent,VkRenderPass renderPass,VkPipeline graphicsPipeline) {
    vkResetCommandBuffer(commandBuffer,0);
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        //beginInfo.flags = 0; // Optional
        //beginInfo.pInheritanceInfo = nullptr; // Optional

    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
        throw std::runtime_error("failed to begin recording command buffer!");
    }

    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = renderPass;
    renderPassInfo.framebuffer = swapChainFramebuffers[imageIndex];
    renderPassInfo.renderArea.offset = {0, 0};
    renderPassInfo.renderArea.extent = swapChainExtent;

    VkClearValue clearColor = {{{0.0f, 0.0f, 0.0f, 1.0f}}};
    renderPassInfo.clearValueCount = 1;
    renderPassInfo.pClearValues = &clearColor;

        

    vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, graphicsPipeline);

    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<float>(swapChainExtent.width);
    viewport.height = static_cast<float>(swapChainExtent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

        
    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = swapChainExtent;
    vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
    vkCmdDraw(commandBuffer, 3, 1, 0, 0);

    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        throw std::runtime_error("failed to record command buffer!");
    }
}



VkShaderModule CreateShaderModule(std::vector<char> datas,VkDevice device){
    VkShaderModuleCreateInfo ShaderModuleCreateInfo{};
    ShaderModuleCreateInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    ShaderModuleCreateInfo.codeSize = datas.size();
    ShaderModuleCreateInfo.pCode = reinterpret_cast<const uint32_t*>( datas.data());


    VkShaderModule shaderModule;

    vkCreateShaderModule(device,&ShaderModuleCreateInfo,nullptr,&shaderModule);

    return shaderModule;
}

std::vector<char> Start::LoadShaders(const std::string &path)
{
    std::ifstream file(path, std::ios::ate | std::ios::binary);

    if (!file.is_open()) {
        throw std::runtime_error("Failed to open shader file: " + path);
    }

    size_t fileSize = static_cast<size_t>(file.tellg());
    std::vector<char> buffer(fileSize);

    file.seekg(0);
    file.read(buffer.data(), fileSize);

    file.close();

    return buffer;
}



void Start::createV() {
    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "Hello Triangle";
    appInfo.applicationVersion = VK_MAKE_VERSION(0, 0, 1);
    appInfo.pEngineName = nullptr ; // "No Engine"
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.apiVersion = VK_API_VERSION_1_4;

    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;

    uint32_t glfwExtensionCount = 0;
    const char** glfwExtensions;

    glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

    std::vector<const char*> extensions1(glfwExtensions,glfwExtensions + glfwExtensionCount );
    
    
    

    createInfo.enabledExtensionCount = glfwExtensionCount;
    createInfo.ppEnabledExtensionNames = glfwExtensions;
    createInfo.enabledLayerCount = 0;
    VkResult result = vkCreateInstance(&createInfo, nullptr, &instance);
    if (vkCreateInstance(&createInfo, nullptr, &instance) != VK_SUCCESS) {
        std::cerr << "failed to create instance!";
    }
    VkSurfaceKHR surface;
    glfwCreateWindowSurface(instance, window, nullptr , &surface);


    uint32_t extensionCount = 0;
    vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, nullptr);
    std::vector<VkExtensionProperties> extensions(extensionCount);
    vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, extensions.data());

    std::cout << "available extensions:\n";

    for (const auto& extension : extensions) {
        std::cout << '\t' << extension.extensionName << '\n';
    }


    
    uint32_t deviseCount = 0;
    
    vkEnumeratePhysicalDevices(instance,&deviseCount ,nullptr );
    std::vector<VkPhysicalDevice> devises(deviseCount);
    vkEnumeratePhysicalDevices(instance,&deviseCount ,devises.data() );

    VkPhysicalDeviceProperties Realdevise;

    

    for (const auto& devise : devises) {
        
        vkGetPhysicalDeviceProperties(devise, &Realdevise);
        std::cout << Realdevise.deviceName << '\n';
    }

    physicadevise = devises.data()[0];
    
    

    

    // unit32_t potok 1
    // unit32_t potok 2

    uint32_t familyPropertieshow = 0;

    vkGetPhysicalDeviceQueueFamilyProperties(physicadevise, &familyPropertieshow, nullptr);

    std::vector<VkQueueFamilyProperties>queueFamilyProperties(familyPropertieshow);
    vkGetPhysicalDeviceQueueFamilyProperties(physicadevise, &familyPropertieshow, queueFamilyProperties.data());

    std::vector<uint32_t> graphicsPotokIndex ;
    std::vector<uint32_t> BrawPotokIndex ;
    int rol = 0;
    for(VkQueueFamilyProperties fghh : queueFamilyProperties ){

        if (fghh.queueFlags & VK_QUEUE_GRAPHICS_BIT)
        {
            graphicsPotokIndex.push_back (rol);
            
        }
        VkBool32 sizeSuportSutfase = false;
        vkGetPhysicalDeviceSurfaceSupportKHR(physicadevise, rol , surface,&sizeSuportSutfase);

        if (sizeSuportSutfase)
        {
            BrawPotokIndex.push_back (rol);
            
        }
        
        
        //std::cout <<  fghh.timestampValidBits << "\n";
        //std::cout <<  fghh.queueCount << "\n";
        //std::cout <<  fghh.queueFlags << "\n";
        rol++;
        
    }

    std::vector<uint32_t> allWorkPotok = {};

    allWorkPotok.insert(allWorkPotok.end(), graphicsPotokIndex.begin(),graphicsPotokIndex.end());
    allWorkPotok.insert(allWorkPotok.end(),BrawPotokIndex.begin(),BrawPotokIndex.end());
    allWorkPotok.erase(std::unique(allWorkPotok.begin(), allWorkPotok.end()), allWorkPotok.end()); 


    

    VkPhysicalDeviceFeatures vkFeatures = {};

    std::vector<VkDeviceQueueCreateInfo> deviceQueueCreateInfos ;
    VkDeviceQueueCreateInfo deviceQueueCreateInfo = {};

    const float priority =  1.0f;

    

    for (const auto i : allWorkPotok){
        std::cout << i ;
    }
    if (allWorkPotok.size() <= 0) {
        std::cerr <<"Failed to find a queue family that supports VK_QUEUE_GRAPHICS_BIT or surface presentation.";
    }

    for (const uint32_t i : allWorkPotok)
    {
        
        deviceQueueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        deviceQueueCreateInfo.queueCount = 1; //graphicsPotokIndex.size()
        deviceQueueCreateInfo.queueFamilyIndex = i;
        deviceQueueCreateInfo.pQueuePriorities = &priority ;

        deviceQueueCreateInfos.push_back(deviceQueueCreateInfo);
        deviceQueueCreateInfo = {};
    }
    
    

    


    VkDeviceCreateInfo deviceCreateInfo = {};

    deviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;

    const std::vector<const char*> enabledExtensionNames = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    
    deviceCreateInfo.enabledExtensionCount = static_cast<uint32_t> (enabledExtensionNames.size());

    deviceCreateInfo.ppEnabledExtensionNames = enabledExtensionNames.data();
    deviceCreateInfo.pEnabledFeatures = &vkFeatures;

    deviceCreateInfo.queueCreateInfoCount=static_cast<uint32_t>( deviceQueueCreateInfos.size());
    deviceCreateInfo.pQueueCreateInfos = deviceQueueCreateInfos.data();


    
    vkCreateDevice(physicadevise,&deviceCreateInfo,nullptr,&device);






    
    VkSwapchainCreateInfoKHR SwapChainCreateInfo{};

    SwapChainCreateInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    SwapChainCreateInfo.surface = surface;
    SwapChainCreateInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    SwapChainCreateInfo.clipped = VK_TRUE;
    SwapChainCreateInfo.oldSwapchain = VK_NULL_HANDLE;
    SwapChainCreateInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    SwapChainCreateInfo.imageArrayLayers = 1;

    

    std::vector<uint32_t> queueFamilyIndex;
    queueFamilyIndex.insert(queueFamilyIndex.end(), graphicsPotokIndex.begin(), graphicsPotokIndex.end());
    queueFamilyIndex.insert(queueFamilyIndex.end(), BrawPotokIndex.begin(), BrawPotokIndex.end());

    if (graphicsPotokIndex != BrawPotokIndex){
        SwapChainCreateInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT ;
        SwapChainCreateInfo.queueFamilyIndexCount = queueFamilyIndex.size();
        SwapChainCreateInfo.pQueueFamilyIndices = queueFamilyIndex.data();

    } else{
        SwapChainCreateInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE ;
        //SwapChainCreateInfo.queueFamilyIndexCount = queueFamilyIndex.size();
        //SwapChainCreateInfo.pQueueFamilyIndices = queueFamilyIndex.data();
    }


    uint32_t formatCounter;
    vkGetPhysicalDeviceSurfaceFormatsKHR(physicadevise,surface,&formatCounter,nullptr);
    std::vector<VkSurfaceFormatKHR> swapChainFormats(formatCounter);
    vkGetPhysicalDeviceSurfaceFormatsKHR(physicadevise,surface,&formatCounter,swapChainFormats.data());
    
    

    uint32_t ppresentModeCount;
    vkGetPhysicalDeviceSurfacePresentModesKHR(physicadevise,surface,&ppresentModeCount,nullptr);
    std::vector<VkPresentModeKHR> presentModes(ppresentModeCount);
    vkGetPhysicalDeviceSurfacePresentModesKHR(physicadevise,surface,&ppresentModeCount,presentModes.data());
    
    VkSurfaceCapabilitiesKHR psurfaceCapabilities;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicadevise,surface,&psurfaceCapabilities);
    VkExtent2D extend = psurfaceCapabilities.currentExtent;
    uint32_t imageCount = psurfaceCapabilities.minImageCount + 1;
    

    VkSurfaceFormatKHR Sformat = swapChainFormats.data()[0];
    for(VkSurfaceFormatKHR j :swapChainFormats ){
        if (j.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR && j.format == VK_FORMAT_B8G8R8A8_SRGB){
            Sformat = j;
            break;
        }
    }


    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_RELAXED_KHR;
    for(VkPresentModeKHR j :presentModes ){
        if (j == VK_PRESENT_MODE_MAILBOX_KHR){
            presentMode = VK_PRESENT_MODE_MAILBOX_KHR;
            break;
        }
    }

    SwapChainCreateInfo.presentMode = presentMode;
    SwapChainCreateInfo.imageExtent = extend;
    SwapChainCreateInfo.minImageCount = imageCount;
    SwapChainCreateInfo.preTransform = psurfaceCapabilities.currentTransform;
    SwapChainCreateInfo.imageFormat = Sformat.format;
    SwapChainCreateInfo.imageColorSpace = Sformat.colorSpace;

    
    

    vkCreateSwapchainKHR(device, &SwapChainCreateInfo,nullptr, &SwapChain);


    
    uint32_t SwapChainImageC;
    vkGetSwapchainImagesKHR(device,SwapChain,&SwapChainImageC,nullptr);
    std::vector<VkImage> SwapChainImages(SwapChainImageC);
    vkGetSwapchainImagesKHR(device,SwapChain,&SwapChainImageC,SwapChainImages.data());

    VkFormat swapChainImageFormat = Sformat.format ;
    swapChainImagesViews.resize(SwapChainImages.size());
    int run_vk_imaages = 0;
    swapChainExtent = extend;
    for (VkImage h : SwapChainImages)
    {
        VkImageViewCreateInfo imageViewCreateInfo{};
        imageViewCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        imageViewCreateInfo.image = h ;
        imageViewCreateInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        imageViewCreateInfo.format = swapChainImageFormat;
        imageViewCreateInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        imageViewCreateInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        imageViewCreateInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        imageViewCreateInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
        imageViewCreateInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        imageViewCreateInfo.subresourceRange.baseArrayLayer = 0;
        imageViewCreateInfo.subresourceRange.layerCount = 1;
        imageViewCreateInfo.subresourceRange.layerCount = 1;
        imageViewCreateInfo.subresourceRange.baseMipLevel = 0;
        if (vkCreateImageView(device,&imageViewCreateInfo,nullptr,&swapChainImagesViews[run_vk_imaages]) != VK_SUCCESS){
            throw std::runtime_error("failed to create image views!");
        }else
        {
            std::cout << "successfully to create image views :)"<< std::endl ;
        }
        
        run_vk_imaages++;
    }

    VkAttachmentDescription collorAttachmentDescription {};
    collorAttachmentDescription.format = swapChainImageFormat;
    collorAttachmentDescription.samples = VK_SAMPLE_COUNT_1_BIT;
    collorAttachmentDescription.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    collorAttachmentDescription.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    collorAttachmentDescription.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    collorAttachmentDescription.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    collorAttachmentDescription.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    collorAttachmentDescription.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference collorAttachmentReference{};
    collorAttachmentReference.attachment= 0 ;
    collorAttachmentReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpassDescription{};
    subpassDescription.colorAttachmentCount = 1;
    subpassDescription.pColorAttachments = &collorAttachmentReference;
    subpassDescription.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;


    VkSubpassDependency dependency {};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.srcAccessMask = 0;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    




    VkRenderPassCreateInfo renderPassCreateInfo = {};
    renderPassCreateInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassCreateInfo.attachmentCount = 1;
    renderPassCreateInfo.pAttachments = &collorAttachmentDescription;
    renderPassCreateInfo.subpassCount = 1;
    renderPassCreateInfo.pSubpasses= &subpassDescription ;
    renderPassCreateInfo.dependencyCount = 1;
    renderPassCreateInfo.pDependencies = &dependency;
    //renderPassCreateInfo.pDependencies


    
    vkCreateRenderPass(device,&renderPassCreateInfo,nullptr,&renderPass);

    std::string Vertex("./Shaders/Vertex.spv" );
    std::string Fragment("./Shaders/Fragment.spv");
    

    std::vector<char> fragmentBuffer =  LoadShaders(Fragment);
    std::vector<char> VertexBuffer =  LoadShaders(Vertex);

    VkShaderModule shaderModuleFragment = CreateShaderModule(fragmentBuffer,device);
    VkShaderModule shaderModuleVertex = CreateShaderModule(VertexBuffer,device);

    VkPipelineShaderStageCreateInfo vertShaderStageInfo{};
    vertShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
    vertShaderStageInfo.module = shaderModuleVertex;
    vertShaderStageInfo.pName = "main";

    VkPipelineShaderStageCreateInfo fragShaderStageInfo{};
    fragShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    fragShaderStageInfo.module = shaderModuleFragment;
    fragShaderStageInfo.pName = "main";

    VkPipelineShaderStageCreateInfo shaderStages[] = {vertShaderStageInfo, fragShaderStageInfo};

    std::vector<VkDynamicState> dynamicStates = {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR
    };

    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
    dynamicState.pDynamicStates = dynamicStates.data();

    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInputInfo.vertexBindingDescriptionCount = 0;
    vertexInputInfo.pVertexBindingDescriptions = nullptr; // Optional
    vertexInputInfo.vertexAttributeDescriptionCount = 0;
    vertexInputInfo.pVertexAttributeDescriptions = nullptr;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    inputAssembly.primitiveRestartEnable = VK_FALSE;

    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = (float) swapChainExtent.width;
    viewport.height = (float) swapChainExtent.height;
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;

    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = swapChainExtent;

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.pViewports = &viewport;
    viewportState.scissorCount = 1;
    viewportState.pScissors = &scissor;

    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable = VK_FALSE;
    rasterizer.rasterizerDiscardEnable = VK_FALSE;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.lineWidth = 1.0f;
    rasterizer.cullMode = VK_CULL_MODE_BACK_BIT;
    rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
    rasterizer.depthBiasEnable = VK_FALSE;
    rasterizer.depthBiasConstantFactor = 0.0f; // Optional
    rasterizer.depthBiasClamp = 0.0f; // Optional
    rasterizer.depthBiasSlopeFactor = 0.0f; // Optional

    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    multisampling.minSampleShading = 1.0f; // Optional
    multisampling.pSampleMask = nullptr; // Optional
    multisampling.alphaToCoverageEnable = VK_FALSE; // Optional
    multisampling.alphaToOneEnable = VK_FALSE; // Optional

    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    colorBlendAttachment.blendEnable = VK_FALSE;
    colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE; // Optional
    colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ZERO; // Optional
    colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD; // Optional
    colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; // Optional
    colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO; // Optional
    colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;


    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable = VK_FALSE;
    colorBlending.logicOp = VK_LOGIC_OP_COPY; // Optional
    colorBlending.attachmentCount = 1;
    colorBlending.pAttachments = &colorBlendAttachment;
    colorBlending.blendConstants[0] = 0.0f; // Optional
    colorBlending.blendConstants[1] = 0.0f; // Optional
    colorBlending.blendConstants[2] = 0.0f; // Optional
    colorBlending.blendConstants[3] = 0.0f; // Optional


    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 0; // Optional
    pipelineLayoutInfo.pSetLayouts = nullptr; // Optional
    pipelineLayoutInfo.pushConstantRangeCount = 0; // Optional
    pipelineLayoutInfo.pPushConstantRanges = nullptr; // Optional

    

    if (vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr, &pipelineLayout) != VK_SUCCESS) {
        throw std::runtime_error("failed to create pipeline layout!");
    }

    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = shaderStages;

    pipelineInfo.pVertexInputState = &vertexInputInfo;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pDepthStencilState = nullptr; // Optional
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.pDynamicState = &dynamicState;

    pipelineInfo.layout = pipelineLayout;

    pipelineInfo.renderPass = renderPass;
    pipelineInfo.subpass = 0;

    pipelineInfo.basePipelineHandle = VK_NULL_HANDLE; // Optional
    pipelineInfo.basePipelineIndex = -1; // Optional

    

    if (vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &graphicsPipeline) != VK_SUCCESS) {
        throw std::runtime_error("failed to create graphics pipeline!");
    }


    swapChainFramebuffers.resize(swapChainImagesViews.size());

    for (size_t i = 0; i < swapChainImagesViews.size(); i++) {
        VkImageView attachments[] = {
            swapChainImagesViews[i]
        };

        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = renderPass;
        framebufferInfo.attachmentCount = 1;
        framebufferInfo.pAttachments = attachments;
        framebufferInfo.width = swapChainExtent.width;
        framebufferInfo.height = swapChainExtent.height;
        framebufferInfo.layers = 1;

        if (vkCreateFramebuffer(device, &framebufferInfo, nullptr, &swapChainFramebuffers[i]) != VK_SUCCESS) {
            throw std::runtime_error("failed to create framebuffer!");
        }
        
    
    }

    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = graphicsPotokIndex[0];


    if (vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool) != VK_SUCCESS) {
        throw std::runtime_error("failed to create command pool!");
    }

    
    commandBuffer.resize(max_potok);

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = commandPool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = (uint32_t)commandBuffer.size();

    if (vkAllocateCommandBuffers(device, &allocInfo, commandBuffer.data()) != VK_SUCCESS) {
        throw std::runtime_error("failed to allocate command buffers!");
    }

    inFlightFence.resize(max_potok);
    renderFinishedSemaphore.resize(max_potok);
    imageAvailableSemaphore.resize(max_potok);

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;

    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    for (size_t i = 0; i < max_potok; i++)
    {
        if (vkCreateSemaphore(device, &semaphoreInfo, nullptr, &imageAvailableSemaphore[i]) != VK_SUCCESS ||
            vkCreateSemaphore(device, &semaphoreInfo, nullptr, &renderFinishedSemaphore[i]) != VK_SUCCESS ||
            vkCreateFence(device, &fenceInfo, nullptr, &inFlightFence[i]) != VK_SUCCESS) {
            throw std::runtime_error("failed to create semaphores!");
        }
    }
    
    vkGetDeviceQueue(device,graphicsPotokIndex[0],0,&graphicsQueue);
    vkGetDeviceQueue(device,BrawPotokIndex[0],0,&presentQueue);
    
    

    
}





void Start::initWindow() {
    if (!glfwInit()) {
        std::cerr <<"Failed to initialize GLFW!";
    }
    glfwInit();

    const GLFWvidmode * mode = glfwGetVideoMode(glfwGetPrimaryMonitor());

    if (!mode) {
        std::cerr <<"Failed to get primary monitor ";
    }else{
        Start::WIDTH = mode->width;
        Start::HEIGHT = mode->height;
    }



    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    //glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

    window = glfwCreateWindow(WIDTH/2, HEIGHT/2, "Vulkan", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        std::cerr <<"Failed to create GLFW window!";
    }
}

void Start::initVulkan() {
    createV();
}

void Start::createInstance()
{
    
}

void Start::mainLoop() {
    uint32_t curent_frame =0;
    while (!glfwWindowShouldClose(window)) {
        
        glfwPollEvents();

        

        draws_screeen(curent_frame);
        

        curent_frame = (curent_frame+1)% max_potok;
    }
}

void Start::draws_screeen(uint32_t curent_frame)
{
    uint32_t miageIngex;
    vkAcquireNextImageKHR(device,SwapChain,UINT64_MAX, imageAvailableSemaphore[curent_frame] ,VK_NULL_HANDLE,&miageIngex);

        

        
    recordCommandBuffer(commandBuffer[curent_frame],miageIngex,swapChainFramebuffers,swapChainExtent,renderPass,graphicsPipeline);

    VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};

    VkSemaphore waitSemaphores[] = {imageAvailableSemaphore[curent_frame]};
    VkSemaphore signalSemaphores[] = {renderFinishedSemaphore[curent_frame]};
    VkSwapchainKHR sawpChains[] = {SwapChain};

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer[curent_frame];
    submitInfo.pWaitDstStageMask = waitStages;
    submitInfo.pWaitSemaphores = waitSemaphores;
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;


        


    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = sawpChains;
    presentInfo.pImageIndices = &miageIngex;


        



    vkQueueSubmit(graphicsQueue,1,&submitInfo,inFlightFence[curent_frame]);

    vkQueuePresentKHR(presentQueue, &presentInfo);
}

void Start::cleanup() {
    std::cout << "delete";
    for (auto imageView : swapChainImagesViews) {
        vkDestroyImageView(device, imageView, nullptr);
        
    }
    for (auto framebuffer : swapChainFramebuffers) {
        vkDestroyFramebuffer(device, framebuffer, nullptr);
    }
    vkDestroyCommandPool(device, commandPool, nullptr);

    
    vkDestroyRenderPass(device, renderPass, nullptr);

    vkDestroyPipeline(device, graphicsPipeline, nullptr);
    vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
    
    vkDestroyInstance(instance, nullptr);
    glfwDestroyWindow(window);
    glfwTerminate();
}
