#define GLFW_INCLUDE_VULKAN
#define VMA_IMPLEMENTATION 

#include "Start.h"
#include <iostream>

//#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>
#include <vector>
#include <set>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <cmath>
#include <cfloat>
#include <cstdint>
#include <chrono>
#include <thread>
#include <glm/glm.hpp>
#include <glm/geometric.hpp>
#include <array>
#include "include/vk_mem_alloc.h" 
#include <glm/gtc/matrix_transform.hpp>
#define STB_IMAGE_IMPLEMENTATION
#include "include/stb_image.h"

#include <chrono>



Start::Start() {
    updateCameraVectors();
}


uint32_t findMemoryType( VkPhysicalDevice physicalDevice ,uint32_t typeFilter, VkMemoryPropertyFlags properties) {
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProperties);

    for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
        if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }

    throw std::runtime_error("failed to find suitable memory type!");
}

VkVertexInputBindingDescription Vertex::getBindingDescription() {
    VkVertexInputBindingDescription bindingDescription{};
    bindingDescription.binding = 0;
    bindingDescription.stride = sizeof(Vertex);
    bindingDescription.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    return bindingDescription;
}

std::array<VkVertexInputAttributeDescription, 4> Vertex::getAttributeDescriptions() {
    std::array<VkVertexInputAttributeDescription, 4> attributeDescriptions{};

    attributeDescriptions[0].binding = 0;
    attributeDescriptions[0].location = 0;
    attributeDescriptions[0].format = VK_FORMAT_R32G32B32_SFLOAT;
    attributeDescriptions[0].offset = offsetof(Vertex, pos);

    attributeDescriptions[1].binding = 0;
    attributeDescriptions[1].location = 1;
    attributeDescriptions[1].format = VK_FORMAT_R32G32B32_SFLOAT;
    attributeDescriptions[1].offset = offsetof(Vertex, color);

    attributeDescriptions[2].binding = 0;
    attributeDescriptions[2].location = 2;
    attributeDescriptions[2].format = VK_FORMAT_R32G32B32_SFLOAT;
    attributeDescriptions[2].offset = offsetof(Vertex, normal);

    attributeDescriptions[3].binding = 0;
    attributeDescriptions[3].location = 3;
    attributeDescriptions[3].format = VK_FORMAT_R32G32_SFLOAT;
    attributeDescriptions[3].offset = offsetof(Vertex, texCoord);

    return attributeDescriptions;
}

static int parseObjIndex(const std::string& token, size_t count) {
    if (token.empty()) {
        return -1;
    }
    int index = std::stoi(token);
    if (index < 0) {
        return static_cast<int>(count) + index;
    }
    return index - 1;
}

// Loads a Wavefront .obj model:
// - v (x y z [r g b]), vt, vn
// - faces with v, v/vt, v//vn, v/vt/vn, negative indices and n-gons
// - computes smooth normals if the file has no vn
// - centers the model at the origin and scales it so its largest dimension equals targetSize
MeshData loadOBJ(const std::string& path, float targetSize) {
    std::ifstream file(path);
    if (!file.is_open()) {
        throw std::runtime_error("failed to open model: " + path);
    }

    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> colors;
    std::vector<glm::vec2> texCoords;
    std::vector<glm::vec3> normals;

    MeshData mesh;
    std::vector<uint8_t> vertexHasNormal;
    std::unordered_map<uint64_t, uint32_t> vertexLookup;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }

        std::istringstream ss(line);
        std::string type;
        ss >> type;

        if (type == "v") {
            glm::vec3 pos{};
            ss >> pos.x >> pos.y >> pos.z;
            positions.push_back(pos);

            float r = 1.0f, g = 1.0f, b = 1.0f;
            if (ss >> r >> g >> b) {
                colors.push_back({r, g, b});
            } else {
                colors.push_back({1.0f, 1.0f, 1.0f});
            }
        } else if (type == "vt") {
            glm::vec2 uv{};
            ss >> uv.x >> uv.y;
            texCoords.push_back(uv);
        } else if (type == "vn") {
            glm::vec3 n{};
            ss >> n.x >> n.y >> n.z;
            normals.push_back(n);
        } else if (type == "f") {
            std::vector<uint32_t> faceIndices;
            std::string token;

            while (ss >> token) {
                size_t slash1 = token.find('/');
                std::string posToken = (slash1 == std::string::npos) ? token : token.substr(0, slash1);
                int posIndex = parseObjIndex(posToken, positions.size());

                int texIndex = -1;
                int normalIndex = -1;
                if (slash1 != std::string::npos) {
                    size_t slash2 = token.find('/', slash1 + 1);
                    std::string texToken = (slash2 == std::string::npos)
                        ? token.substr(slash1 + 1)
                        : token.substr(slash1 + 1, slash2 - slash1 - 1);
                    texIndex = parseObjIndex(texToken, texCoords.size());

                    if (slash2 != std::string::npos) {
                        std::string normalToken = token.substr(slash2 + 1);
                        normalIndex = parseObjIndex(normalToken, normals.size());
                    }
                }

                if (posIndex < 0 || posIndex >= static_cast<int>(positions.size())) {
                    throw std::runtime_error("invalid vertex index in model: " + path);
                }

                uint64_t key =
                    (static_cast<uint64_t>(posIndex + 1) << 42) |
                    (static_cast<uint64_t>(texIndex + 1) << 21) |
                    static_cast<uint64_t>(normalIndex + 1);

                auto found = vertexLookup.find(key);
                uint32_t vertexIndex = 0;
                if (found == vertexLookup.end()) {
                    Vertex vertex{};
                    vertex.pos = positions[posIndex];
                    vertex.color = colors[posIndex];
                    vertex.texCoord = (texIndex >= 0 && texIndex < static_cast<int>(texCoords.size()))
                        ? texCoords[texIndex] : glm::vec2(0.0f);
                    if (normalIndex >= 0 && normalIndex < static_cast<int>(normals.size())) {
                        vertex.normal = glm::normalize(normals[normalIndex]);
                    } else {
                        vertex.normal = glm::vec3(0.0f);
                    }

                    vertexIndex = static_cast<uint32_t>(mesh.vertices.size());
                    mesh.vertices.push_back(vertex);
                    vertexHasNormal.push_back(normalIndex >= 0 ? 1 : 0);
                    vertexLookup.emplace(key, vertexIndex);
                } else {
                    vertexIndex = found->second;
                }

                faceIndices.push_back(vertexIndex);
            }

            for (size_t i = 1; i + 1 < faceIndices.size(); ++i) {
                mesh.indices.push_back(faceIndices[0]);
                mesh.indices.push_back(faceIndices[i]);
                mesh.indices.push_back(faceIndices[i + 1]);
            }
        }
    }

    if (mesh.vertices.empty() || mesh.indices.empty()) {
        throw std::runtime_error("model has no geometry: " + path);
    }

    // Smooth normals for files without vn
    std::vector<glm::vec3> accumulatedNormals(mesh.vertices.size(), glm::vec3(0.0f));
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        uint32_t a = mesh.indices[i];
        uint32_t b = mesh.indices[i + 1];
        uint32_t c = mesh.indices[i + 2];
        glm::vec3 faceNormal = glm::cross(
            mesh.vertices[b].pos - mesh.vertices[a].pos,
            mesh.vertices[c].pos - mesh.vertices[a].pos);

        if (!vertexHasNormal[a]) accumulatedNormals[a] += faceNormal;
        if (!vertexHasNormal[b]) accumulatedNormals[b] += faceNormal;
        if (!vertexHasNormal[c]) accumulatedNormals[c] += faceNormal;
    }

    for (size_t i = 0; i < mesh.vertices.size(); ++i) {
        if (!vertexHasNormal[i]) {
            float len = glm::length(accumulatedNormals[i]);
            mesh.vertices[i].normal = (len > 0.000001f)
                ? accumulatedNormals[i] / len
                : glm::vec3(0.0f, 0.0f, 1.0f);
        }
    }

    // Normalize scale and center
    glm::vec3 minBounds = mesh.vertices[0].pos;
    glm::vec3 maxBounds = mesh.vertices[0].pos;
    for (const Vertex& vertex : mesh.vertices) {
        minBounds = glm::min(minBounds, vertex.pos);
        maxBounds = glm::max(maxBounds, vertex.pos);
    }

    glm::vec3 center = (minBounds + maxBounds) * 0.5f;
    glm::vec3 extent = maxBounds - minBounds;
    float maxExtent = std::max(extent.x, std::max(extent.y, extent.z));
    float scale = (maxExtent > 0.0f) ? targetSize / maxExtent : 1.0f;

    for (Vertex& vertex : mesh.vertices) {
        vertex.pos = (vertex.pos - center) * scale;
    }

    return mesh;
}

