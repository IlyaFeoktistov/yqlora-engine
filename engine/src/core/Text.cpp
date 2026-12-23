#include "yqlora/core/Text.hpp"

#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <string>

namespace yqlora {

namespace {

bool spaceAscii(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

char lowerAscii(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

} // namespace

std::string toLowerAscii(std::string_view text)
{
    std::string result(text);
    std::ranges::transform(result, result.begin(), lowerAscii);

    return result;
}

bool containsIgnoringCase(std::string_view text, std::string_view part)
{
    // Свёртка регистра Unicode у SDL: "твёрд" находит "Твёрдое тело".
    // TODO: две копии строк на вызов ради нуля в конце. Если фильтр лога на
    // тысячах строк станет заметен - своя свёртка по string_view.
    return part.empty() || SDL_strcasestr(std::string(text).c_str(), std::string(part).c_str()) != nullptr;
}

std::string_view trimmed(std::string_view text)
{
    while (!text.empty() && spaceAscii(text.front())) {
        text.remove_prefix(1);
    }
    while (!text.empty() && spaceAscii(text.back())) {
        text.remove_suffix(1);
    }

    return text;
}

} // namespace yqlora
