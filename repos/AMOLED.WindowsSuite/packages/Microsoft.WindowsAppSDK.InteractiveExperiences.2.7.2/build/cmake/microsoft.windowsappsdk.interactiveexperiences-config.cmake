#[[====================================================================================================================

    Microsoft.WindowsAppSDK.InteractiveExperiences

    CMake configuration file for Microsoft.WindowsAppSDK.InteractiveExperiences package.

    This package provides CMake targets:

        find_package(Microsoft.WindowsAppSDK.InteractiveExperiences CONFIG REQUIRED)

        target_link_libraries(<your-target>
            PRIVATE
                Microsoft.WindowsAppSDK.InteractiveExperiences
        )

    License:
        See the LICENSE file in the package root for more information.
====================================================================================================================]]#
include_guard()

# Check for minimum CMake version. Avoid using `cmake_minimum_required`, which will reset policies if this file is
# included by a project that has already specified a minimum CMake version.
if(CMAKE_VERSION VERSION_LESS 3.31)
    message(FATAL_ERROR "Microsoft.WindowsAppSDK.InteractiveExperiences requires at least CMake 3.31, but CMake ${CMAKE_VERSION} is in use.")
endif()


block(SCOPE_FOR VARIABLES)
    wasdk_detect_platform()

    # NuGet package root: this file lives at build/cmake/PACKAGE_NAME_LOWER-config.cmake
    set(PACKAGE_LOCATION "${CMAKE_CURRENT_LIST_DIR}/../..")

    #[[====================================================================================================================
        Target: Microsoft.WindowsAppSDK.InteractiveExperiences
    ====================================================================================================================]]#
    # Mirror MSBuild Ixp-UAPTargetVersion logic to select the correct metadata version folder.
    # metadata/10.0.17763.0/ = Windows 10 1809 (LTSC), metadata/10.0.18362.0/ = Windows 10 1903+
    set(_IXP_TARGET_VERSION "10.0.18362.0")
    if(NOT "${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}" STREQUAL "")
        set(_IXP_PLATFORM_VERSION "${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}")
    elseif(DEFINED ENV{WindowsSDKVersion})
        string(REGEX REPLACE "^([0-9]+\\.[0-9]+\\.[0-9]+\\.[0-9]+).*" "\\1"
            _IXP_PLATFORM_VERSION "$ENV{WindowsSDKVersion}")
    endif()
    if(DEFINED _IXP_PLATFORM_VERSION AND _IXP_PLATFORM_VERSION VERSION_LESS "10.0.18362.0")
        set(_IXP_TARGET_VERSION "10.0.17763.0")
    endif()

    file(GLOB _WINMD_FILES "${PACKAGE_LOCATION}/metadata/${_IXP_TARGET_VERSION}/*.winmd")
    add_cppwinrt_projection(Microsoft.WindowsAppSDK.InteractiveExperiences
        INPUTS ${_WINMD_FILES}
        OPTIMIZE
        DEPS
            Microsoft.Windows.CppWinRT
    )

    target_include_directories(Microsoft.WindowsAppSDK.InteractiveExperiences
        INTERFACE
            ${PACKAGE_LOCATION}/include
    )

    #[[====================================================================================================================
        Target: Microsoft.WindowsAppSDK.InteractiveExperiences_SelfContained
    ====================================================================================================================]]#
    add_library(Microsoft.WindowsAppSDK.InteractiveExperiences_SelfContainedRuntime SHARED IMPORTED GLOBAL)

    set(FRAMEWORK_PATH "${PACKAGE_LOCATION}/runtimes-framework/win-${PLATFORM_IDENTIFIER}/native")
    file(GLOB FRAMEWORK_DLLS "${FRAMEWORK_PATH}/*.dll")
    file(GLOB FRAMEWORK_EXTRA "${FRAMEWORK_PATH}/*.pri")

    set(FRAMEWORK_LIBS
        "${PACKAGE_LOCATION}/lib/native/${PLATFORM_IDENTIFIER}/Microsoft.UI.Dispatching.lib"
    )

    set_target_properties(Microsoft.WindowsAppSDK.InteractiveExperiences_SelfContainedRuntime
        PROPERTIES
            IMPORTED_IMPLIB "${FRAMEWORK_LIBS}"
            IMPORTED_LOCATION "${FRAMEWORK_DLLS}"
    )

    add_library(Microsoft.WindowsAppSDK.InteractiveExperiences_SelfContained INTERFACE)

    wasdk_transform_appxfragment(
        Microsoft.WindowsAppSDK.InteractiveExperiences_SelfContained
        "${PACKAGE_LOCATION}/runtimes-framework/package.appxfragment"
        "${CMAKE_BINARY_DIR}/__manifests/Microsoft.WindowsAppSDK.InteractiveExperiences.manifest"
    )

    target_link_libraries(Microsoft.WindowsAppSDK.InteractiveExperiences_SelfContained
        INTERFACE
            Microsoft.WindowsAppSDK.InteractiveExperiences
            Microsoft.WindowsAppSDK.InteractiveExperiences_SelfContainedRuntime
    )

endblock()