const std::vector<Vertex> vertices = {
    // +Z
    {{-0.5f, -0.5f,  0.5f}, {1, 1, 1}, {0, 0, 1}, {0.0f, 1.0f}},
    {{ 0.5f, -0.5f,  0.5f}, {1, 1, 1}, {0, 0, 1}, {1.0f, 1.0f}},
    {{ 0.5f,  0.5f,  0.5f}, {1, 1, 1}, {0, 0, 1}, {1.0f, 0.0f}},
    {{-0.5f,  0.5f,  0.5f}, {1, 1, 1}, {0, 0, 1}, {0.0f, 0.0f}},
    // -Z
    {{ 0.5f, -0.5f, -0.5f}, {1, 1, 1}, {0, 0, -1}, {0.0f, 1.0f}},
    {{-0.5f, -0.5f, -0.5f}, {1, 1, 1}, {0, 0, -1}, {1.0f, 1.0f}},
    {{-0.5f,  0.5f, -0.5f}, {1, 1, 1}, {0, 0, -1}, {1.0f, 0.0f}},
    {{ 0.5f,  0.5f, -0.5f}, {1, 1, 1}, {0, 0, -1}, {0.0f, 0.0f}},
    // +X
    {{ 0.5f, -0.5f,  0.5f}, {1, 1, 1}, {1, 0, 0}, {0.0f, 1.0f}},
    {{ 0.5f, -0.5f, -0.5f}, {1, 1, 1}, {1, 0, 0}, {1.0f, 1.0f}},
    {{ 0.5f,  0.5f, -0.5f}, {1, 1, 1}, {1, 0, 0}, {1.0f, 0.0f}},
    {{ 0.5f,  0.5f,  0.5f}, {1, 1, 1}, {1, 0, 0}, {0.0f, 0.0f}},
    // -X
    {{-0.5f, -0.5f, -0.5f}, {1, 1, 1}, {-1, 0, 0}, {0.0f, 1.0f}},
    {{-0.5f, -0.5f,  0.5f}, {1, 1, 1}, {-1, 0, 0}, {1.0f, 1.0f}},
    {{-0.5f,  0.5f,  0.5f}, {1, 1, 1}, {-1, 0, 0}, {1.0f, 0.0f}},
    {{-0.5f,  0.5f, -0.5f}, {1, 1, 1}, {-1, 0, 0}, {0.0f, 0.0f}},
    // +Y
    {{-0.5f,  0.5f,  0.5f}, {1, 1, 1}, {0, 1, 0}, {0.0f, 1.0f}},
    {{ 0.5f,  0.5f,  0.5f}, {1, 1, 1}, {0, 1, 0}, {1.0f, 1.0f}},
    {{ 0.5f,  0.5f, -0.5f}, {1, 1, 1}, {0, 1, 0}, {1.0f, 0.0f}},
    {{-0.5f,  0.5f, -0.5f}, {1, 1, 1}, {0, 1, 0}, {0.0f, 0.0f}},
    // -Y
    {{-0.5f, -0.5f, -0.5f}, {1, 1, 1}, {0, -1, 0}, {0.0f, 1.0f}},
    {{ 0.5f, -0.5f, -0.5f}, {1, 1, 1}, {0, -1, 0}, {1.0f, 1.0f}},
    {{ 0.5f, -0.5f,  0.5f}, {1, 1, 1}, {0, -1, 0}, {1.0f, 0.0f}},
    {{-0.5f, -0.5f,  0.5f}, {1, 1, 1}, {0, -1, 0}, {0.0f, 0.0f}}
};

const std::vector<uint16_t> indices = {
    0, 1, 2, 2, 3, 0,          // +Z
    4, 5, 6, 6, 7, 4,          // -Z
    8, 9, 10, 10, 11, 8,       // +X
    12, 13, 14, 14, 15, 12,    // -X
    16, 17, 18, 18, 19, 16,    // +Y
    20, 21, 22, 22, 23, 20     // -Y
};
        

void Start::run() {
    
    initWindow();
    initVulkan();
    mainLoop();
    cleanup();
}

void Start::recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex, uint32_t currentFrame) {
    
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
        throw std::runtime_error("failed to begin recording command buffer!");
    }

    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = renderPass;
    renderPassInfo.framebuffer = swapChainFramebuffers[imageIndex];
    renderPassInfo.renderArea.offset = {0, 0};
    renderPassInfo.renderArea.extent = swapChainExtent;

    std::array<VkClearValue, 2> clearValues{};
    clearValues[0].color = {{0.0f, 0.0f, 0.0f, 1.0f}};
    clearValues[1].depthStencil = {1.0f, 0};
    renderPassInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
    renderPassInfo.pClearValues = clearValues.data();

        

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
    

    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout, 0, 1, &descriptorSets[currentFrame], 0, nullptr);

    VkDeviceSize offsets[] = {0};
    PushConstants pushConstants{};

    // Textured cubes
    VkBuffer cubeVertexBuffers[] = {vertexBuffer};
    vkCmdBindVertexBuffers(commandBuffer, 0, 1, cubeVertexBuffers, offsets);
    vkCmdBindIndexBuffer(commandBuffer, indexBuffer, 0, VK_INDEX_TYPE_UINT16);

    const float cubeRadius = glm::length(glm::vec3(0.5f, 0.5f, 0.5f));
    for (const glm::mat4& model : modelMatrices) {
        glm::vec3 center = glm::vec3(model[3]);
        float scale = std::max({glm::length(glm::vec3(model[0])),
                                glm::length(glm::vec3(model[1])),
                                glm::length(glm::vec3(model[2]))});
        if (!isSphereVisible(center, cubeRadius * scale)) {
            continue;
        }
        pushConstants.model = model;
        pushConstants.params = glm::vec4(1.0f, 0.0f, 0.0f, 0.0f); // useTexture = 1
        vkCmdPushConstants(commandBuffer, pipelineLayout,
            VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
            0, sizeof(pushConstants), &pushConstants);
        vkCmdDrawIndexed(commandBuffer, static_cast<uint32_t>(indices.size()), 1, 0, 0, 0);
    }

    // Loaded OBJ models (vertex colors + lighting, no texture)
    for (const Model& model : models) {
        if (model.indexCount == 0) {
            continue;
        }
        if (!isSphereVisible(model.boundsCenter, model.boundsRadius)) {
            continue;
        }

        VkBuffer modelVertexBuffers[] = {model.vertexBuffer};
        vkCmdBindVertexBuffers(commandBuffer, 0, 1, modelVertexBuffers, offsets);
        vkCmdBindIndexBuffer(commandBuffer, model.indexBuffer, 0, VK_INDEX_TYPE_UINT32);

        pushConstants.model = model.transform;
        pushConstants.params = glm::vec4(0.0f, 0.0f, 0.0f, 0.0f); // useTexture = 0
        vkCmdPushConstants(commandBuffer, pipelineLayout,
            VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
            0, sizeof(pushConstants), &pushConstants);
        vkCmdDrawIndexed(commandBuffer, model.indexCount, 1, 0, 0, 0);
    }

    vkCmdEndRenderPass(commandBuffer);

    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        throw std::runtime_error("failed to record command buffer!");
    }
}

void Start::copyToBufferVMA(VmaAllocation allocation, const void* data, size_t size) {
    void* mappedData;
    vmaMapMemory(allocator, allocation, &mappedData);
    memcpy(mappedData, data, size);
    vmaFlushAllocation(allocator, allocation, 0, size); // <-- добавь
    vmaUnmapMemory(allocator, allocation);
}

