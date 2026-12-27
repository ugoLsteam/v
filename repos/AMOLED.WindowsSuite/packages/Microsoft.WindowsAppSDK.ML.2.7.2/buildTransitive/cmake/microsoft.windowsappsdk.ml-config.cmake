#[[====================================================================================================================

    Microsoft.WindowsAppSDK.ML

    CMake configuration file for the Microsoft.WindowsAppSDK.ML package. This config layers WinAppSDK
    deployment mode support (Framework/SelfContained) on top of the standalone
    Microsoft.Windows.AI.MachineLearning cmake config which provides the core WindowsML:: targets.

        find_package(Microsoft.WindowsAppSDK.ML CONFIG REQUIRED)

        target_link_libraries(<your-target>
            PRIVATE
                Microsoft.WindowsAppSDK.ML_SelfContained  # or _Framework
        )

====================================================================================================================]]#
include_guard()

if(CMAKE_VERSION VERSION_LESS 3.31)
    message(FATAL_ERROR "Microsoft.WindowsAppSDK.ML requires at least CMake 3.31, but CMake ${CMAKE_VERSION} is in use.")
endif()

find_package(Microsoft.WindowsAppSDK.Base CONFIG REQUIRED)
find_package(Microsoft.WindowsAppSDK.Runtime CONFIG REQUIRED)
find_package(Microsoft.WindowsAppSDK.Foundation CONFIG REQUIRED)

# Include the standalone Microsoft.Windows.AI.MachineLearning cmake config.
# This defines WindowsML::WindowsML, WindowsML::Api, WindowsML::OnnxRuntime, and WindowsML::DirectML.
get_property(_STANDALONE_ML_LOCATION GLOBAL PROPERTY NUGET_LOCATION-MICROSOFT_WINDOWS_AI_MACHINELEARNING)
if(NOT _STANDALONE_ML_LOCATION)
    message(FATAL_ERROR "Microsoft.Windows.AI.MachineLearning package not found. "
        "It should be pulled transitively by Microsoft.WindowsAppSDK.ML.")
endif()
include("${_STANDALONE_ML_LOCATION}/build/cmake/microsoft.windows.ai.machinelearning-config.cmake")

block(SCOPE_FOR VARIABLES)
    set(PACKAGE_LOCATION "${CMAKE_CURRENT_LIST_DIR}/../..")

    #[[====================================================================================================================
        Target: Microsoft.WindowsAppSDK.ML

        CppWinRT projection + includes. Links the standalone WindowsML::WindowsML target for API access.
    ====================================================================================================================]]#
    file(GLOB _WINMD_FILES "${_STANDALONE_ML_LOCATION}/metadata/*.winmd")
    if(NOT _WINMD_FILES)
        message(FATAL_ERROR "Microsoft.WindowsAppSDK.ML: No winmd files found in standalone package.")
    endif()

    add_cppwinrt_projection(Microsoft.WindowsAppSDK.ML
        INPUTS ${_WINMD_FILES}
        OPTIMIZE
        DEPS
            Microsoft.Windows.CppWinRT
    )

    target_link_libraries(Microsoft.WindowsAppSDK.ML
        INTERFACE
            WindowsML::WindowsML
    )

    target_include_directories(Microsoft.WindowsAppSDK.ML
        INTERFACE
            ${PACKAGE_LOCATION}/include
    )

    #[[====================================================================================================================
        Target: Microsoft.WindowsAppSDK.ML_Framework
    ====================================================================================================================]]#
    add_library(Microsoft.WindowsAppSDK.ML_Framework INTERFACE)

    target_compile_definitions(Microsoft.WindowsAppSDK.ML_Framework
        INTERFACE
            ORT_API_MANUAL_INIT
    )

    target_sources(Microsoft.WindowsAppSDK.ML_Framework
        INTERFACE
            ${PACKAGE_LOCATION}/include/WindowsMLAutoInitializer.cpp
    )

    target_link_libraries(Microsoft.WindowsAppSDK.ML_Framework
        INTERFACE
            Microsoft.WindowsAppSDK.ML
            Microsoft.WindowsAppSDK.Runtime
            onecoreuap.lib
    )

    #[[====================================================================================================================
        Target: Microsoft.WindowsAppSDK.ML_SelfContained
    ====================================================================================================================]]#
    add_library(Microsoft.WindowsAppSDK.ML_SelfContained INTERFACE)

    wasdk_transform_appxfragment(
        Microsoft.WindowsAppSDK.ML_SelfContained
        "${PACKAGE_LOCATION}/runtimes-framework/package.appxfragment"
        "${CMAKE_BINARY_DIR}/__manifests/Microsoft.WindowsAppSDK.ML.manifest"
    )

    target_sources(Microsoft.WindowsAppSDK.ML_SelfContained
        INTERFACE
            ${PACKAGE_LOCATION}/include/WindowsMLAutoInitializer.SelfContained.cpp
    )

    target_link_libraries(Microsoft.WindowsAppSDK.ML_SelfContained
        INTERFACE
            Microsoft.WindowsAppSDK.ML

            Microsoft.WindowsAppSDK.Runtime
            Microsoft.WindowsAppSDK.Foundation_SelfContained
            Microsoft.WindowsAppSDK.InteractiveExperiences_SelfContained
    )
endblock()