#pragma once

#include "yqlora/editor/VehicleBuilder.hpp"

namespace yqlora::editor {

class EditorSession;
struct SnapSettings;

// Окно "Транспорт": имя и заготовка (легковая, грузовик, мотоцикл, танк);
// кнопка "Создать" ставит машину под взглядом камеры одним шагом отмены.
class VehicleDialog {
public:
    // Окно откроется в следующем кадре.
    void open()
    {
        m_requested = true;
    }

    void draw(EditorSession& session, const SnapSettings& snap);

private:
    bool m_requested = false;
    VehicleSettings m_settings;
};

} // namespace yqlora::editor