void Start::createBufferVMA(VkDeviceSize size, VkBufferUsageFlags usage, 
                    VmaMemoryUsage memoryUsage, VkBuffer& buffer, 
                    VmaAllocation& allocation) 
{
    VkBufferCreateInfo bufferInfo = {};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = size;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VmaAllocationCreateInfo allocInfo = {};
    allocInfo.usage = memoryUsage;

    if (vmaCreateBuffer(allocator, &bufferInfo, &allocInfo, &buffer, &allocation, nullptr) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create buffer with VMA!");
    }
}

void Start::createImage(uint32_t width, uint32_t height, VkFormat format, VkImageTiling tiling, VkImageUsageFlags usage, VmaMemoryUsage memoryUsage, VkImage &image, VmaAllocation &imageMemory)
{
    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent.width = width;
    imageInfo.extent.height = height;
    imageInfo.extent.depth = 1;
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.format = format;
    imageInfo.tiling = tiling;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage = usage;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VmaAllocationCreateInfo allocInfo{};
    allocInfo.usage = memoryUsage;

    if (vmaCreateImage(allocator, &imageInfo, &allocInfo, &image, &imageMemory, nullptr) != VK_SUCCESS) {
        throw std::runtime_error("failed to create image with VMA!");
    }
}

VkCommandBuffer Start::beginSingleTimeCommands()
{
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = commandPool;
    allocInfo.commandBufferCount = 1;

    VkCommandBuffer commandBuffer;
    if (vkAllocateCommandBuffers(device, &allocInfo, &commandBuffer) != VK_SUCCESS) {
        throw std::runtime_error("failed to allocate single-time command buffer!");
    }

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(commandBuffer, &beginInfo);

    return commandBuffer;
}

void Start::endSingleTimeCommands(VkCommandBuffer commandBuffer)
{
    vkEndCommandBuffer(commandBuffer);

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;

    if (vkQueueSubmit(graphicsQueue, 1, &submitInfo, VK_NULL_HANDLE) != VK_SUCCESS) {
        throw std::runtime_error("failed to submit single-time command buffer!");
    }
    vkQueueWaitIdle(graphicsQueue);
    vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
}

void Start::transitionImageLayout(VkImage image, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout)
{
    (void)format;

    VkCommandBuffer commandBuffer = beginSingleTimeCommands();

    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = oldLayout;
    barrier.newLayout = newLayout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = 1;

    VkPipelineStageFlags sourceStage;
    VkPipelineStageFlags destinationStage;

    if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        sourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    } else {
        throw std::invalid_argument("unsupported image layout transition!");
    }

    vkCmdPipelineBarrier(commandBuffer, sourceStage, destinationStage, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    endSingleTimeCommands(commandBuffer);
}

