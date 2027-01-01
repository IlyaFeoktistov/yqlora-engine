add_subdirectory(scripts)

# Скрипты витрины (showcase/scripts): редактор собирает их сам, когда
# открывает проект; здесь они собираются вместе с движком, чтобы тесты
# витрины грузили их и проверяли, что они собираются.
yqlora_add_game_module(yqlora_showcase_scripts
    showcase/scripts/AbilityZone.cpp
    showcase/scripts/Arrival.cpp
    showcase/scripts/Bait.cpp
    showcase/scripts/BlackboardPoints.cpp
    showcase/scripts/Boxer.cpp
    showcase/scripts/CameraZone.cpp
    showcase/scripts/ClickZone.cpp
    showcase/scripts/Commander.cpp
    showcase/scripts/DriverSeat.cpp
    showcase/scripts/Carrier.cpp
    showcase/scripts/Flicker.cpp
    showcase/scripts/HintZone.cpp
    showcase/scripts/LapTimer.cpp
    showcase/scripts/Thunder.cpp
    showcase/scripts/Underwater.cpp
    showcase/scripts/Lever.cpp
    showcase/scripts/NavigationGizmos.cpp
    showcase/scripts/NoisyImpact.cpp
    showcase/scripts/Patrol.cpp
    showcase/scripts/PlayerGun.cpp
    showcase/scripts/PlayerPunch.cpp
    showcase/scripts/Portal.cpp
    showcase/scripts/MeleeFighter.cpp
    showcase/scripts/ShowcaseHud.cpp
    showcase/scripts/Sneak.cpp
    showcase/scripts/Snake.cpp
    showcase/scripts/Travel.cpp
    showcase/scripts/WindPulse.cpp
    showcase/scripts/WindSound.cpp
)
set_target_properties(yqlora_showcase_scripts PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/examples/showcase
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/examples/showcase
)
yqlora_set_warnings(yqlora_showcase_scripts)
