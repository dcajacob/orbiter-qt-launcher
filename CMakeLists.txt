cmake_minimum_required(VERSION 3.19)
project(orbiter-qt-launcher VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CTest)
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets)

set(orbiter "${CMAKE_CURRENT_SOURCE_DIR}/vendor/orbiter")
set(resources "${CMAKE_CURRENT_SOURCE_DIR}/resources")
string(TIMESTAMP DATE "%d %b %Y")
string(TIMESTAMP VERSION "%y%m%d")
configure_file(resources/about.hpp.in about.hpp @ONLY)

add_library(launchpad STATIC
    src/RuntimeLibrary.cpp
    src/launchpad/AboutDialog.cpp
    src/launchpad/AddonsPage.cpp
    src/launchpad/ExtraPage.cpp
    src/launchpad/FlightSettings.cpp
    src/launchpad/Launchpad.cpp
    src/launchpad/ModulesPage.cpp
    src/launchpad/PlanetTextures.cpp
    src/launchpad/ScenarioEditor.cpp
    src/launchpad/SimulatorProfile.cpp)
set_target_properties(launchpad PROPERTIES AUTOMOC ON)
target_compile_features(launchpad PUBLIC cxx_std_17)
target_link_libraries(launchpad PUBLIC Qt6::Widgets)
target_include_directories(launchpad
    PUBLIC src src/launchpad
    PRIVATE "${CMAKE_CURRENT_BINARY_DIR}" "${orbiter}/Src/Orbiter")

if(WIN32)
    target_sources(launchpad PRIVATE src/installed/WindowsProfile.cpp)
    target_include_directories(launchpad PRIVATE src/installed)
    target_link_libraries(launchpad PRIVATE shell32 ole32)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    enable_language(C)
    include(FetchContent)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    set(ORBITER_GLFW_ARCHIVE "https://codeload.github.com/glfw/glfw/tar.gz/refs/tags/3.5.1"
        CACHE STRING "URL or local path to the pinned GLFW source archive")
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    set(GLFW_LIBRARY_TYPE STATIC CACHE STRING "" FORCE)
    FetchContent_Declare(glfw URL "${ORBITER_GLFW_ARCHIVE}"
        URL_HASH SHA256=5234f4f29473e9a06bc7847d8371858dd135d38466eeeaa652fdc9f8f9ff0c20)
    FetchContent_MakeAvailable(glfw)
    target_sources(launchpad PRIVATE
        src/launchpad/JoystickSetup.cpp src/launchpad/JoystickShortcutDialog.cpp
        "${orbiter}/Src/Orbiter/Keymap.cpp" "${orbiter}/Src/Orbiter/ConfigFile.cpp")
    target_include_directories(launchpad PRIVATE "${orbiter}/OVP/OGLClient/Native" "${orbiter}/Orbitersdk/include")
    target_compile_definitions(launchpad PRIVATE GLFW_INCLUDE_NONE)
    target_link_libraries(launchpad PRIVATE glfw)
    qt_add_resources(launchpad "installer" PREFIX "/launchpad/install" BASE "${resources}"
        FILES "${resources}/launch_linux.py" "${resources}/install_nassp.py"
              "${resources}/install_bundle.py" "${resources}/gemini_release.json" "${resources}/mercury_release.json"
              "${resources}/spacex_player.json" "${resources}/crew_dragon_release.json" "${resources}/falcon9_release.json"
              "${resources}/falcon_heavy_release.json" "${resources}/starship_release.json")
endif()

qt_add_resources(launchpad "banner" PREFIX "/launchpad" BASE "${resources}"
    FILES "${resources}/banner.bmp" "${resources}/Icon64.bmp")
qt_add_resources(launchpad "about" PREFIX "/launchpad/about" BASE "${resources}"
    FILES "${resources}/credit.htm" "${resources}/Disclaimer.txt")
file(GLOB_RECURSE scenario_help CONFIGURE_DEPENDS
    "${resources}/scenarios/*.htm" "${resources}/scenarios/*.jpg"
    "${resources}/scenarios/*.gif" "${resources}/scenarios/*.png")
qt_add_resources(launchpad "scenario_help" PREFIX "/launchpad/scenarios" BASE "${resources}/scenarios" FILES ${scenario_help})

qt_add_executable(orbiter-qt-launcher WIN32 MACOSX_BUNDLE src/main.cpp)
target_link_libraries(orbiter-qt-launcher PRIVATE launchpad)
set_target_properties(orbiter-qt-launcher PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "Orbiter Qt Launcher")
install(TARGETS orbiter-qt-launcher BUNDLE DESTINATION . RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

qt_add_executable(orbiter-launchpad WIN32 MACOSX_BUNDLE src/bundled_main.cpp)
target_link_libraries(orbiter-launchpad PRIVATE launchpad)
set_target_properties(orbiter-launchpad PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "Orbiter Launchpad")
install(TARGETS orbiter-launchpad
    BUNDLE DESTINATION . COMPONENT RuntimeLaunchpad EXCLUDE_FROM_ALL
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT RuntimeLaunchpad EXCLUDE_FROM_ALL)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    install(FILES packaging/linux/orbiter-qt-launcher.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    install(FILES packaging/linux/orbiter-qt-launcher.png DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/64x64/apps")
    install(FILES README.md DESTINATION "${CMAKE_INSTALL_DOCDIR}")
    install(FILES LICENSE DESTINATION "${CMAKE_INSTALL_DOCDIR}" RENAME copyright)
    install(FILES "${glfw_SOURCE_DIR}/LICENSE.md" DESTINATION "${CMAKE_INSTALL_DOCDIR}" RENAME GLFW-LICENSE.md)

    set(CPACK_GENERATOR "DEB")
    set(CPACK_INSTALL_DEFAULT_DIRECTORY_PERMISSIONS
        OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    set(CPACK_PACKAGE_CONTACT "Dan CaJacob <3210634+dcajacob@users.noreply.github.com>")
    set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/dcajacob/orbiter-qt-launcher")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Choose an installed Orbiter runtime, manage optional add-ons and fly scenarios")
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_PACKAGE_SECTION games)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "python3 (>= 3.12), zstd")
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland")
    include(CPack)
endif()

if(BUILD_TESTING)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
    qt_add_executable(runtime-selector-test tests/RuntimeLibrary.Test.cpp)
    qt_add_executable(flight-settings-test tests/FlightSettings.Test.cpp)
    foreach(target IN ITEMS runtime-selector-test flight-settings-test)
        set_target_properties(${target} PROPERTIES AUTOMOC ON)
        target_link_libraries(${target} PRIVATE launchpad Qt6::Test)
        add_test(NAME ${target} COMMAND ${target})
        set_tests_properties(${target} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endforeach()
    add_test(NAME launcher-help COMMAND orbiter-qt-launcher --help)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        find_package(Python3 3.12 COMPONENTS Interpreter)
        if(Python3_Interpreter_FOUND)
            add_test(NAME starship-catalog COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_starship.py")
            add_test(NAME falcon-catalogs COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_falcon_catalogs.py")
            add_test(NAME crew-dragon-installer COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_crew_dragon.py")
            add_test(NAME mercury-installer COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mercury.py")
            add_test(NAME gemini-installer COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_gemini.py")
            add_test(NAME nassp-installer COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_nassp.py")
        endif()
    endif()
endif()
