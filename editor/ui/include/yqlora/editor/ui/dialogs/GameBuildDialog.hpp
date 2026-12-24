#pragma once

namespace yqlora::editor {

class GameBuild;

// Окно хода сборки игры: шаг, доля сделанного и "Отмена". Модальное: пока
// игра собирается, сцену и проект не правят.
class GameBuildDialog {
public:
    void draw(GameBuild& build);

private:
    bool m_open = false;
};

} // namespace yqlora::editor
