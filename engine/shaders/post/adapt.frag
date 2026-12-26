#version 450

// Привыкание автоэкспозиции: EV100 средней яркости кадра в пределах minEv и
// maxEv с поправкой, к которому прошлая экспозиция идёт со своей скоростью
// в EV в секунду. Пишет множитель экспозиции (1 / (1.2 * 2^EV)), как его
// читает exposure().
layout(set = 2, binding = 0) uniform sampler2D averageLog;
layout(set = 2, binding = 1) uniform sampler2D previousExposure;

// Повторяет AdaptationUniforms в ExposurePass.cpp.
layout(set = 2, binding = 2, std140) uniform Adaptation {
    float minEv;
    float maxEv;
    float compensation;
    float speedUp;
    float speedDown;
    float deltaTime;
    // 1 - прошлой экспозиции нет: сразу к цели.
    int fresh;
} adaptation;

layout(location = 0) out vec4 fragColor;

// EV100 по средней яркости: log2(L * S / K) при S = 100 и K = 12.5.
const float kMeterCalibration = 8.0;
// Запас до насыщения датчика, как exposureFactor в Camera3D.cpp.
const float kSaturationMargin = 1.2;

void main()
{
    vec2 measured = texelFetch(averageLog, ivec2(0), 0).rg;
    float logLuminance = measured.x / max(measured.y, 1e-12);
    float target = clamp(logLuminance + log2(kMeterCalibration), adaptation.minEv, adaptation.maxEv);
    // Поправка +1 - кадр вдвое светлее, то есть EV на единицу меньше.
    target -= adaptation.compensation;
    float ev = target;
    if (adaptation.fresh == 0) {
        float previous = -log2(kSaturationMargin * texelFetch(previousExposure, ivec2(0), 0).r);
        float speed = target > previous ? adaptation.speedUp : adaptation.speedDown;
        // Скорость 0 - без привыкания, сразу.
        if (speed > 0.0) {
            float step = speed * adaptation.deltaTime;
            ev = previous + clamp(target - previous, -step, step);
        }
    }
    fragColor = vec4(1.0 / (kSaturationMargin * exp2(ev)), 0.0, 0.0, 1.0);
}