void Start::copyBufferToImage(VkBuffer buffer, VkImage image, uint32_t width, uint32_t height)
{
    VkCommandBuffer commandBuffer = beginSingleTimeCommands();

    VkBufferImageCopy region{};
    region.bufferOffset = 0;
    region.bufferRowLength = 0;
    region.bufferImageHeight = 0;
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.mipLevel = 0;
    region.imageSubresource.baseArrayLayer = 0;
    region.imageSubresource.layerCount = 1;
    region.imageOffset = {0, 0, 0};
    region.imageExtent = {width, height, 1};

    vkCmdCopyBufferToImage(commandBuffer, buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

    endSingleTimeCommands(commandBuffer);
}

VkImageView Start::createImageView(VkImage image, VkFormat format, VkImageAspectFlags aspectFlags)
{
    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = format;
    viewInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
    viewInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
    viewInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
    viewInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
    viewInfo.subresourceRange.aspectMask = aspectFlags;
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 1;

    VkImageView imageView;
    if (vkCreateImageView(device, &viewInfo, nullptr, &imageView) != VK_SUCCESS) {
        throw std::runtime_error("failed to create image view!");
    }

    return imageView;
}

VkFormat Start::findDepthFormat()
{
    const std::vector<VkFormat> candidates = {
        VK_FORMAT_D32_SFLOAT,
        VK_FORMAT_D32_SFLOAT_S8_UINT,
        VK_FORMAT_D24_UNORM_S8_UINT
    };

    for (VkFormat format : candidates) {
        VkFormatProperties props;
        vkGetPhysicalDeviceFormatProperties(physicadevise, format, &props);
        if ((props.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) ==
            VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
            return format;
        }
    }

    throw std::runtime_error("failed to find supported depth format!");
}

void Start::createDepthResources()
{
    VkFormat depthFormat = findDepthFormat();
    createImage(swapChainExtent.width, swapChainExtent.height, depthFormat,
                VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                VMA_MEMORY_USAGE_GPU_ONLY, depthImage, depthImageMemory);
    depthImageView = createImageView(depthImage, depthFormat, VK_IMAGE_ASPECT_DEPTH_BIT);
}

void Start::copyBuffer(VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size)
{
    
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = commandPool;
    allocInfo.commandBufferCount = 1;

    VkCommandBuffer commandBufferas;
    vkAllocateCommandBuffers(device, &allocInfo, &commandBufferas);


    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    vkBeginCommandBuffer(commandBufferas, &beginInfo);

    VkBufferCopy copyRegion{};
    //copyRegion.srcOffset = 0; // Optional
    //copyRegion.dstOffset = 0; // Optional
    copyRegion.size = size;
    vkCmdCopyBuffer(commandBufferas, srcBuffer, dstBuffer, 1, &copyRegion);
    

    vkEndCommandBuffer(commandBufferas);

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBufferas;

    if (graphicsQueue == VK_NULL_HANDLE) {
        throw std::runtime_error("Graphics queue not initialized!");
    }


    VkResult result = vkQueueSubmit(graphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
    
    vkQueueWaitIdle(graphicsQueue);
    
    vkFreeCommandBuffers(device, commandPool, 1, &commandBufferas);
}

void Start::createIndexBuffer()
{
    VkDeviceSize bufferSize = sizeof(indices[0]) * indices.size();

    VkBuffer stagingBuffer;
    VmaAllocation stagingAllocation;

    createBufferVMA(bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VMA_MEMORY_USAGE_CPU_ONLY, stagingBuffer, stagingAllocation);

    copyToBufferVMA(stagingAllocation, indices.data(), bufferSize);

    createBufferVMA(bufferSize,
        VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
        VMA_MEMORY_USAGE_GPU_ONLY, indexBuffer, indexBufferAllocation);

    
    copyBuffer(stagingBuffer, indexBuffer, bufferSize);

    
    vmaDestroyBuffer(allocator, stagingBuffer, stagingAllocation);

    
}

void Start::createModelBuffers(const std::string& name, const glm::mat4& transform)
{
    std::string path = "model/" + name;
    MeshData model = loadOBJ(path, 2.0f);

    Model gpuModel{};
    gpuModel.indexCount = static_cast<uint32_t>(model.indices.size());
    gpuModel.transform = transform;

    // Local bounding sphere for frustum culling
    glm::vec3 localMin(FLT_MAX), localMax(-FLT_MAX);
    for (const Vertex& v : model.vertices) {
        localMin = glm::min(localMin, v.pos);
        localMax = glm::max(localMax, v.pos);
    }
    glm::vec3 localCenter = (localMin + localMax) * 0.5f;
    float localRadius = 0.0f;
    for (const Vertex& v : model.vertices) {
        localRadius = std::max(localRadius, glm::length(v.pos - localCenter));
    }
    gpuModel.boundsCenter = glm::vec3(transform * glm::vec4(localCenter, 1.0f));
    float maxScale = std::max({glm::length(glm::vec3(transform[0])),
                               glm::length(glm::vec3(transform[1])),
                               glm::length(glm::vec3(transform[2]))});
    gpuModel.boundsRadius = localRadius * maxScale;

    VkDeviceSize vertexSize = sizeof(Vertex) * model.vertices.size();
    VkDeviceSize indexSize = sizeof(uint32_t) * model.indices.size();

    VkBuffer stagingBuffer;
    VmaAllocation stagingAllocation;

    // Vertex buffer
    createBufferVMA(vertexSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VMA_MEMORY_USAGE_CPU_ONLY, stagingBuffer, stagingAllocation);
    copyToBufferVMA(stagingAllocation, model.vertices.data(), static_cast<size_t>(vertexSize));

    createBufferVMA(vertexSize,
        VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
        VMA_MEMORY_USAGE_GPU_ONLY, gpuModel.vertexBuffer, gpuModel.vertexAllocation);

    copyBuffer(stagingBuffer, gpuModel.vertexBuffer, vertexSize);
    vmaDestroyBuffer(allocator, stagingBuffer, stagingAllocation);

    // Index buffer
    createBufferVMA(indexSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VMA_MEMORY_USAGE_CPU_ONLY, stagingBuffer, stagingAllocation);
    copyToBufferVMA(stagingAllocation, model.indices.data(), static_cast<size_t>(indexSize));

    createBufferVMA(indexSize,
        VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
        VMA_MEMORY_USAGE_GPU_ONLY, gpuModel.indexBuffer, gpuModel.indexAllocation);

    copyBuffer(stagingBuffer, gpuModel.indexBuffer, indexSize);
    vmaDestroyBuffer(allocator, stagingBuffer, stagingAllocation);

    models.push_back(gpuModel);

    std::cout << "Loaded model " << path << ": "
              << model.vertices.size() << " vertices, "
              << model.indices.size() / 3 << " triangles" << std::endl;
}

void Start::createUniformBuffers()
{
    VkDeviceSize bufferSize = sizeof(UniformBufferObject);

    uniformBuffers.resize(max_potok);
    uniformBuffersMemory.resize(max_potok);
    uniformBuffersMapped.resize(max_potok);

    for (size_t i = 0; i < max_potok; i++) {
        
        createBufferVMA(bufferSize, 
                        VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, 
                        VMA_MEMORY_USAGE_CPU_TO_GPU, 
                        uniformBuffers[i], 
                        uniformBuffersMemory[i]);
        
        void* mappedData;
        vmaMapMemory(allocator, uniformBuffersMemory[i], &mappedData);
        uniformBuffersMapped[i] = mappedData;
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







static void framebufferResizeCallback(GLFWwindow* window, int w, int h){
    glfwGetWindowUserPointer(window);
    auto app = reinterpret_cast<Start*>(glfwGetWindowUserPointer(window));
    app->framebufferResized = true;

}

void Start::initWindow() {
    if (!glfwInit()) {
        std::cerr <<"Failed to initialize GLFW!";
    }
    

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
    glfwSetWindowUserPointer(window,this);
    glfwSetFramebufferSizeCallback(window,framebufferResizeCallback);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
}



void Start::initVulkan() {
    createInstance();
    std::cout << std::endl << "createInstance" << std::endl;
	createSurface();
    std::cout << std::endl << "createSurface" << std::endl;
	pickPhysicalDevice();
    std::cout << std::endl << "pickPhysicalDevice" << std::endl;
	createLogicalDevice();
    std::cout << std::endl << "createLogicalDevice" << std::endl;
    
	createSwapChain();
    initAllocator();
    std::cout << std::endl << "createSwapChain" << std::endl;
	createImageViews();
    std::cout << std::endl << "createImageViews" << std::endl;
	createRenderPass();
    std::cout << std::endl << "createRenderPass" << std::endl;
    createDescriptorSetLayout();
    std::cout << std::endl << "createDescriptorSetLayout" << std::endl;
	createGraphicsPipeline();
    std::cout << std::endl << "createGraphicsPipeline" << std::endl;
    createCommandPool();
    std::cout << std::endl << "createCommandPool" << std::endl;
    createTextureImage();
    std::cout << std::endl << "createTextureImage" << std::endl;
    createTextureImageView();
    std::cout << std::endl << "createTextureImageView" << std::endl;
    createTextureSampler();
    std::cout << std::endl << "createTextureSampler" << std::endl;
    createDepthResources();
    std::cout << std::endl << "createDepthResources" << std::endl;
	createFramebuffers();
    std::cout << std::endl << "createFramebuffers" << std::endl;
    createVertexBuffer();
    std::cout << std::endl << "createVertexBuffer" << std::endl;
    createIndexBuffer();
    std::cout << std::endl << "createIndexBuffer" << std::endl;
    // OBJ models are Y-up, our scene is Z-up
    glm::mat4 objUpToZUp = glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
    createModelBuffers("Handstand.obj",
        glm::translate(glm::mat4(1.0f), glm::vec3(-1.2f, 1.0f, 0.0f)) * objUpToZUp);
    createModelBuffers("Apollo_Kitedout.obj",
        glm::translate(glm::mat4(1.0f), glm::vec3(1.2f, 1.0f, 0.0f)) * objUpToZUp);
    std::cout << std::endl << "createModelBuffers" << std::endl;
    createUniformBuffers();
    std::cout << std::endl << "createUniformBuffers" << std::endl;
    createDescriptorPool();
    std::cout << std::endl << "createDescriptorPool" << std::endl;
    createDescriptorSets();
    std::cout << std::endl << "createDescriptorSets" << std::endl;
	createCommandBuffers();
    std::cout << std::endl << "createCommandBuffers" << std::endl;
	createSyncObjects();
    std::cout << std::endl << "createSyncObjects" << std::endl;
}



void Start::mainLoop() {
    uint32_t curent_frame =0;
    const int targetFPS = 60;
    const auto frameDuration = std::chrono::milliseconds(1000 / targetFPS);
    float lastFrameTime = static_cast<float>(glfwGetTime());
    while (!glfwWindowShouldClose(window)) {
        auto frameStart = std::chrono::high_resolution_clock::now();

        float currentFrameTime = static_cast<float>(glfwGetTime());
        float deltaTime = currentFrameTime - lastFrameTime;
        lastFrameTime = currentFrameTime;
        if (deltaTime > 0.1f) deltaTime = 0.1f;
        
        glfwPollEvents();
        processInput(deltaTime);

        int width = 0, height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width == 0 || height == 0) {
            glfwWaitEvents();
            continue;  // ❗ пропустить кадр
        }

        
        std::cout << "draws_screeen(curent_frame);"<<std::endl;
        draws_screeen(curent_frame);
        

        curent_frame = (curent_frame+1)% max_potok;

        auto frameEnd = std::chrono::high_resolution_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(frameEnd - frameStart);

        if (elapsed < frameDuration) {
            std::this_thread::sleep_for(frameDuration - elapsed);
        }
    }
    vkDeviceWaitIdle(device);
}

void Start::updateCameraVectors()
{
    float yaw = glm::radians(cameraYaw);
    float pitch = glm::radians(cameraPitch);
    cameraFront = glm::normalize(glm::vec3(
        std::cos(pitch) * std::cos(yaw),
        std::cos(pitch) * std::sin(yaw),
        std::sin(pitch)));
}

void Start::processInput(float deltaTime)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
    }

    const float speed = 3.0f * deltaTime;

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) {
        cameraPos += cameraFront * speed;
    }
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) {
        cameraPos -= cameraFront * speed;
    }

    glm::vec3 flatFront(cameraFront.x, cameraFront.y, 0.0f);
    if (glm::length(flatFront) > 0.0001f) {
        flatFront = glm::normalize(flatFront);
    } else {
        flatFront = glm::vec3(0.0f, 1.0f, 0.0f);
    }
    glm::vec3 right = glm::normalize(glm::cross(flatFront, glm::vec3(0.0f, 0.0f, 1.0f)));

    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) {
        cameraPos += right * speed;
    }
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) {
        cameraPos -= right * speed;
    }
    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) {
        cameraPos.z += speed;
    }
    if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) {
        cameraPos.z -= speed;
    }
}

void Start::mouseCallback(GLFWwindow* window, double xpos, double ypos)
{
    Start* app = static_cast<Start*>(glfwGetWindowUserPointer(window));
    if (!app) {
        return;
    }

    if (app->firstMouse) {
        app->lastMouseX = xpos;
        app->lastMouseY = ypos;
        app->firstMouse = false;
    }

    float xoffset = static_cast<float>(xpos - app->lastMouseX);
    float yoffset = static_cast<float>(app->lastMouseY - ypos); // screen Y goes down
    app->lastMouseX = xpos;
    app->lastMouseY = ypos;

    const float sensitivity = 0.1f;
    app->cameraYaw -= xoffset * sensitivity;
    app->cameraPitch += yoffset * sensitivity;
    app->cameraPitch = glm::clamp(app->cameraPitch, -89.0f, 89.0f);
    app->updateCameraVectors();
}

