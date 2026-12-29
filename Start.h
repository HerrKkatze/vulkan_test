#ifndef START_CLASS_H
#define START_CLASS_H



#include <vector>
#include <array>
#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>
#include <string>
#include <glm/glm.hpp>
#include "include/vk_mem_alloc.h" 


#include "include/stb_image.h"

struct Vertex {
    glm::vec3 pos;
    glm::vec3 color;
    glm::vec3 normal;
    glm::vec2 texCoord;

    static VkVertexInputBindingDescription getBindingDescription();
    static std::array<VkVertexInputAttributeDescription, 4> getAttributeDescriptions();
};

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
};

MeshData loadOBJ(const std::string& path, float targetSize = 2.0f);


class Start {
    public:
        bool framebufferResized = false;
        int WIDTH = 800;
        int HEIGHT = 600;
        Start();        // Конструктор
        void run();     // Запускает игру

    private:
        
        GLFWwindow* window;
        VkSurfaceKHR surface;
        VkDebugUtilsMessengerEXT debugMessenger;
        VkInstance instance;
        VkDevice device;
        std::vector<VkImageView> swapChainImagesViews;
        VkPipelineLayout pipelineLayout;
        VkPipeline graphicsPipeline;
        VkRenderPass renderPass;
        std::vector<VkFramebuffer> swapChainFramebuffers;
        VkCommandPool commandPool;
        VkPhysicalDevice physicadevise;
        VkCommandBufferBeginInfo beginInfo{};
        VkSwapchainKHR SwapChain;
        VkExtent2D swapChainExtent;
        
        
        std::vector<VkCommandBuffer> commandBuffers{};
        const int max_potok = 2;
        std::vector<VkSemaphore> imageAvailableSemaphore{};
        std::vector<VkSemaphore> renderFinishedSemaphore{};
        std::vector<VkFence> inFlightFence{};
        VkQueue graphicsQueue;
        VkQueue presentQueue;
        std::vector<VkSurfaceFormatKHR> swapChainFormats{};
        //VkSurfaceKHR surface;
        uint32_t graphicsQueueFamilyIndex  ;
        uint32_t presentQueueFamilyIndex  ;
        uint32_t SwapChainImageC;
        VkFormat swapChainImageFormat;
        std::vector<VkImage> SwapChainImages;
        VkBuffer vertexBuffer;
        VkMemoryRequirements memRequirements;
        VkDeviceMemory vertexBufferMemory;
        
        VkBuffer indexBuffer;
        VkDeviceMemory indexBufferMemory;

        std::vector<VkBuffer> uniformBuffers;
        std::vector<VmaAllocation> uniformBuffersMemory;
        std::vector<void*> uniformBuffersMapped;
        
        VkDescriptorSetLayout descriptorSetLayout;
        
        

        VmaAllocator allocator;
        VmaAllocation vertexBufferAllocation;
        VmaAllocation indexBufferAllocation;
        VkDescriptorPool descriptorPool;
        std::vector<VkDescriptorSet> descriptorSets;

        VkImage textureImage = VK_NULL_HANDLE;
        VmaAllocation textureImageMemory = VK_NULL_HANDLE;
        VkImageView textureImageView = VK_NULL_HANDLE;
        VkSampler textureSampler = VK_NULL_HANDLE;

        VkImage depthImage = VK_NULL_HANDLE;
        VmaAllocation depthImageMemory = VK_NULL_HANDLE;
        VkImageView depthImageView = VK_NULL_HANDLE;

        struct Model {
            VkBuffer vertexBuffer = VK_NULL_HANDLE;
            VmaAllocation vertexAllocation = VK_NULL_HANDLE;
            VkBuffer indexBuffer = VK_NULL_HANDLE;
            VmaAllocation indexAllocation = VK_NULL_HANDLE;
            uint32_t indexCount = 0;
            glm::mat4 transform{1.0f};
            glm::vec3 boundsCenter{0.0f};
            float boundsRadius = 0.0f;
        };
        std::vector<Model> models;

        struct UniformBufferObject {
            glm::mat4 view;
            glm::mat4 proj;
        };

        struct PushConstants {
            glm::mat4 model;
            glm::vec4 params; // x = useTexture
        };

        std::array<glm::mat4, 2> modelMatrices{
            glm::mat4(1.0f),
            glm::mat4(1.0f)
        };

        std::array<glm::vec4, 6> frustumPlanes{};

        // Camera (world is Z-up)
        glm::vec3 cameraPos{0.0f, -4.5f, 1.8f};
        glm::vec3 cameraFront{0.0f, 0.9285f, -0.3714f};
        float cameraYaw = 90.0f;
        float cameraPitch = -21.8f;
        double lastMouseX = 0.0;
        double lastMouseY = 0.0;
        bool firstMouse = true;


         
        

        //void createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkBuffer& buffer, VkDeviceMemory& bufferMemory);
        void initWindow();
        void initAllocator();
        
    
        void cleanUpSwapChain();
        
        void createTextureImage();
        void createTextureImageView();
        void createTextureSampler();
        VkImageView createImageView(VkImage image, VkFormat format, VkImageAspectFlags aspectFlags);
        void transitionImageLayout(VkImage image, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout);
        void copyBufferToImage(VkBuffer buffer, VkImage image, uint32_t width, uint32_t height);
        VkCommandBuffer beginSingleTimeCommands();
        void endSingleTimeCommands(VkCommandBuffer commandBuffer);
        VkFormat findDepthFormat();
        void createDepthResources();
        void createInstance();
        void createSurface();
        void pickPhysicalDevice();
        void createLogicalDevice();
        void createSwapChain();
        void createRenderPass();
        void createImageViews();
        void createDescriptorSetLayout();
        void createGraphicsPipeline();
        void createFramebuffers();
        void updateUniformBuffer(uint32_t curent_frame);
        void updateFrustumPlanes(const glm::mat4& view, const glm::mat4& proj);
        bool isSphereVisible(const glm::vec3& center, float radius) const;
        void createDescriptorPool();
        void createDescriptorSets();
        void recreasteSwapChain();
        void createCommandPool();
        void createCommandBuffers();
        void createSyncObjects();
        std::vector<char> LoadShaders(const std::string& path);
        void initVulkan();
        void mainLoop();
        void draws_screeen(uint32_t f);
        void cleanup();
        void recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex , uint32_t currentFrame);
        void createBuffer (VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkBuffer& buffer, VkDeviceMemory& bufferMemory);
        void createVertexBuffer();
        void createModelBuffers(const std::string& name, const glm::mat4& transform = glm::mat4(1.0f));
        void processInput(float deltaTime);
        void updateCameraVectors();
        static void mouseCallback(GLFWwindow* window, double xpos, double ypos);
        void copyBuffer(VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size);
        void createIndexBuffer();
        void createUniformBuffers();
        void copyToBufferVMA(VmaAllocation allocation, const void* data, size_t size);
        void createBufferVMA(VkDeviceSize size, VkBufferUsageFlags usage, 
                    VmaMemoryUsage memoryUsage, VkBuffer& buffer, 
                    VmaAllocation& allocation) ;

        void createImage(uint32_t width, uint32_t height, VkFormat format, VkImageTiling tiling, VkImageUsageFlags usage, VmaMemoryUsage memoryUsage, VkImage &image, VmaAllocation &imageMemory);
        

        

        
};

#endif // START_CLASS_H
