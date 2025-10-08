# WidgetInspectQtSetup.cmake
#
# Provides a helper function `widgetinspect_setup_qt` that can download a
# prebuilt Qt 5 or Qt 6 release with the help of the `aqtinstall` Python tool.
# This is primarily intended for CI and developer machines where Qt is not
# already available. The function makes a best effort to fetch Qt and updates
# `CMAKE_PREFIX_PATH` so that a subsequent `find_package(QT ...)` succeeds.
#
# The download logic relies on Python >= 3.7 with pip available. When Qt is
# already present on the system the function is effectively a no-op.
#
# Usage example:
#   include(cmake/WidgetInspectQtSetup.cmake)
#   widgetinspect_setup_qt(
#       VERSION 6.6.1
#       MODULES qtbase qttools
#   )
#   find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Gui)
#
# Parameters:
#   VERSION  - Target Qt version (default: 6.6.1)
#   ARCH     - Qt architecture triplet; sensible defaults provided per platform
#   MODULES  - Qt archives to fetch via aqt (default ensures qtbase is present)
#   OUTPUT_DIR - Root directory where Qt should be installed (default: <build>/qt)
#   MIRROR   - Optional base URL mirror passed through to aqt (e.g. https://mirrors.ocf.berkeley.edu/qt/)
#
# On success the variables WIDGETINSPECT_QT_PREFIX (the resolved Qt prefix) and
# WIDGETINSPECT_QT_QMAKE (path to qmake, if present) are populated in the caller's
# scope, and the prefix is appended to CMAKE_PREFIX_PATH.

