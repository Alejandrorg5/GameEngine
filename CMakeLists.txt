cmake_minimum_required(VERSION 3.21)

option(BUILD_EDITOR "Build the E2 editor" ON)
if(BUILD_EDITOR)
    list(APPEND VCPKG_MANIFEST_FEATURES editor)
endif()

project(GameEngine VERSION 2.0.0 LANGUAGES CXX)

# Corregimos la codificación de MSVC para que Ninja detecte los cambios en las cabeceras.
if(MSVC AND CMAKE_CL_SHOWINCLUDES_PREFIX MATCHES "^Nota: inclusi├│n del archivo:")
    set(CMAKE_CL_SHOWINCLUDES_PREFIX "Nota: inclusión del archivo: ")
endif()

if(POLICY CMP0207)
    cmake_policy(SET CMP0207 NEW)
endif()

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "This distribution targets Windows x64.")
endif()

find_package(SDL3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(DevIL REQUIRED)
find_package(assimp REQUIRED)
find_package(pugixml CONFIG REQUIRED)

add_library(EngineCore STATIC
    Core/Camera.cpp
    Core/Environment.cpp
    Modules/Sky.cpp
    Core/Components/CameraComponent.cpp
    Core/Grid.cpp
    Core/Mesh.cpp
    Core/GameObject.cpp
    Core/Resources.cpp
    Core/Octree.cpp
    Modules/SceneFile.cpp
    Core/Components/MeshComponent.cpp
    Modules/Engine.cpp
    Modules/Input.cpp
    Modules/Log.cpp
    Modules/PerfTimer.cpp
    Modules/Render.cpp
    Modules/RunEngine.cpp
    Modules/Scene.cpp
    Modules/Timer.cpp
    Modules/Window.cpp)
target_compile_features(EngineCore PUBLIC cxx_std_17)
target_link_libraries(EngineCore PUBLIC SDL3::SDL3 glad::glad glm::glm pugixml::pugixml)

add_library(AssetImport STATIC Editor/Importer.cpp)
target_link_libraries(AssetImport PUBLIC EngineCore assimp::assimp DevIL::IL)
add_executable(Bake Editor/Bake.cpp)
target_link_libraries(Bake PRIVATE AssetImport)

# Copiamos la configuración y los recursos para ejecutar el editor y el juego desde aquí.
configure_file(config.xml config.xml COPYONLY)
file(GLOB_RECURSE runtime_assets
    CONFIGURE_DEPENDS
    LIST_DIRECTORIES false
    RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
    "Assets/*")
foreach(asset IN LISTS runtime_assets)
    configure_file("${asset}" "${asset}" COPYONLY)
endforeach()

add_custom_target(Library ALL
    COMMAND Bake
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    DEPENDS Bake
    VERBATIM)

add_executable(GameRuntime Core/GameMain.cpp)
target_link_libraries(GameRuntime PRIVATE EngineCore)
add_dependencies(GameRuntime Library)
set(distribution_target GameRuntime)

if(BUILD_EDITOR)
    find_package(imgui CONFIG REQUIRED)
    find_package(imguizmo CONFIG REQUIRED)
    add_executable(GameEngine
        Editor/main.cpp
        Editor/Editor.cpp
        Editor/Assets.cpp
        Editor/Panels.cpp
        Editor/CameraPreview.cpp)
    target_link_libraries(GameEngine PRIVATE
        AssetImport
        imgui::imgui
        imguizmo::imguizmo
        DevIL::IL
        psapi)
    add_dependencies(GameEngine Library)
    set(distribution_target GameEngine)
endif()

option(ENGINE_CHECKS "Build the graphics and editor regression checks" OFF)
if(ENGINE_CHECKS)
    enable_testing()
    add_executable(EngineChecks Tests/EngineChecks.cpp)
    target_link_libraries(EngineChecks PRIVATE AssetImport)
    add_dependencies(EngineChecks Library)
    add_test(NAME EngineChecks COMMAND EngineChecks "${CMAKE_CURRENT_BINARY_DIR}/Testing")
    set_tests_properties(EngineChecks PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

# Comprobamos que hayamos compilado en Release aunque pasemos -C Release a CPack.
if(CMAKE_CONFIGURATION_TYPES)
    install(CODE [[
        if(NOT CMAKE_INSTALL_CONFIG_NAME STREQUAL "Release")
            message(FATAL_ERROR "The E2 package requires a Release build.")
        endif()
    ]])
elseif(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    install(CODE [[message(FATAL_ERROR "The E2 package requires a Release build.")]])
endif()
install(TARGETS ${distribution_target}
    RUNTIME_DEPENDENCIES
        DIRECTORIES "$<TARGET_FILE_DIR:${distribution_target}>"
        PRE_EXCLUDE_REGEXES "api-ms-.*" "ext-ms-.*"
        POST_EXCLUDE_REGEXES
            ".*[Ww][Ii][Nn][Dd][Oo][Ww][Ss][/\\\\][Ss][Yy][Ss][Tt][Ee][Mm]32[/\\\\].*"
    RUNTIME DESTINATION GameEngine
    LIBRARY DESTINATION GameEngine)
install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Library" DESTINATION GameEngine)
install(FILES config.xml DESTINATION GameEngine)
install(FILES LICENCE.md DESTINATION .)
if(BUILD_EDITOR)
    install(FILES README.md DESTINATION .)
    install(DIRECTORY docs DESTINATION . FILES_MATCHING PATTERN "*.md" PATTERN "*.png")
    install(DIRECTORY Assets DESTINATION GameEngine)
endif()

# Incluimos las DLL de Visual C++ para poder ejecutar el proyecto sin instalar nada más.
set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION GameEngine)
set(CMAKE_INSTALL_DEBUG_LIBRARIES OFF)
include(InstallRequiredSystemLibraries)
if(MSVC AND NOT CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS)
    message(FATAL_ERROR
        "The redistributable Visual C++ runtime was not found; packaging would be incomplete.")
endif()

# Conservamos las licencias originales de las bibliotecas que distribuimos.
file(GLOB dependency_notices "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/*/copyright")
foreach(notice IN LISTS dependency_notices)
    get_filename_component(package_directory "${notice}" DIRECTORY)
    get_filename_component(package_name "${package_directory}" NAME)
    if(package_name MATCHES "^vcpkg-")
        continue()
    endif()
    install(FILES "${notice}" DESTINATION "Licenses/${package_name}")
endforeach()

set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_NAME "${distribution_target}")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_FILE_NAME "${distribution_target}-${PROJECT_VERSION}-Windows-x64")
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)
set(CPACK_PACKAGE_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CPACK_POST_BUILD_SCRIPTS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckPackage.cmake")
include(CPack)
