# Вшивает двоичный файл в заголовок C++ массивом байтов. Запускается при сборке:
#   cmake -DINPUT=<файл> -DOUTPUT=<header> -DNAME=<имя массива> -DNAMESPACE=<пространство имён> -P EmbedBinary.cmake
# Так встроенные ресурсы (шрифт по умолчанию) не нужны собранной программе на диске.

file(READ ${INPUT} HEX HEX)
string(LENGTH "${HEX}" HEX_LENGTH)
# Каждый байт - две цифры; по 32 байта в строке.
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," BYTES "${HEX}")
string(REGEX REPLACE "((0x[0-9a-f][0-9a-f],){32})" "\\1\n    " BYTES "${BYTES}")
math(EXPR SIZE "${HEX_LENGTH} / 2")
set(CONTENT "// Сгенерировано cmake/EmbedBinary.cmake из ${INPUT}, не править руками.
#pragma once

#include <cstddef>

namespace ${NAMESPACE} {

inline constexpr unsigned char ${NAME}[${SIZE}] = {
    ${BYTES}
};

} // namespace ${NAMESPACE}
")
if(EXISTS ${OUTPUT})
    file(READ ${OUTPUT} OLD)
endif()
if(NOT "${OLD}" STREQUAL "${CONTENT}")
    file(WRITE ${OUTPUT} "${CONTENT}")
endif()
