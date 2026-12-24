#pragma once

#include "yqlora/core/Export.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace yqlora {

class Window;

// Системные диалоги выбора файлов и папок поверх окна.
class YQLORA_API FileDialogs {
public:
    explicit FileDialogs(Window& window);
    ~FileDialogs();

    FileDialogs(const FileDialogs&) = delete;
    FileDialogs& operator=(const FileDialogs&) = delete;

    // Диалоги выбора папки и файла. Ответ придёт в callback из deliver(), в
    // главном потоке; nullopt, если выбор отменили или диалог недоступен.
    // Пока открыт один диалог, второй не открывается.
    using PathCallback = std::function<void(std::optional<std::filesystem::path>)>;
    void showFolderDialog(const std::filesystem::path& start, PathCallback callback);
    // start - папка или файл, с которого диалог начинает. extension (без
    // точки, например "yexport") - показывать только такие файлы; пусто - все.
    void showFileDialog(const std::filesystem::path& start, PathCallback callback, std::string_view extension = {});
    // Диалог "Сохранить как": start - предложенный файл (папка и имя),
    // extension - как в showFileDialog.
    void showSaveDialog(const std::filesystem::path& start, std::string_view extension, PathCallback callback);

    // Отдаёт готовый ответ диалога. Вызывается раз в кадр.
    void deliver();

private:
    // Диалог SDL может ответить из другого потока: ответ кладётся сюда,
    // а отдаётся в deliver().
    struct Dialog;

    // Фильтр SDL по расширению живёт, пока диалог открыт: в Dialog.
    static void setFilter(Dialog& dialog, std::string_view extension);

    // Место под ответ нового диалога; nullptr, если один уже открыт.
    Dialog* begin(PathCallback callback);
    // Ответ SDL, из любого потока.
    static void onAnswer(void* userdata, const char* const* files, int filter);

    Window& m_window;
    std::unique_ptr<Dialog> m_dialog;
};

} // namespace yqlora
