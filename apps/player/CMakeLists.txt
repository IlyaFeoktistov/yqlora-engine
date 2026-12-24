# Программа yqlora-player: игра без редактора. Открывает папку проекта,
# грузит собранный модуль игры и стартовую сцену.
add_executable(yqlora_player main.cpp)
# WIN32_EXECUTABLE: на Windows без окна консоли, она открывается флагом --debug.
set_target_properties(yqlora_player PROPERTIES OUTPUT_NAME yqlora-player WIN32_EXECUTABLE TRUE)
# Библиотеку движка проигрыватель ищет рядом с собой: собранная игра -
# папка, которую переносят куда угодно.
if(UNIX AND NOT APPLE)
    set_target_properties(yqlora_player PROPERTIES BUILD_WITH_INSTALL_RPATH TRUE INSTALL_RPATH "\$ORIGIN")
endif()
if(MSVC)
    # Оконное приложение MSVC по умолчанию начинается с WinMain, у нас обычный main.
    target_link_options(yqlora_player PRIVATE /ENTRY:mainCRTStartup)
endif()
target_link_libraries(yqlora_player PRIVATE yqlora::internal)
yqlora_set_warnings(yqlora_player)

# Ресурсы движка кладём рядом с исполняемым файлом.
add_custom_command(TARGET yqlora_player POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${PROJECT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:yqlora_player>/assets
)