void Start::draws_screeen(uint32_t curent_frame)
{
    std::cout << "=== Frame " << curent_frame << " ===" << std::endl;

    

    if (framebufferResized) {
        framebufferResized = false;
        recreasteSwapChain();
        std::cout << "!VK_SUCCESS"<<std::endl; 
        return;
    }
    VkResult fenceStatus = vkGetFenceStatus(device, inFlightFence[curent_frame]);
    if (fenceStatus == VK_NOT_READY) {
        vkWaitForFences(device, 1, &inFlightFence[curent_frame], VK_TRUE, UINT64_MAX);
    }
    
    vkResetFences(device, 1 ,&inFlightFence[curent_frame]);

    uint32_t miageIngex;
    VkResult res = vkAcquireNextImageKHR(device,SwapChain,UINT64_MAX, imageAvailableSemaphore[curent_frame] ,VK_NULL_HANDLE,&miageIngex);

    if(res == VK_ERROR_OUT_OF_DATE_KHR){
        recreasteSwapChain();
        std::cout << "!VK_SUCCESS"<<std::endl; 
        return;
    }else if (res != VK_SUCCESS && res != VK_SUBOPTIMAL_KHR) {
        return; 
    }
    

    updateUniformBuffer(curent_frame);

    
    std::cout << "vkResetFences"<<std::endl;   

    vkResetCommandBuffer(commandBuffers[curent_frame],0);
    recordCommandBuffer(commandBuffers[curent_frame],miageIngex,curent_frame);
    std::cout << "recordCommandBuffer"<<std::endl;   
    VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};

    VkSemaphore waitSemaphores[] = {imageAvailableSemaphore[curent_frame]};
    VkSemaphore signalSemaphores[] = {renderFinishedSemaphore[curent_frame]};
    VkSwapchainKHR sawpChains[] = {SwapChain};

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.waitSemaphoreCount   = 1;                      
    submitInfo.pWaitSemaphores      = waitSemaphores;
    submitInfo.pWaitDstStageMask    = waitStages;

    submitInfo.commandBufferCount   = 1;
    submitInfo.pCommandBuffers      = &commandBuffers[curent_frame];

    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores    = signalSemaphores;


        


    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = sawpChains;
    presentInfo.pImageIndices = &miageIngex;


        
    
    VkResult sres = vkQueueSubmit(graphicsQueue,1,&submitInfo,inFlightFence[curent_frame]);
    if (sres != VK_SUCCESS) {
        std::cerr << "vkQueueSubmit failed: " << sres << std::endl;
    }
    std::cout << "vkQueueSubmit"<<std::endl;

    if (device == VK_NULL_HANDLE) {
        throw std::runtime_error("Device is null!");
    }
    if (graphicsQueue == VK_NULL_HANDLE) {
        throw std::runtime_error("Graphics queue is null!");
    }
    if (presentQueue == VK_NULL_HANDLE) {
        throw std::runtime_error("Present queue is null!");
    }
    
    res = vkQueuePresentKHR(presentQueue, &presentInfo); 
    
    
    
       
    
    if (res == VK_ERROR_OUT_OF_DATE_KHR || res == VK_SUBOPTIMAL_KHR || framebufferResized) {
        framebufferResized = false;
        std::cout << "!VK_SUCCESS"<<std::endl; 
        recreasteSwapChain();
        return;
        
    }
    std::cout << "vkQueuePresentKHR"<<std::endl;
    //vkResetFences(device, 1, &inFlightFence[curent_frame]);

    
}

void Start::cleanup() {
    std::cout << "delete";
    vkDeviceWaitIdle(device);
    cleanUpSwapChain();

    
    vkDestroySampler(device, textureSampler, nullptr);
    vkDestroyImageView(device, textureImageView, nullptr);
    vmaDestroyImage(allocator, textureImage, textureImageMemory);


    

    vkDestroyPipeline(device, graphicsPipeline, nullptr);

    vkDestroyPipelineLayout(device, pipelineLayout, nullptr);

    vkDestroyRenderPass(device, renderPass, nullptr);

    for (size_t i = 0; i < max_potok; i++) {
    if (uniformBuffersMapped[i]) {
        vmaUnmapMemory(allocator, uniformBuffersMemory[i]);
        uniformBuffersMapped[i] = nullptr;
        }
        vmaDestroyBuffer(allocator, uniformBuffers[i], uniformBuffersMemory[i]);
    }
    uniformBuffers.clear();
    uniformBuffersMemory.clear();
    uniformBuffersMapped.clear();

    vkDestroyDescriptorPool(device, descriptorPool, nullptr);

    vkDestroyDescriptorSetLayout(device, descriptorSetLayout, nullptr);
    

    if(indexBuffer != VK_NULL_HANDLE) {
        vmaDestroyBuffer(allocator, indexBuffer, indexBufferAllocation);
        indexBuffer = VK_NULL_HANDLE;
        indexBufferAllocation = VK_NULL_HANDLE;
    }
    

    if(vertexBuffer != VK_NULL_HANDLE) {
        vmaDestroyBuffer(allocator, vertexBuffer, vertexBufferAllocation);
        vertexBuffer = VK_NULL_HANDLE;
        vertexBufferAllocation = VK_NULL_HANDLE;
    }

    for (Model& model : models) {
        if (model.indexBuffer != VK_NULL_HANDLE) {
            vmaDestroyBuffer(allocator, model.indexBuffer, model.indexAllocation);
            model.indexBuffer = VK_NULL_HANDLE;
            model.indexAllocation = VK_NULL_HANDLE;
        }
        if (model.vertexBuffer != VK_NULL_HANDLE) {
            vmaDestroyBuffer(allocator, model.vertexBuffer, model.vertexAllocation);
            model.vertexBuffer = VK_NULL_HANDLE;
            model.vertexAllocation = VK_NULL_HANDLE;
        }
    }
    models.clear();

    
    

    if(allocator != VK_NULL_HANDLE) {
        vmaDestroyAllocator(allocator);
        allocator = VK_NULL_HANDLE;
    }

    for (size_t i = 0; i < max_potok ; i++) {
        vkDestroySemaphore(device, renderFinishedSemaphore[i], nullptr);
        vkDestroySemaphore(device, imageAvailableSemaphore[i], nullptr);
        vkDestroyFence(device, inFlightFence[i], nullptr);
    }
    
    vkDestroyCommandPool(device, commandPool, nullptr);

    vkDestroyDevice(device, nullptr);

    vkDestroySurfaceKHR(instance, surface, nullptr);

    vkDestroyInstance(instance, nullptr);

    glfwDestroyWindow(window);

    glfwTerminate();
    

    
    

    std::cout << "delete all";
}
const std::vector<const char*> validationLayers = {
    "VK_LAYER_KHRONOS_validation"
};
void Start::createInstance()
{
    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "Hello Triangle";
    appInfo.applicationVersion = VK_MAKE_VERSION(0, 0, 1);
    appInfo.pEngineName = nullptr ; // "No Engine"
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.apiVersion = VK_API_VERSION_1_3;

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
    if (result != VK_SUCCESS) {
        std::cerr << "failed to create instance!";
    }
}



void Start::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkBuffer &buffer, VkDeviceMemory &bufferMemory)
{
    //старый метод
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = size;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateBuffer(device, &bufferInfo, nullptr, &buffer) != VK_SUCCESS) {
        throw std::runtime_error("failed to create buffer!");
    }

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(device, buffer, &memRequirements);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = findMemoryType(physicadevise,memRequirements.memoryTypeBits, properties);

    if (vkAllocateMemory(device, &allocInfo, nullptr, &bufferMemory) != VK_SUCCESS) {
        throw std::runtime_error("failed to allocate buffer memory!");
    }

    vkBindBufferMemory(device, buffer, bufferMemory, 0);
}

