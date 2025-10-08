cmake_minimum_required(VERSION 3.16)

project(WidgetInspect VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

option(WIDGETINSPECT_BUILD_EXAMPLES "Build WidgetInspect example applications" ON)
option(WIDGETINSPECT_AUTO_DOWNLOAD_QT "Automatically download Qt if it is not already available" ON)

set(_widgetinspect_copy_runtime_default OFF)
if (WIN32)
    set(_widgetinspect_copy_runtime_default ON)
endif()
option(WIDGETINSPECT_COPY_RUNTIME_DLLS "Copy Qt runtime DLLs alongside WidgetInspect executables" ${_widgetinspect_copy_runtime_default})

set(WIDGETINSPECT_QT_VERSION "6.6.1" CACHE STRING "Qt major.minor.patch to download when auto-fetching")
set(WIDGETINSPECT_QT_ARCH "" CACHE STRING "Qt architecture triplet to download (leave empty for platform default)")
set(WIDGETINSPECT_QT_MODULES "" CACHE STRING "Qt archives (space separated) requested from aqtinstall")
set(WIDGETINSPECT_QT_MIRROR "" CACHE STRING "Optional Qt mirror URL passed to aqtinstall when auto-downloading")
set(WIDGETINSPECT_QT_OUTPUT_DIR "${CMAKE_BINARY_DIR}/qt" CACHE PATH "Directory used to store downloaded Qt archives")
set(WIDGETINSPECT_QT_ARCHIVE_DIR "${CMAKE_BINARY_DIR}/qt-archives" CACHE PATH "Directory used to cache raw Qt archives for offline reuse")
set(WIDGETINSPECT_QT_TOOLS "" CACHE STRING "Qt tooling packages to fetch via aqtinstall (format: name[:version], use NONE to skip)")

set(_widgetinspect_qt_components Widgets Gui)
find_package(QT NAMES Qt6 Qt5 COMPONENTS ${_widgetinspect_qt_components} QUIET)

if (NOT QT_FOUND)
    if (WIDGETINSPECT_AUTO_DOWNLOAD_QT)
        include("${CMAKE_CURRENT_LIST_DIR}/cmake/WidgetInspectQtSetup.cmake")

        set(_widgetinspect_qt_args
            VERSION ${WIDGETINSPECT_QT_VERSION}
            OUTPUT_DIR ${WIDGETINSPECT_QT_OUTPUT_DIR}
        )

        if (WIDGETINSPECT_QT_ARCH)
            list(APPEND _widgetinspect_qt_args ARCH ${WIDGETINSPECT_QT_ARCH})
        endif()

        if (WIDGETINSPECT_QT_MIRROR)
            list(APPEND _widgetinspect_qt_args MIRROR ${WIDGETINSPECT_QT_MIRROR})
        endif()

        if (WIDGETINSPECT_QT_ARCHIVE_DIR)
            list(APPEND _widgetinspect_qt_args ARCHIVE_DIR ${WIDGETINSPECT_QT_ARCHIVE_DIR})
        endif()

        set(_widgetinspect_qt_modules ${WIDGETINSPECT_QT_MODULES})
        separate_arguments(_widgetinspect_qt_modules)
        if (_widgetinspect_qt_modules)
            list(APPEND _widgetinspect_qt_args MODULES ${_widgetinspect_qt_modules})
        endif()

        set(_widgetinspect_qt_tools ${WIDGETINSPECT_QT_TOOLS})
        separate_arguments(_widgetinspect_qt_tools)
        if (_widgetinspect_qt_tools)
            list(APPEND _widgetinspect_qt_args TOOLS ${_widgetinspect_qt_tools})
        endif()

        widgetinspect_setup_qt(${_widgetinspect_qt_args})

        find_package(QT NAMES Qt6 Qt5 COMPONENTS ${_widgetinspect_qt_components} REQUIRED)
    else()
        message(FATAL_ERROR "Qt was not found. Install Qt manually or configure with -DWIDGETINSPECT_AUTO_DOWNLOAD_QT=ON")
    endif()
endif()

# Prefer Qt6 but gracefully fall back to Qt5
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS ${_widgetinspect_qt_components})

