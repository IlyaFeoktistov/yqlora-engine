#version 450

// Текстура слоя ландшафта в слой атласа (TerrainLayerAtlas): растянута на
// весь слой, с фильтрацией и мипами источника.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D source;

layout(location = 0) out vec4 fragColor;

void main()
{
    fragColor = texture(source, vUv);
}