void Start::cleanUpSwapChain()
{
    

    for (auto framebuffer : swapChainFramebuffers) {
        vkDestroyFramebuffer(device, framebuffer, nullptr);
    }

    for (auto imageView : swapChainImagesViews) {
        vkDestroyImageView(device, imageView, nullptr);
        
    }

    if (depthImageView != VK_NULL_HANDLE) {
        vkDestroyImageView(device, depthImageView, nullptr);
        depthImageView = VK_NULL_HANDLE;
    }
    if (depthImage != VK_NULL_HANDLE) {
        vmaDestroyImage(allocator, depthImage, depthImageMemory);
        depthImage = VK_NULL_HANDLE;
        depthImageMemory = VK_NULL_HANDLE;
    }
    
    vkDestroySwapchainKHR(device,SwapChain,nullptr);
}
void Start::recreasteSwapChain(){

    int width = 0, height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    while (width == 0 || height == 0) {
        glfwGetFramebufferSize(window, &width, &height);
        glfwWaitEvents();
    }

    vkDeviceWaitIdle(device);
    
    cleanUpSwapChain();
    createSwapChain();
    createImageViews();
    createRenderPass(); // Нужно пересоздать, так как может зависеть от формата swap chain
    createGraphicsPipeline();
    createDepthResources();
    createFramebuffers();
    createCommandBuffers();


}



void Start::createVertexBuffer()
{
    VkDeviceSize bufferSize = sizeof(vertices[0]) * vertices.size();
    
    VkBuffer stagingBuffer;
    VmaAllocation  stagingAllocation;
    //createBuffer(bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, stagingBuffer, stagingBufferMemory);
    
    createBufferVMA(bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 
                   VMA_MEMORY_USAGE_CPU_ONLY, stagingBuffer, stagingAllocation);

    copyToBufferVMA(stagingAllocation, vertices.data(), bufferSize);

    createBufferVMA(bufferSize, 
                   VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                   VMA_MEMORY_USAGE_GPU_ONLY, vertexBuffer, vertexBufferAllocation);
    
    copyBuffer(stagingBuffer, vertexBuffer, bufferSize);

    vmaDestroyBuffer(allocator, stagingBuffer, stagingAllocation);
    
}

void Start::createSurface()
{
    glfwCreateWindowSurface(instance, window, nullptr , &surface);
}

void Start::createLogicalDevice()
{
    std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
		std::set<uint32_t> uniqueQueueFamilies = {
			graphicsQueueFamilyIndex,
			presentQueueFamilyIndex
		};
		float queuePriority = 1.0f;

		for (const uint32_t queueFamily : uniqueQueueFamilies)
		{
			VkDeviceQueueCreateInfo queueCreateInfo = {};
			queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
			queueCreateInfo.queueCount = 1;
			queueCreateInfo.queueFamilyIndex = queueFamily;
			queueCreateInfo.pQueuePriorities = &queuePriority;
			queueCreateInfos.push_back(queueCreateInfo);
		}


		VkPhysicalDeviceFeatures deviceFeautres = {};
		VkDeviceCreateInfo deviceCreateInfo = {};
		deviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;

		const std::vector<const char*> deviceExtensions = {
			VK_KHR_SWAPCHAIN_EXTENSION_NAME
		};

		deviceCreateInfo.enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size());
		deviceCreateInfo.ppEnabledExtensionNames = deviceExtensions.data();
		deviceCreateInfo.pEnabledFeatures = &deviceFeautres;

		deviceCreateInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size());
		deviceCreateInfo.pQueueCreateInfos = queueCreateInfos.data();

		vkCreateDevice(physicadevise, &deviceCreateInfo, nullptr, &device);
        
		vkGetDeviceQueue(device, graphicsQueueFamilyIndex, 0, &graphicsQueue);
		vkGetDeviceQueue(device, presentQueueFamilyIndex, 0, &presentQueue);
        if (graphicsQueue == VK_NULL_HANDLE || presentQueue == VK_NULL_HANDLE) {
            throw std::runtime_error("Failed to get device queues!");
        }
}

void Start::pickPhysicalDevice()
{
    uint32_t deviceCount = 0;
	vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
	std::vector<VkPhysicalDevice> devices(deviceCount);
	vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());

	physicadevise = devices.data()[1];





	uint32_t queueFamilyCount = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(physicadevise, &queueFamilyCount, nullptr);

	std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
	vkGetPhysicalDeviceQueueFamilyProperties(physicadevise, &queueFamilyCount, queueFamilies.data());

	graphicsQueueFamilyIndex = 0;
	presentQueueFamilyIndex = 0;



	for (size_t i = 0; i < queueFamilies.size(); i++)
	{
		VkQueueFamilyProperties queueFamily = queueFamilies[i];

		VkBool32 presentSupport = false;
		vkGetPhysicalDeviceSurfaceSupportKHR(physicadevise, i, surface, &presentSupport);

		if (presentSupport) {
			presentQueueFamilyIndex = i;
            std:: cout << "presentQueueFamilyIndex" << i;
		}

		if (queueFamily.queueFlags & VK_QUEUE_GRAPHICS_BIT) {
			graphicsQueueFamilyIndex = i;
            std:: cout << "graphicsQueueFamilyIndex" << i;
			break;
		}

	}

}

void Start::createSwapChain()
{

    uint32_t formatCounter;
    vkGetPhysicalDeviceSurfaceFormatsKHR(physicadevise,surface,&formatCounter,nullptr);
    swapChainFormats.resize(formatCounter);
    vkGetPhysicalDeviceSurfaceFormatsKHR(physicadevise,surface,&formatCounter,swapChainFormats.data());
    
    uint32_t ppresentModeCount;
    vkGetPhysicalDeviceSurfacePresentModesKHR(physicadevise,surface,&ppresentModeCount,nullptr);
    std::vector<VkPresentModeKHR> presentModes(ppresentModeCount);
    vkGetPhysicalDeviceSurfacePresentModesKHR(physicadevise,surface,&ppresentModeCount,presentModes.data());

    VkSurfaceCapabilitiesKHR psurfaceCapabilities;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicadevise,surface,&psurfaceCapabilities);

    VkExtent2D extend = psurfaceCapabilities.currentExtent;
    if (extend.width == UINT32_MAX || extend.height == UINT32_MAX) {
        int fbWidth = 0, fbHeight = 0;
        glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
        extend.width = std::clamp<uint32_t>(static_cast<uint32_t>(fbWidth),
            psurfaceCapabilities.minImageExtent.width, psurfaceCapabilities.maxImageExtent.width);
        extend.height = std::clamp<uint32_t>(static_cast<uint32_t>(fbHeight),
            psurfaceCapabilities.minImageExtent.height, psurfaceCapabilities.maxImageExtent.height);
    }

    uint32_t imageCount = psurfaceCapabilities.minImageCount + 1;
    if (psurfaceCapabilities.maxImageCount > 0 && imageCount > psurfaceCapabilities.maxImageCount) {
        imageCount = psurfaceCapabilities.maxImageCount;
    }

    VkSurfaceFormatKHR Sformat = swapChainFormats.data()[0];
    for(VkSurfaceFormatKHR j :swapChainFormats ){
        if (j.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR && j.format == VK_FORMAT_B8G8R8A8_SRGB){
            Sformat = j;
            break;
        }
    }
    
    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
    for(VkPresentModeKHR j :presentModes ){
        if (j == VK_PRESENT_MODE_MAILBOX_KHR){
            presentMode = VK_PRESENT_MODE_MAILBOX_KHR;
            break;
        }
    }

    
    VkSwapchainCreateInfoKHR SwapChainCreateInfo{};

    SwapChainCreateInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    SwapChainCreateInfo.surface = surface;
    SwapChainCreateInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    SwapChainCreateInfo.clipped = VK_TRUE;
    SwapChainCreateInfo.oldSwapchain = VK_NULL_HANDLE;
    SwapChainCreateInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    SwapChainCreateInfo.imageArrayLayers = 1;

    

    uint32_t queueFamilyIndex[] = { graphicsQueueFamilyIndex, presentQueueFamilyIndex };
    std::cout << "graphicsQueueFamilyIndex " << graphicsQueueFamilyIndex << "presentQueueFamilyIndex" << presentQueueFamilyIndex;

    if (graphicsQueueFamilyIndex != presentQueueFamilyIndex){
        SwapChainCreateInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT ;
        SwapChainCreateInfo.queueFamilyIndexCount = 2;
        SwapChainCreateInfo.pQueueFamilyIndices = queueFamilyIndex;

    } else{
        SwapChainCreateInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE ;
        //SwapChainCreateInfo.queueFamilyIndexCount = queueFamilyIndex.size();
        //SwapChainCreateInfo.pQueueFamilyIndices = queueFamilyIndex.data();
    }
    
    SwapChainCreateInfo.presentMode = presentMode;
    SwapChainCreateInfo.imageExtent = extend;
    SwapChainCreateInfo.minImageCount = imageCount;
    SwapChainCreateInfo.preTransform = psurfaceCapabilities.currentTransform;
    SwapChainCreateInfo.imageFormat = Sformat.format;
    SwapChainCreateInfo.imageColorSpace = Sformat.colorSpace;

    
    

    VkResult swapChainResult = vkCreateSwapchainKHR(device, &SwapChainCreateInfo, nullptr, &SwapChain);
    if (swapChainResult != VK_SUCCESS) {
        throw std::runtime_error("failed to create swap chain! VkResult = " + std::to_string(swapChainResult));
    }


    
    
    vkGetSwapchainImagesKHR(device,SwapChain,&SwapChainImageC,nullptr);
    SwapChainImages.resize(SwapChainImageC);
    vkGetSwapchainImagesKHR(device,SwapChain,&SwapChainImageC,SwapChainImages.data());

    swapChainImageFormat = Sformat.format ;
    swapChainExtent = extend;
    
}

