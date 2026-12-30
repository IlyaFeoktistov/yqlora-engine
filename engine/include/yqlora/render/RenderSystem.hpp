#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <bitset>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace yqlora {

class Camera3D;
class Decal;
class Environment;
class GiVolume;
class ImpostorIndex;
class Light3D;

// О чём Extract пишет в лог один раз на сцену, а не каждый кадр.
enum class RenderReport : std::uint8_t {
    // Источников больше, чем берёт кадр.
    LightLimit,
    // У материала неба окружения шейдер не неба.
    SkyMaterial,
    // Источникам с тенями не хватило плиток атласа теней.
    ShadowTileLimit,
    // Декалей больше, чем берёт кадр.
    DecalLimit,
    Count,
};

// Камеры сцены, через которые её видно, и источники света. Камеры рисуются
// по очереди, каждая со своей очисткой и маской слоёв; снимок кадра для
// рендерера собирает Extract (extractFrame во внутреннем API рендера).
class YQLORA_API RenderSystem final : public SceneSystem {
public:
    YQLORA_TYPE(RenderSystem, SceneSystem)

    explicit RenderSystem(Scene& scene);
    ~RenderSystem() override;

    // Узлы отдаются для записи: система ими не владеет, а скрипт меняет через
    // неё небо, свет и камеру (смена дня и ночи, приближение).

    // Камеры с активным узлом в порядке отрисовки: меньший order раньше,
    // при равном - кто раньше вошёл в сцену.
    std::vector<Camera3D*> cameras() const;

    // Главная камера - первая в порядке отрисовки, через неё видно игру.
    // nullptr, если активных камер нет.
    Camera3D* mainCamera() const;

    // Источники с активным узлом, в порядке входа в сцену.
    std::vector<Light3D*> lights() const;

    // Первое активное окружение в порядке входа в сцену; nullptr - нет.
    Environment* environment() const;

    // Объёмы GI в порядке входа в сцену.
    const std::vector<GiVolume*>& giVolumes() const
    {
        return m_giVolumes;
    }

    // Декали в порядке входа в сцену.
    const std::vector<Decal*>& decals() const
    {
        return m_decals;
    }

    // true только при первом вызове для report: так Extract пишет о
    // повторяющейся беде один раз на сцену.
    bool takeReport(RenderReport report) const;

    // Импостеры мешей сцены для Extract (внутренний API рендера).
    ImpostorIndex& impostors() const;

private:
    // Камера сама входит в список, когда входит в сцену, и уходит вместе с ней.
    friend class Camera3D;
    void addCamera(Camera3D& camera);
    void removeCamera(const Camera3D& camera);

    friend class Light3D;
    void addLight(Light3D& light);
    void removeLight(const Light3D& light);

    friend class Environment;
    void addEnvironment(Environment& environment);
    void removeEnvironment(const Environment& environment);
    friend class GiVolume;
    void addGiVolume(GiVolume& volume);
    void removeGiVolume(const GiVolume& volume);
    friend class Decal;
    void addDecal(Decal& decal);
    void removeDecal(const Decal& decal);

    std::vector<Camera3D*> m_cameras;
    std::vector<Light3D*> m_lights;
    std::vector<Environment*> m_environments;
    std::vector<GiVolume*> m_giVolumes;
    std::vector<Decal*> m_decals;
    // Снимок кадра читает сцену только для чтения, а сообщение - не состояние сцены.
    mutable std::bitset<static_cast<std::size_t>(RenderReport::Count)> m_reported;
    // Появляется при первом обращении: Extract читает сцену через const.
    mutable std::unique_ptr<ImpostorIndex> m_impostors;
};

// Порядок, с которым camera станет главной: на единицу меньше, чем у первой
// камеры. Отдельного флага "главная" нет, чтобы он не спорил с порядком.
// nullopt, если камера уже главная, выключена или порядка меньше нет.
YQLORA_API std::optional<int> orderToBecomeMain(const RenderSystem& render, const Camera3D& camera);

} // namespace yqlora
