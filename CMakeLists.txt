cmake_minimum_required(VERSION 3.21)
project(OptimusLock VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(MSVC)
    add_compile_options(/utf-8)
endif()

# Not: windres girdi dosyasının bulunduğu dizini otomatik include eder;
# boşluklu/türkçe karakterli yol bayrağı kestiği için elle -I verilmiyor.
# CMake'in <INCLUDES> değişkeni (boşluklu yollar) windres'te tırnak
# kaybına yol açtığı için RC derleme kuralından çıkarılıyor. app.rc'de
# #include bulunmadığı ve ikon dosyası kendi dizininde olduğu için güvenli.
if(WIN32 AND NOT MSVC)
    set(CMAKE_RC_COMPILE_OBJECT
        "<CMAKE_RC_COMPILER> <DEFINES> <FLAGS> <SOURCE> <OBJECT>")
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)

set(OL_SOURCES
    src/main.cpp
    src/app/AppConfig.h
    src/app/AppConfig.cpp
    src/supabase/Models.h
    src/supabase/SupabaseClient.h
    src/supabase/SupabaseClient.cpp
    src/platform/Platform.h
    src/platform/Platform.cpp
    src/platform/RemoteInput.h
    src/platform/RemoteInput.cpp
    src/core/HeartbeatService.h
    src/core/HeartbeatService.cpp
    src/core/CommandService.h
    src/core/CommandService.cpp
    src/core/WebBlocker.h
    src/core/WebBlocker.cpp
    src/core/AppBlocker.h
    src/core/AppBlocker.cpp
    src/core/TaskGuard.h
    src/core/TaskGuard.cpp
    src/core/FileShareService.h
    src/core/FileShareService.cpp
    src/core/LockController.h
    src/core/LockController.cpp
    src/core/Agent.h
    src/core/Agent.cpp
    src/stream/ScreenStreamer.h
    src/stream/ScreenStreamer.cpp
    src/stream/ScreenReceiver.h
    src/stream/ScreenReceiver.cpp
    src/ui/LockScreen.h
    src/ui/LockScreen.cpp
    src/ui/SetupWizard.h
    src/ui/SetupWizard.cpp
    src/ui/QrUtil.h
    src/ui/QrUtil.cpp
    src/ui/BlockListDialog.h
    src/ui/BlockListDialog.cpp
    src/ui/DeviceCard.h
    src/ui/DeviceCard.cpp
    src/ui/ScreenViewerDialog.h
    src/ui/ScreenViewerDialog.cpp
    src/ui/ControlDialog.h
    src/ui/ControlDialog.cpp
    src/ui/SettingsDialog.h
    src/ui/SettingsDialog.cpp
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    src/ui/StudentWindow.h
    src/ui/StudentWindow.cpp
    third_party/qrcodegen/qrcodegen.hpp
    third_party/qrcodegen/qrcodegen.cpp
    resources/icons.qrc
)

if(WIN32)
    list(APPEND OL_SOURCES resources/app.rc)
endif()

add_executable(OptimusLock WIN32 ${OL_SOURCES})

target_include_directories(OptimusLock PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/qrcodegen
)
target_link_libraries(OptimusLock PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network ${CMAKE_DL_LIBS})

if(WIN32)
    target_link_libraries(OptimusLock PRIVATE user32 shell32 advapi32 ole32)
endif()

if(UNIX AND NOT APPLE)
    find_package(Qt6 COMPONENTS DBus QUIET)
    find_package(X11 QUIET)
    if(Qt6DBus_FOUND)
        target_link_libraries(OptimusLock PRIVATE Qt6::DBus)
        target_compile_definitions(OptimusLock PRIVATE OL_HAVE_DBUS=1)
    endif()
    if(X11_FOUND)
        target_link_libraries(OptimusLock PRIVATE X11::X11)
        target_compile_definitions(OptimusLock PRIVATE OL_HAVE_X11=1)
    endif()
endif()

install(TARGETS OptimusLock RUNTIME DESTINATION bin)
