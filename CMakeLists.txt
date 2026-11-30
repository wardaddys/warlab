cmake_minimum_required(VERSION 3.21)

project(warlab
    VERSION 0.1.0
    DESCRIPTION "Lab-only Wi-Fi instrument panel for the shielded room"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets SerialPort)
qt_standard_project_setup()

set(WL_CORE_SOURCES
    core/Proc.cpp
    core/Adapter.cpp
    core/Iw.cpp
    core/AdapterRegistry.cpp
    core/Scope.cpp
    core/Audit.cpp
    core/HelperClient.cpp
    core/DeckTelemetry.cpp
)

add_library(warlab-core STATIC ${WL_CORE_SOURCES})
target_include_directories(warlab-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(warlab-core PUBLIC Qt6::Core)

set(WL_GUI_SOURCES
    gui/main.cpp
    gui/Theme.cpp
    gui/AppContext.cpp
    gui/Shell.cpp
    gui/DeckBridge.cpp
    gui/MainWindow.cpp
    gui/widgets/Charts.cpp
    gui/widgets/Controls.cpp
    gui/widgets/Cards.cpp
    gui/models/Models.cpp
    gui/tabs/Tabs.h
    gui/tabs/HomeTab.cpp
    gui/tabs/AdaptersTab.cpp
    gui/tabs/RadioTab.cpp
    gui/tabs/ScanTab.cpp
    gui/tabs/CaptureTab.cpp
    gui/tabs/InjectTab.cpp
    gui/tabs/ApTab.cpp
    gui/tabs/AuditTab.cpp
    gui/tabs/DeckTab.cpp
)

qt_add_executable(warlab ${WL_GUI_SOURCES})
target_link_libraries(warlab PRIVATE warlab-core Qt6::Widgets Qt6::Gui Qt6::SerialPort)
target_compile_definitions(warlab PRIVATE WL_VERSION="${PROJECT_VERSION}")

qt_add_executable(warlab-helper helper/warlab-helper.cpp)
target_link_libraries(warlab-helper PRIVATE warlab-core Qt6::Core)
target_compile_definitions(warlab-helper PRIVATE WL_VERSION="${PROJECT_VERSION}")

include(GNUInstallDirs)
install(TARGETS warlab RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS warlab-helper RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES packaging/sh.warlab.policy
        DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/actions)
install(FILES packaging/90-warlab-unmanaged.conf
        DESTINATION ${CMAKE_INSTALL_SYSCONFDIR}/NetworkManager/conf.d)
install(FILES packaging/99-warlab.rules
        DESTINATION ${CMAKE_INSTALL_SYSCONFDIR}/udev/rules.d)

option(WL_BUILD_TESTS "Build warlab unit tests" ON)
if(WL_BUILD_TESTS)
    find_package(Qt6 QUIET COMPONENTS Test)
    if(Qt6Test_FOUND)
        enable_testing()
        add_subdirectory(tests)
    endif()
endif()