void Start::createRenderPass()
{
    VkAttachmentDescription collorAttachmentDescription {};
    collorAttachmentDescription.format = swapChainImageFormat;
    collorAttachmentDescription.samples = VK_SAMPLE_COUNT_1_BIT;
    collorAttachmentDescription.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    collorAttachmentDescription.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    collorAttachmentDescription.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    collorAttachmentDescription.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    collorAttachmentDescription.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    collorAttachmentDescription.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentDescription depthAttachmentDescription{};
    depthAttachmentDescription.format = findDepthFormat();
    depthAttachmentDescription.samples = VK_SAMPLE_COUNT_1_BIT;
    depthAttachmentDescription.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depthAttachmentDescription.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachmentDescription.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    depthAttachmentDescription.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachmentDescription.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depthAttachmentDescription.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentDescription attachments[] = {
        collorAttachmentDescription,
        depthAttachmentDescription
    };

    VkAttachmentReference collorAttachmentReference{};
    collorAttachmentReference.attachment= 0 ;
    collorAttachmentReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkAttachmentReference depthAttachmentReference{};
    depthAttachmentReference.attachment = 1;
    depthAttachmentReference.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpassDescription{};
    subpassDescription.colorAttachmentCount = 1;
    subpassDescription.pColorAttachments = &collorAttachmentReference;
    subpassDescription.pDepthStencilAttachment = &depthAttachmentReference;
    subpassDescription.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;


    VkSubpassDependency dependency {};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.srcAccessMask = 0;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    




    VkRenderPassCreateInfo renderPassCreateInfo = {};
    renderPassCreateInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassCreateInfo.attachmentCount = 2;
    renderPassCreateInfo.pAttachments = attachments;
    renderPassCreateInfo.subpassCount = 1;
    renderPassCreateInfo.pSubpasses= &subpassDescription ;
    renderPassCreateInfo.dependencyCount = 1;
    renderPassCreateInfo.pDependencies = &dependency;

    if (vkCreateRenderPass(device,&renderPassCreateInfo,nullptr,&renderPass) != VK_SUCCESS) {
        throw std::runtime_error("failed to create render pass!");
    }
}

void Start::createImageViews()
{
    swapChainImagesViews.resize(SwapChainImages.size());
    int run_vk_imaages = 0;
    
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
        imageViewCreateInfo.subresourceRange.baseMipLevel = 0;
        imageViewCreateInfo.subresourceRange.levelCount = 1;
        if (vkCreateImageView(device,&imageViewCreateInfo,nullptr,&swapChainImagesViews[run_vk_imaages]) != VK_SUCCESS){
            throw std::runtime_error("failed to create image views!");
        }else
        {
            std::cout << "successfully to create image views :)"<< std::endl ;
        }
        
        run_vk_imaages++;
    }
}

void Start::createGraphicsPipeline()
{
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
    
    auto bindingDescription = Vertex::getBindingDescription();
    auto attributeDescriptions = Vertex::getAttributeDescriptions();
    
    vertexInputInfo.vertexBindingDescriptionCount = 1;
    vertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size());
    vertexInputInfo.pVertexBindingDescriptions = &bindingDescription;
    vertexInputInfo.pVertexAttributeDescriptions = attributeDescriptions.data();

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
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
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

    VkPipelineDepthStencilStateCreateInfo depthStencil{};
    depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable = VK_TRUE;
    depthStencil.depthWriteEnable = VK_TRUE;
    depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
    depthStencil.depthBoundsTestEnable = VK_FALSE;
    depthStencil.minDepthBounds = 0.0f;
    depthStencil.maxDepthBounds = 1.0f;
    depthStencil.stencilTestEnable = VK_FALSE;

    VkPushConstantRange pushConstantRange{};
    pushConstantRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    pushConstantRange.offset = 0;
    pushConstantRange.size = sizeof(PushConstants);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1; // Optional
    pipelineLayoutInfo.pSetLayouts = &descriptorSetLayout;; // Optional
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushConstantRange;

    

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
    pipelineInfo.pDepthStencilState = &depthStencil;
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
    vkDestroyShaderModule(device, shaderModuleFragment, nullptr);
    vkDestroyShaderModule(device, shaderModuleVertex, nullptr);
}

void Start::createFramebuffers()
{
    swapChainFramebuffers.resize(swapChainImagesViews.size());

    for (size_t i = 0; i < swapChainImagesViews.size(); i++) {
        VkImageView attachments[] = {
            swapChainImagesViews[i],
            depthImageView
        };

        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = renderPass;
        framebufferInfo.attachmentCount = 2;
        framebufferInfo.pAttachments = attachments;
        framebufferInfo.width = swapChainExtent.width;
        framebufferInfo.height = swapChainExtent.height;
        framebufferInfo.layers = 1;

        if (vkCreateFramebuffer(device, &framebufferInfo, nullptr, &swapChainFramebuffers[i]) != VK_SUCCESS) {
            throw std::runtime_error("failed to create framebuffer!");
        }
        
    
    }
}

void Start::createCommandPool()
{
    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = graphicsQueueFamilyIndex;


    if (vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool) != VK_SUCCESS) {
        throw std::runtime_error("failed to create command pool!");
    }
}

void Start::createCommandBuffers()
{
    commandBuffers.resize(max_potok);

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = commandPool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = (uint32_t)commandBuffers.size();

    if (vkAllocateCommandBuffers(device, &allocInfo, commandBuffers.data()) != VK_SUCCESS) {
        throw std::runtime_error("failed to allocate command buffers!");
    }
}

void Start::createSyncObjects()
{
    inFlightFence.resize(max_potok);
    renderFinishedSemaphore.resize(max_potok);
    imageAvailableSemaphore.resize(max_potok);

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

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
    
    vkGetDeviceQueue(device,graphicsQueueFamilyIndex,0,&graphicsQueue);
    vkGetDeviceQueue(device,presentQueueFamilyIndex,0,&presentQueue);
}

void Start::initAllocator()
{
    VmaAllocatorCreateInfo allocatorInfo = {};
    allocatorInfo.physicalDevice = physicadevise;
    allocatorInfo.device = device;
    allocatorInfo.instance = instance; 
    if (vmaCreateAllocator(&allocatorInfo, &allocator) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create VMA allocator!");
    }
}

