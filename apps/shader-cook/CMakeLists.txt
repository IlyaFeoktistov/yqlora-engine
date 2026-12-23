# Программа yqlora-shader-cook: готовит шейдеры движка при его сборке, чтобы
# движок их не компилировал (набор assets/shaders.ycook рядом с программами).
add_executable(yqlora_shader_cook main.cpp)
set_target_properties(yqlora_shader_cook PROPERTIES OUTPUT_NAME yqlora-shader-cook)
target_link_libraries(yqlora_shader_cook PRIVATE yqlora::internal)
yqlora_set_warnings(yqlora_shader_cook)

# Программа перекомпонуется с каждой новой библиотекой движка, а с ней
# меняются и вшитые исходники шейдеров: набор готовится заново тогда же.
add_custom_command(TARGET yqlora_shader_cook POST_BUILD
    COMMAND $<TARGET_FILE:yqlora_shader_cook> $<TARGET_FILE_DIR:yqlora_shader_cook>/assets/shaders.ycook
    COMMENT "Cooking engine shaders"
    VERBATIM
)
