# Вшивает файлы шейдеров в заголовок C++: таблица kEmbeddedShaders из пар
# (путь относительно ROOT, текст). Запускается при сборке:
#   cmake -DOUTPUT=<header> -DROOT=<папка> -DNAMESPACE=<пространство имён> -DSHADERS=<файлы через |>
#         [-DNAMED_SHADERS=<путь>файл через |>] -P EmbedShaders.cmake
# NAMED_SHADERS - файлы вне ROOT (заголовки библиотек) под заданным путём.
# Так исходники шейдеров лежат отдельными файлами, а собранной программе они не нужны на диске.

string(REPLACE "|" ";" SHADERS "${SHADERS}")
set(DELIMITER "yqlora_shader")
set(CONTENT "// Сгенерировано cmake/EmbedShaders.cmake из файлов шейдеров, не править руками.
#pragma once

#include <array>
#include <string_view>
#include <utility>

namespace ${NAMESPACE} {

inline constexpr std::array kEmbeddedShaders{
")

set(ENTRIES "")
foreach(SHADER ${SHADERS})
    file(RELATIVE_PATH PATH ${ROOT} ${SHADER})
    list(APPEND ENTRIES "${PATH}>${SHADER}")
endforeach()
if(NAMED_SHADERS)
    string(REPLACE "|" ";" NAMED_SHADERS "${NAMED_SHADERS}")
    list(APPEND ENTRIES ${NAMED_SHADERS})
endif()

foreach(ENTRY ${ENTRIES})
    string(REPLACE ">" ";" PARTS "${ENTRY}")
    list(GET PARTS 0 PATH)
    list(GET PARTS 1 SHADER)
    file(READ ${SHADER} SOURCE)
    string(FIND "${SOURCE}" ")${DELIMITER}\"" CLASH)
    if(NOT CLASH EQUAL -1)
        message(FATAL_ERROR "Shader ${SHADER} contains the raw string delimiter")
    endif()
    string(APPEND CONTENT "    std::pair<std::string_view, std::string_view>{\"${PATH}\", R\"${DELIMITER}(${SOURCE})${DELIMITER}\"},\n")
endforeach()

string(APPEND CONTENT "};\n\n} // namespace ${NAMESPACE}\n")

# Пишем, только если поменялось: иначе пересобирались бы все, кто его подключает.
if(EXISTS ${OUTPUT})
    file(READ ${OUTPUT} OLD)
endif()
if(NOT "${OLD}" STREQUAL "${CONTENT}")
    file(WRITE ${OUTPUT} "${CONTENT}")
endif()
