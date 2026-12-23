#version 450

layout(set = 2, binding = 0, std140) uniform Ui {
    // Размер экрана интерфейса в пикселях: вершины приходят в них.
    vec2 screenSize;
    // 1 - текстура в sRGB, её чтение уже в линейном цвете.
    float encodeTexture;
} ui;

layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aColor;

layout(location = 0) out vec2 vUv;
layout(location = 1) out vec4 vColor;

void main()
{
    vUv = aUv;
    vColor = aColor;
    // Пиксели от левого верхнего угла, ось Y вниз.
    vec2 ndc = aPosition / ui.screenSize * 2.0 - 1.0;
    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);
}
