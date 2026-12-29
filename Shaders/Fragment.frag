#version 450

layout(binding = 1) uniform sampler2D texSampler;

layout(push_constant) uniform PushConstants {
    mat4 model;
    vec4 params;
} pc;

layout(location = 0) in vec3 fragColor;
layout(location = 1) in vec3 fragNormal;
layout(location = 2) in vec2 fragTexCoord;

layout(location = 0) out vec4 outColor;

void main() {
    if (pc.params.x > 0.5) {
        // Textured cubes
        outColor = texture(texSampler, fragTexCoord) * vec4(fragColor, 1.0);
    } else {
        // Vertex-colored OBJ model with simple directional lighting
        vec3 N = normalize(fragNormal);
        vec3 L = normalize(vec3(0.5, -0.7, 1.0));
        float diffuse = max(dot(N, L), 0.0);
        float lighting = 0.35 + 0.65 * diffuse;
        outColor = vec4(fragColor * lighting, 1.0);
    }
}
