#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/EnumNames.hpp"

#include <cstdint>

namespace yqlora {

enum class CursorMode : std::uint8_t {
    Visible,
    // Скрыт над окном, но двигается и упирается в край.
    Hidden,
    // Скрыт и стоит на месте, приходит только сдвиг мыши: обзор мышью не
    // упирается в край окна.
    Locked,
};

// Каким игра хочет видеть курсор: итог стека контекстов ввода
// (InputContext), только для чтения. Окно игры выполняет его, пока оно в
// фокусе, а окно игры в редакторе отпускает курсор по Escape и при потере
// фокуса, чтобы из игры можно было выйти в редактор.
class YQLORA_API Cursor {
public:
    CursorMode mode() const
    {
        return m_mode;
    }

private:
    friend class InputContexts;

    CursorMode m_mode = CursorMode::Visible;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::CursorMode, "Visible", "Hidden", "Locked")