function(widgetinspect_enable_runtime_deploy target)
    if (NOT WIDGETINSPECT_COPY_RUNTIME_DLLS)
        return()
    endif()

    if (NOT TARGET ${target})
        message(FATAL_ERROR "widgetinspect_enable_runtime_deploy: target ${target} does not exist")
    endif()

    get_target_property(_widgetinspect_target_type ${target} TYPE)
    if (NOT _widgetinspect_target_type STREQUAL "EXECUTABLE")
        return()
    endif()

    if (QT_VERSION_MAJOR GREATER_EQUAL 6)
        set(_widgetinspect_deploy_support "${Qt${QT_VERSION_MAJOR}_DIR}/Qt${QT_VERSION_MAJOR}DeploySupport.cmake")
        if (EXISTS "${_widgetinspect_deploy_support}")
            include("${_widgetinspect_deploy_support}")
            set(_widgetinspect_deploy_script_var "_widgetinspect_deploy_script_${target}")
            qt_generate_deploy_app_script(
                TARGET ${target}
                OUTPUT_SCRIPT ${_widgetinspect_deploy_script_var}
                NO_TRANSLATIONS
                NO_COMPILER_RUNTIME
                NO_UNSUPPORTED_PLATFORM_ERROR
            )
            if (DEFINED ${_widgetinspect_deploy_script_var})
                set(_widgetinspect_deploy_script "${${_widgetinspect_deploy_script_var}}")
            endif()
            if (_widgetinspect_deploy_script)
                add_custom_command(TARGET ${target}
                    POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -P "${_widgetinspect_deploy_script}"
                    COMMENT "Deploying Qt runtime dependencies for ${target}"
                )
                return()
            endif()
        endif()
    endif()

    if (WIN32)
        set(_widgetinspect_qt_bin_dirs)
        if (TARGET Qt${QT_VERSION_MAJOR}::qmake)
            get_target_property(_widgetinspect_qmake_exe Qt${QT_VERSION_MAJOR}::qmake IMPORTED_LOCATION)
            if (_widgetinspect_qmake_exe)
                get_filename_component(_widgetinspect_qmake_dir "${_widgetinspect_qmake_exe}" DIRECTORY)
                list(APPEND _widgetinspect_qt_bin_dirs "${_widgetinspect_qmake_dir}")
            endif()
        endif()
        if (DEFINED WIDGETINSPECT_QT_PREFIX AND WIDGETINSPECT_QT_PREFIX)
            list(APPEND _widgetinspect_qt_bin_dirs "${WIDGETINSPECT_QT_PREFIX}/bin")
        endif()

        list(REMOVE_DUPLICATES _widgetinspect_qt_bin_dirs)

        set(_widgetinspect_windeployqt "")
        foreach(_widgetinspect_candidate_dir IN LISTS _widgetinspect_qt_bin_dirs)
            if (EXISTS "${_widgetinspect_candidate_dir}/windeployqt.exe")
                set(_widgetinspect_windeployqt "${_widgetinspect_candidate_dir}/windeployqt.exe")
                break()
            endif()
        endforeach()

        if (_widgetinspect_windeployqt)
            add_custom_command(TARGET ${target}
                POST_BUILD
                COMMAND "${_widgetinspect_windeployqt}" --no-translations --no-compiler-runtime "$<TARGET_FILE:${target}>"
                COMMENT "Running windeployqt for ${target}"
            )
        else()
            message(WARNING "widgetinspect_enable_runtime_deploy: windeployqt.exe not found; Qt DLLs will not be copied for ${target}.")
        endif()
    endif()
endfunction()

add_library(widgetinspect STATIC
    src/Inspector.cpp
    src/OverlayHighlighter.cpp
    src/WidgetInfoModel.cpp
    src/InspectorWindow.cpp
    src/AutomationProbe.cpp
    src/ExternalOverlay.cpp
    include/WidgetInspect/Inspector.h
    include/WidgetInspect/OverlayHighlighter.h
    include/WidgetInspect/InspectorWindow.h
    include/WidgetInspect/AutomationProbe.h
    include/WidgetInspect/ExternalOverlay.h
)
target_sources(widgetinspect
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/inspector_themes.qrc
)

target_include_directories(widgetinspect
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(widgetinspect
    PUBLIC
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Gui
)

if (WIN32)
    target_link_libraries(widgetinspect
        PRIVATE
            uiautomationcore
    )
endif()

set_target_properties(widgetinspect PROPERTIES
    OUTPUT_NAME WidgetInspect
    PUBLIC_HEADER "include/WidgetInspect/Inspector.h;include/WidgetInspect/OverlayHighlighter.h;include/WidgetInspect/WidgetInfoModel.h;include/WidgetInspect/InspectorWindow.h"
)

if (WIDGETINSPECT_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

include(GNUInstallDirs)
install(TARGETS widgetinspect
    EXPORT WidgetInspectTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/WidgetInspect
)

install(EXPORT WidgetInspectTargets
    FILE WidgetInspectTargets.cmake
    NAMESPACE WidgetInspect::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/WidgetInspect
)

include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/WidgetInspectConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

configure_package_config_file(
    ${CMAKE_CURRENT_LIST_DIR}/cmake/WidgetInspectConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/WidgetInspectConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/WidgetInspect
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/WidgetInspectConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/WidgetInspectConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/WidgetInspect
)
