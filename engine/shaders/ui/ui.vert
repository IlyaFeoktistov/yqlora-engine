#version 450

layout(set = 2, binding = 0, std140) uniform Ui {
    // Размер экрана интерфейса в пикселях: вершины приходят в них.
    vec2 screenSize;
    float encodeTexture;
    float distanceRange;
} ui;

// Положение в пикселях экрана и координаты текстуры (у прямоугольника со
// скруглением - точка от его середины).
layout(location = 0) in vec4 aPositionUv;
layout(location = 1) in vec4 aColor;
// Половина размера, радиус углов и рамка прямоугольника со скруглением.
layout(location = 2) in vec4 aBox;
layout(location = 3) in vec4 aBorderColor;

layout(location = 0) out vec2 vUv;
layout(location = 1) out vec4 vColor;
layout(location = 2) flat out vec4 vBox;
layout(location = 3) flat out vec4 vBorderColor;

void main()
{
    vUv = aPositionUv.zw;
    vColor = aColor;
    vBox = aBox;
    vBorderColor = aBorderColor;
    // Пиксели от левого верхнего угла, ось Y вниз.
    vec2 ndc = aPositionUv.xy / ui.screenSize * 2.0 - 1.0;
    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);
}