void Start::createTextureImage()
{
    int texWidth = 0, texHeight = 0, texChannels = 0;
    stbi_uc* pixels = stbi_load("textures/image.png", &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);

    if (!pixels) {
        throw std::runtime_error("failed to load texture image: textures/image.png");
    }

    VkDeviceSize imageSize = static_cast<VkDeviceSize>(texWidth) * texHeight * 4;

    VkBuffer stagingBuffer;
    VmaAllocation stagingBufferMemory;

    createBufferVMA(imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VMA_MEMORY_USAGE_CPU_ONLY,
        stagingBuffer, stagingBufferMemory);

    copyToBufferVMA(stagingBufferMemory, pixels, static_cast<size_t>(imageSize));
    stbi_image_free(pixels);

    createImage(static_cast<uint32_t>(texWidth), static_cast<uint32_t>(texHeight),
        VK_FORMAT_R8G8B8A8_SRGB, VK_IMAGE_TILING_OPTIMAL,
        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
        VMA_MEMORY_USAGE_GPU_ONLY, textureImage, textureImageMemory);

    transitionImageLayout(textureImage, VK_FORMAT_R8G8B8A8_SRGB,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    copyBufferToImage(stagingBuffer, textureImage,
        static_cast<uint32_t>(texWidth), static_cast<uint32_t>(texHeight));
    transitionImageLayout(textureImage, VK_FORMAT_R8G8B8A8_SRGB,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    vmaDestroyBuffer(allocator, stagingBuffer, stagingBufferMemory);
}

void Start::createTextureImageView()
{
    textureImageView = createImageView(textureImage, VK_FORMAT_R8G8B8A8_SRGB, VK_IMAGE_ASPECT_COLOR_BIT);
}

void Start::createTextureSampler()
{
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.anisotropyEnable = VK_FALSE;
    samplerInfo.maxAnisotropy = 1.0f;
    samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable = VK_FALSE;
    samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    samplerInfo.mipLodBias = 0.0f;
    samplerInfo.minLod = 0.0f;
    samplerInfo.maxLod = 0.0f;

    if (vkCreateSampler(device, &samplerInfo, nullptr, &textureSampler) != VK_SUCCESS) {
        throw std::runtime_error("failed to create texture sampler!");
    }
}

void Start::createDescriptorSetLayout()
{
    VkDescriptorSetLayoutBinding uboLayoutBinding{};
    uboLayoutBinding.binding = 0;
    uboLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    uboLayoutBinding.descriptorCount = 1;
    uboLayoutBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    uboLayoutBinding.pImmutableSamplers = nullptr; // Optional

    VkDescriptorSetLayoutBinding samplerLayoutBinding{};
    samplerLayoutBinding.binding = 1;
    samplerLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    samplerLayoutBinding.descriptorCount = 1;
    samplerLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    samplerLayoutBinding.pImmutableSamplers = nullptr;

    VkDescriptorSetLayoutBinding bindings[] = { uboLayoutBinding, samplerLayoutBinding };

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = 2;
    layoutInfo.pBindings = bindings;

    if (vkCreateDescriptorSetLayout(device, &layoutInfo, nullptr, &descriptorSetLayout) != VK_SUCCESS) {
        throw std::runtime_error("failed to create descriptor set layout!");
    }
}

void Start::updateUniformBuffer(uint32_t curent_frame)
{
    static auto startTime = std::chrono::high_resolution_clock::now();

    auto currentTime = std::chrono::high_resolution_clock::now();
    float time = std::chrono::duration<float, std::chrono::seconds::period>(currentTime - startTime).count();

    UniformBufferObject ubo{};
    ubo.view = glm::lookAt(cameraPos, cameraPos + cameraFront, glm::vec3(0.0f, 0.0f, 1.0f));
    ubo.proj = glm::perspective(glm::radians(45.0f), swapChainExtent.width / (float) swapChainExtent.height, 0.1f, 100.0f);
    ubo.proj[1][1] *= -1;

    updateFrustumPlanes(ubo.view, ubo.proj);

    modelMatrices[0] =
        glm::translate(glm::mat4(1.0f), glm::vec3(-0.45f, 4.0f, 0.0f)) *
        glm::rotate(glm::mat4(1.0f), time * glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f));

    modelMatrices[1] =
        glm::translate(glm::mat4(1.0f), glm::vec3(0.45f, 4.0f, 0.0f)) *
        glm::rotate(glm::mat4(1.0f), -time * glm::radians(60.0f), glm::vec3(0.0f, 1.0f, 0.0f)) *
        glm::rotate(glm::mat4(1.0f), time * glm::radians(30.0f), glm::vec3(0.0f, 0.0f, 1.0f)) *
        glm::scale(glm::mat4(1.0f), glm::vec3(0.7f));

    memcpy(uniformBuffersMapped[curent_frame], &ubo, sizeof(ubo));

    vmaFlushAllocation(allocator, uniformBuffersMemory[curent_frame], 0, sizeof(ubo));
}

void Start::updateFrustumPlanes(const glm::mat4& view, const glm::mat4& proj)
{
    glm::mat4 vp = proj * view;
    auto row = [&vp](int i) {
        return glm::vec4(vp[0][i], vp[1][i], vp[2][i], vp[3][i]);
    };
    // Vulkan clip space: -w <= x,y <= w, 0 <= z <= w
    glm::vec4 planes[6] = {
        row(3) + row(0), // left
        row(3) - row(0), // right
        row(3) + row(1), // bottom
        row(3) - row(1), // top
        row(2),          // near
        row(3) - row(2)  // far
    };
    for (int i = 0; i < 6; ++i) {
        glm::vec3 n(planes[i]);
        float len = glm::length(n);
        frustumPlanes[i] = glm::vec4(n / len, planes[i].w / len);
    }
}

bool Start::isSphereVisible(const glm::vec3& center, float radius) const
{
    for (const glm::vec4& plane : frustumPlanes) {
        if (glm::dot(glm::vec3(plane), center) + plane.w < -radius) {
            return false;
        }
    }
    return true;
}

void Start::createDescriptorPool()
{
    VkDescriptorPoolSize poolSizes[2]{};
    poolSizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    poolSizes[0].descriptorCount = static_cast<uint32_t>(max_potok);
    poolSizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    poolSizes[1].descriptorCount = static_cast<uint32_t>(max_potok);

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = 2;
    poolInfo.pPoolSizes = poolSizes;
    poolInfo.maxSets = static_cast<uint32_t>(max_potok);

    if (vkCreateDescriptorPool(device, &poolInfo, nullptr, &descriptorPool) != VK_SUCCESS) {
        throw std::runtime_error("failed to create descriptor pool!");
    }
}

void Start::createDescriptorSets()
{
    std::vector<VkDescriptorSetLayout> layouts(max_potok, descriptorSetLayout);
    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = descriptorPool;
    allocInfo.descriptorSetCount = static_cast<uint32_t>(max_potok);
    allocInfo.pSetLayouts = layouts.data();

    descriptorSets.resize(max_potok);
    if (vkAllocateDescriptorSets(device, &allocInfo, descriptorSets.data()) != VK_SUCCESS) {
        throw std::runtime_error("failed to allocate descriptor sets!");
    }

    for (size_t i = 0; i < static_cast<size_t>(max_potok); i++) {
        VkDescriptorBufferInfo bufferInfo{};
        bufferInfo.buffer = uniformBuffers[i];
        bufferInfo.offset = 0;
        bufferInfo.range = sizeof(UniformBufferObject);

        VkDescriptorImageInfo imageInfo{};
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        imageInfo.imageView = textureImageView;
        imageInfo.sampler = textureSampler;

        VkWriteDescriptorSet descriptorWrites[2]{};

        descriptorWrites[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        descriptorWrites[0].dstSet = descriptorSets[i];
        descriptorWrites[0].dstBinding = 0;
        descriptorWrites[0].dstArrayElement = 0;
        descriptorWrites[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        descriptorWrites[0].descriptorCount = 1;
        descriptorWrites[0].pBufferInfo = &bufferInfo;

        descriptorWrites[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        descriptorWrites[1].dstSet = descriptorSets[i];
        descriptorWrites[1].dstBinding = 1;
        descriptorWrites[1].dstArrayElement = 0;
        descriptorWrites[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        descriptorWrites[1].descriptorCount = 1;
        descriptorWrites[1].pImageInfo = &imageInfo;

        vkUpdateDescriptorSets(device, 2, descriptorWrites, 0, nullptr);
    }
}