function(widgetinspect_setup_qt)
    set(options)
    set(oneValueArgs VERSION ARCH OUTPUT_DIR MIRROR ARCHIVE_DIR)
    set(multiValueArgs MODULES TOOLS)
    cmake_parse_arguments(WIQT "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if (NOT WIQT_VERSION)
        set(WIQT_VERSION "6.6.1")
    endif()

    string(REPLACE "." ";" _wiqt_version_parts "${WIQT_VERSION}")
    list(GET _wiqt_version_parts 0 _wiqt_version_major)
    if (_wiqt_version_major STREQUAL "")
        message(FATAL_ERROR "widgetinspect_setup_qt: VERSION must be in <major>[.<minor>[.<patch>]] format")
    endif()

    if (NOT WIQT_OUTPUT_DIR)
        set(WIQT_OUTPUT_DIR "${CMAKE_BINARY_DIR}/qt")
    endif()

    set(_wiqt_archive_disable FALSE)
    if (WIQT_ARCHIVE_DIR)
        string(TOUPPER "${WIQT_ARCHIVE_DIR}" _wiqt_archive_upper)
        if (_wiqt_archive_upper STREQUAL "NONE" OR _wiqt_archive_upper STREQUAL "OFF" OR _wiqt_archive_upper STREQUAL "FALSE")
            set(_wiqt_archive_disable TRUE)
        endif()
    endif()
    if (_wiqt_archive_disable)
        set(WIQT_ARCHIVE_DIR "")
    elseif (NOT WIQT_ARCHIVE_DIR)
        set(WIQT_ARCHIVE_DIR "${WIQT_OUTPUT_DIR}/archives")
    endif()

    if (WIN32)
        set(_wiqt_host "windows")
        if (NOT WIQT_ARCH)
            if ("${WIQT_VERSION}" VERSION_LESS "6.0.0")
                set(WIQT_ARCH "win64_msvc2019_64")
            else()
                set(WIQT_ARCH "win64_msvc2019_64")
            endif()
        endif()
    elseif(APPLE)
        set(_wiqt_host "mac")
        if (NOT WIQT_ARCH)
            set(WIQT_ARCH "clang_64")
        endif()
    else()
        set(_wiqt_host "linux")
        if (NOT WIQT_ARCH)
            set(WIQT_ARCH "linux_gcc_64")
        endif()
    endif()

    # Ensure qtbase is requested for Qt 5 builds because it contains the essential CMake files.
    set(_wiqt_modules ${WIQT_MODULES})
    if (_wiqt_version_major VERSION_LESS "6")
        list(FIND _wiqt_modules qtbase _wiqt_qtbase_index)
        if (_wiqt_qtbase_index EQUAL -1)
            list(PREPEND _wiqt_modules qtbase)
        endif()
    endif()

    set(_wiqt_tools_disable FALSE)
    if (WIQT_TOOLS)
        list(LENGTH WIQT_TOOLS _wiqt_tools_len)
        if (_wiqt_tools_len GREATER 0)
            list(GET WIQT_TOOLS 0 _wiqt_tools_first)
            string(TOUPPER "${_wiqt_tools_first}" _wiqt_tools_first_upper)
            if (_wiqt_tools_first_upper STREQUAL "NONE" OR _wiqt_tools_first_upper STREQUAL "OFF" OR _wiqt_tools_first_upper STREQUAL "FALSE")
                set(_wiqt_tools_disable TRUE)
            endif()
        endif()
    endif()

    if (_wiqt_tools_disable)
        set(WIQT_TOOLS "")
    endif()

    set(_wiqt_archive_dir "")
    set(_wiqt_archive_root "")
    set(_wiqt_have_archives OFF)
    if (WIQT_ARCHIVE_DIR)
        set(_wiqt_archive_dir "${WIQT_ARCHIVE_DIR}")
        file(MAKE_DIRECTORY "${_wiqt_archive_dir}")
        set(_wiqt_archive_root "${_wiqt_archive_dir}/${WIQT_VERSION}/${WIQT_ARCH}")
        file(GLOB _wiqt_archive_candidates "${_wiqt_archive_root}/*.7z")
        if (_wiqt_archive_candidates)
            set(_wiqt_have_archives ON)
            message(STATUS "Found cached Qt archives in ${_wiqt_archive_root}")
        endif()
    endif()

    file(MAKE_DIRECTORY "${WIQT_OUTPUT_DIR}")
    set(_wiqt_qt_root "${WIQT_OUTPUT_DIR}/${WIQT_VERSION}")

    # Try to discover an existing Qt installation inside the output directory.
    set(_wiqt_prefix "")
    if (EXISTS "${_wiqt_qt_root}")
        file(GLOB _wiqt_candidates LIST_DIRECTORIES true "${_wiqt_qt_root}/*")
        foreach(_wiqt_candidate IN LISTS _wiqt_candidates)
            if (IS_DIRECTORY "${_wiqt_candidate}")
                set(_wiqt_prefix "${_wiqt_candidate}")
                break()
            endif()
        endforeach()
    endif()

    if (_wiqt_prefix STREQUAL "")
        set(_wiqt_prefix "${_wiqt_qt_root}/${WIQT_ARCH}")
    endif()

    set(_wiqt_cmake_hint "${_wiqt_prefix}/lib/cmake/Qt${_wiqt_version_major}")

    set(_wiqt_need_python OFF)
    if (NOT EXISTS "${_wiqt_cmake_hint}")
        set(_wiqt_need_python ON)
    endif()
    if (WIQT_TOOLS)
        set(_wiqt_need_python ON)
    endif()
    if (WIQT_ARCHIVE_DIR AND NOT _wiqt_have_archives)
        set(_wiqt_need_python ON)
    endif()

    if (_wiqt_need_python)
        find_package(Python3 COMPONENTS Interpreter)
        if (NOT Python3_Interpreter_FOUND)
            message(FATAL_ERROR "widgetinspect_setup_qt requires Python 3 with pip to download Qt/tools automatically")
        endif()

        execute_process(
            COMMAND "${Python3_EXECUTABLE}" -m pip install --user --upgrade aqtinstall
            RESULT_VARIABLE _wiqt_pip_res
            OUTPUT_QUIET
            ERROR_VARIABLE _wiqt_pip_err
        )
        if (NOT _wiqt_pip_res EQUAL 0)
            message(FATAL_ERROR "Failed to install aqtinstall via pip: ${_wiqt_pip_err}")
        endif()
    endif()

    if (EXISTS "${_wiqt_cmake_hint}")
        message(STATUS "Using cached Qt ${WIQT_VERSION} from ${_wiqt_prefix}")
    else()
        message(STATUS "Qt ${WIQT_VERSION} not found at ${_wiqt_prefix}; downloading via aqtinstall")

        if (WIQT_ARCHIVE_DIR AND NOT _wiqt_have_archives)
            message(STATUS "No cached Qt archives found in ${_wiqt_archive_root}; downloading from remote source.")
        endif()

        set(_wiqt_aqt_cmd
            "${Python3_EXECUTABLE}" -m aqt install-qt
                "${_wiqt_host}" desktop "${WIQT_VERSION}" "${WIQT_ARCH}"
        )
        if (WIQT_MIRROR)
            list(APPEND _wiqt_aqt_cmd --baseurl "${WIQT_MIRROR}")
        endif()
        list(APPEND _wiqt_aqt_cmd --outputdir "${WIQT_OUTPUT_DIR}")
        if (_wiqt_have_archives)
            list(APPEND _wiqt_aqt_cmd --archives "${_wiqt_archive_root}")
        endif()
        list(APPEND _wiqt_aqt_cmd -m)
        foreach(_wiqt_module IN LISTS _wiqt_modules)
            list(APPEND _wiqt_aqt_cmd "${_wiqt_module}")
        endforeach()

        execute_process(
            COMMAND ${_wiqt_aqt_cmd}
            WORKING_DIRECTORY "${WIQT_OUTPUT_DIR}"
            RESULT_VARIABLE _wiqt_aqt_res
        )
        if (NOT _wiqt_aqt_res EQUAL 0)
            message(FATAL_ERROR "aqtinstall failed to download Qt ${WIQT_VERSION} (${_wiqt_host}/${WIQT_ARCH}).")
        endif()

        # Re-evaluate the prefix after the download completes.
        set(_wiqt_prefix "")
        if (EXISTS "${_wiqt_qt_root}")
            file(GLOB _wiqt_candidates LIST_DIRECTORIES true "${_wiqt_qt_root}/*")
            foreach(_wiqt_candidate IN LISTS _wiqt_candidates)
                if (IS_DIRECTORY "${_wiqt_candidate}")
                    set(_wiqt_prefix "${_wiqt_candidate}")
                    break()
                endif()
            endforeach()
        endif()
        if (_wiqt_prefix STREQUAL "")
            set(_wiqt_prefix "${_wiqt_qt_root}/${WIQT_ARCH}")
        endif()

        set(_wiqt_cmake_hint "${_wiqt_prefix}/lib/cmake/Qt${_wiqt_version_major}")
        if (NOT EXISTS "${_wiqt_cmake_hint}")
            message(FATAL_ERROR "Qt download completed but CMake config was not found at ${_wiqt_cmake_hint}")
        endif()
    endif()

    if (WIQT_TOOLS)
        set(_wiqt_tools ${WIQT_TOOLS})
        set(_wiqt_tool_output_dir "${WIQT_OUTPUT_DIR}/Tools")
        foreach(_wiqt_tool_spec IN LISTS _wiqt_tools)
            string(STRIP "${_wiqt_tool_spec}" _wiqt_tool_spec)
            if (_wiqt_tool_spec STREQUAL "")
                continue()
            endif()

            set(_wiqt_tool_name "${_wiqt_tool_spec}")
            set(_wiqt_tool_version "latest")
            string(FIND "${_wiqt_tool_spec}" ":" _wiqt_tool_sep)
            if (NOT _wiqt_tool_sep EQUAL -1)
                string(SUBSTRING "${_wiqt_tool_spec}" 0 ${_wiqt_tool_sep} _wiqt_tool_name)
                math(EXPR _wiqt_tool_ver_index "${_wiqt_tool_sep} + 1")
                string(SUBSTRING "${_wiqt_tool_spec}" ${_wiqt_tool_ver_index} -1 _wiqt_tool_version)
                string(STRIP "${_wiqt_tool_name}" _wiqt_tool_name)
                string(STRIP "${_wiqt_tool_version}" _wiqt_tool_version)
                if (_wiqt_tool_version STREQUAL "")
                    set(_wiqt_tool_version "latest")
                endif()
            endif()

            set(_wiqt_tool_archive_root "")
            set(_wiqt_tool_have_archives OFF)
            if (WIQT_ARCHIVE_DIR)
                set(_wiqt_tool_archive_root "${_wiqt_archive_dir}/Tools/${_wiqt_tool_name}/${_wiqt_tool_version}")
                file(GLOB _wiqt_tool_archive_candidates "${_wiqt_tool_archive_root}/*.7z")
                if (_wiqt_tool_archive_candidates)
                    set(_wiqt_tool_have_archives ON)
                    message(STATUS "Found cached Qt tool ${_wiqt_tool_name}:${_wiqt_tool_version} archives")
                endif()
            endif()

            if (WIQT_ARCHIVE_DIR AND NOT _wiqt_tool_have_archives)
                message(STATUS "No cached Qt tool archives for ${_wiqt_tool_name}:${_wiqt_tool_version}; downloading from remote source.")
            endif()

            set(_wiqt_tool_cmd
                "${Python3_EXECUTABLE}" -m aqt install-tool
                    "${_wiqt_host}" desktop "${_wiqt_tool_name}" "${_wiqt_tool_version}"
                    --outputdir "${WIQT_OUTPUT_DIR}"
            )
            if (WIQT_MIRROR)
                list(APPEND _wiqt_tool_cmd --baseurl "${WIQT_MIRROR}")
            endif()
            if (_wiqt_tool_have_archives)
                list(APPEND _wiqt_tool_cmd --archives "${_wiqt_tool_archive_root}")
            endif()

            execute_process(
                COMMAND ${_wiqt_tool_cmd}
                WORKING_DIRECTORY "${WIQT_OUTPUT_DIR}"
                RESULT_VARIABLE _wiqt_tool_res
            )
            if (NOT _wiqt_tool_res EQUAL 0)
                message(FATAL_ERROR "aqt install-tool failed for ${_wiqt_tool_name}:${_wiqt_tool_version}")
            endif()

            message(STATUS "Qt tool ${_wiqt_tool_name}:${_wiqt_tool_version} ready in ${_wiqt_tool_output_dir}")
        endforeach()
    endif()

    # Propagate results to caller.
    list(APPEND CMAKE_PREFIX_PATH "${_wiqt_prefix}")
    set(CMAKE_PREFIX_PATH "${CMAKE_PREFIX_PATH}" PARENT_SCOPE)
    set(WIDGETINSPECT_QT_PREFIX "${_wiqt_prefix}" PARENT_SCOPE)

    set(_wiqt_qmake "${_wiqt_prefix}/bin/qmake")
    if (WIN32)
        set(_wiqt_qmake "${_wiqt_prefix}/bin/qmake.exe")
    endif()
    if (EXISTS "${_wiqt_qmake}")
        set(WIDGETINSPECT_QT_QMAKE "${_wiqt_qmake}" PARENT_SCOPE)
    endif()

    message(STATUS "Qt prefix ready at ${_wiqt_prefix}")
endfunction()
