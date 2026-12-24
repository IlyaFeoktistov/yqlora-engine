#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace yqlora::editor {

// Стороны картинок значка программы, от большой: крупные значки
// Проводника, плитки, панель задач, заголовок окна.
inline constexpr std::array<int, 4> kIconSizes{256, 48, 32, 16};

// Картинка RGBA8 (строки сверху вниз), из которой делается значок.
struct IconPicture {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels;
};

// Картинка size x size из picture: каждый пиксель - среднее покрытых им
// пикселей с учётом их прозрачности (прозрачные не красят края), меньшая
// картинка растягивается без сглаживания. Пропорции не сохраняются:
// значок квадратный.
IconPicture scaledIcon(const IconPicture& picture, int size);

// Картинка значка в виде ресурса RT_ICON: BITMAPINFOHEADER, пиксели BGRA
// снизу вверх и пустая маска (прозрачность - в альфе).
std::vector<std::uint8_t> iconResource(const IconPicture& square);

// Каталог значка (RT_GROUP_ICON): по записи на картинку kIconSizes с её
// размером в байтах и ID ресурса RT_ICON (firstId, firstId + 1, ...).
std::vector<std::uint8_t> iconGroupResource(std::span<const std::size_t> imageBytes, std::uint16_t firstId);

// Ставит значок из picture в программу Windows executable. На других
// системах у программ значков нет: true, файл не трогается. false с
// причиной в error, если ресурсы не записались.
bool setExecutableIcon(const std::filesystem::path& executable, const IconPicture& picture, std::string& error);

} // namespace yqlora::editor
