#pragma once

#include "yqlora/editor/RopeBuilder.hpp"
#include "yqlora/editor/ui/widgets/WorldPointField.hpp"

namespace yqlora::editor {

class EditorSession;

// Окно "Верёвка": начало и конец (числом или щелчком в окне сцены),
// запас длины, толщина, длина отрезка и какие концы закрепить; кнопка
// "Создать" ставит верёвку одним шагом отмены.
class RopeDialog {
public:
    // Окно откроется в следующем кадре.
    void open()
    {
        m_requested = true;
    }

    void draw(EditorSession& session);

private:
    bool m_requested = false;
    RopeSettings m_settings;
    WorldPointFields m_points;
};

} // namespace yqlora::editor
