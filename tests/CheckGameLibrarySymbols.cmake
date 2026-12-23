# Проверка, что в библиотеке игры нет разборщиков исходников: их символы
# (glslang, cgltf, MikkTSpace, кодировщик BC7, наш разбор картинок и
# компилятор шейдеров) живут только в библиотеке импорта. stb_image ищется
# по нашей обёртке decodeImage: у SDL внутри своя копия stb_image. Запуск: cmake -DNM=... -DLIBRARY=... -DOUTPUT=... -P этот файл.
execute_process(COMMAND ${NM} ${LIBRARY} OUTPUT_FILE ${OUTPUT} RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "nm failed on ${LIBRARY}")
endif()
# Построчно: регулярное выражение по всему выводу nm было бы слишком медленным.
file(STRINGS ${OUTPUT} found REGEX "glslang|cgltf_parse|genTangSpace|bc7enc_compress_block|decodeImage|ShaderCompiler" LIMIT_COUNT 1)
if(found)
    message(FATAL_ERROR "The game library has importer code: ${found}")
endif()
