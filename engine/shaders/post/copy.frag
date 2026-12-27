#version 450

// Копия текстуры source один в один (размеры равны).
layout(set = 2, binding = 0) uniform sampler2D source;

layout(location = 0) out vec4 fragColor;

void main()
{
    fragColor = texelFetch(source, ivec2(gl_FragCoord.xy), 0);
}
