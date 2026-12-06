cmake_minimum_required(VERSION 3.21)

set(APP_NAME "COM_Sender")
project(${APP_NAME} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(PROJECT_SOURCES
        src/main.cpp
        src/core.h
        src/SDLinit.h
        src/SDLinit.cpp
        src/input.h
        src/input.cpp
        src/Qtinit.h
        src/Qtinit.cpp
        src/interface.cpp
        src/interface.h
        src/send.h
        src/send.cpp
        src/resources.qrc
)

if(WIN32)
    list(APPEND PROJECT_SOURCES src/app_icon.rc)
endif()

add_executable(${PROJECT_NAME} ${PROJECT_SOURCES})

# Под виндятину локально библы
if(WIN32)
    set(EXT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/external")

    # Наш локальный Qt (Widgets + SerialPort)
    list(APPEND CMAKE_PREFIX_PATH "${EXT_DIR}/Qt")
    find_package(Qt6 REQUIRED COMPONENTS Widgets SerialPort)

    # Наш локальный SDL3
    target_include_directories(${PROJECT_NAME} PRIVATE "${EXT_DIR}/SDL3/include")
    target_link_libraries(${PROJECT_NAME} PRIVATE
            Qt6::Widgets
            Qt6::SerialPort
            "${EXT_DIR}/SDL3/lib/libSDL3.dll.a"
    )

    # Скрываем консоль винды
    set_target_properties(${PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE TRUE)

    # Копируем все DLL к .exe после сборки
    set(WIN_DLLS
            "${EXT_DIR}/SDL3/bin/SDL3.dll"
            "${EXT_DIR}/Qt/bin/Qt6Core.dll"
            "${EXT_DIR}/Qt/bin/Qt6Gui.dll"
            "${EXT_DIR}/Qt/bin/Qt6Widgets.dll"
            "${EXT_DIR}/Qt/bin/Qt6SerialPort.dll"
            "${EXT_DIR}/Qt/bin/libgcc_s_seh-1.dll"
            "${EXT_DIR}/Qt/bin/libstdc++-6.dll"
            "${EXT_DIR}/Qt/bin/libwinpthread-1.dll"
    )

    foreach(DLL_FILE ${WIN_DLLS})
        if(EXISTS "${DLL_FILE}")
            add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${DLL_FILE}"
                    "$<TARGET_FILE_DIR:${PROJECT_NAME}>"
            )
        endif()
    endforeach()

    # Копируем плагин platforms/qwindows.dll
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${PROJECT_NAME}>/platforms"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${EXT_DIR}/Qt/plugins/platforms/qwindows.dll"
            "$<TARGET_FILE_DIR:${PROJECT_NAME}>/platforms/"
    )

elseif(UNIX)
    # Под пингвина берем системные библы (qt6-base-dev, libqt6serialport6-dev, libsdl3-dev)
    find_package(Qt6 REQUIRED COMPONENTS Widgets SerialPort)
    find_package(SDL3 REQUIRED CONFIG)

    target_link_libraries(${PROJECT_NAME} PRIVATE
            Qt6::Widgets
            Qt6::SerialPort
            SDL3::SDL3
    )
endif()
