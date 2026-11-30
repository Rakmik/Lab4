cmake_minimum_required(VERSION 3.20)
project(Project1_Implicit LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "InterpolationDLL зібрана під x64 - оберіть конфігурацію x64.")
endif()

set(INTERP_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../sdk" CACHE PATH "Interpolation SDK folder")

# Імпортована бібліотека: .h + .lib (неявне зв'язування), .dll потрібна під час запуску
add_library(InterpolationSDK SHARED IMPORTED)
set_target_properties(InterpolationSDK PROPERTIES
    IMPORTED_IMPLIB   "${INTERP_SDK_DIR}/lib/InterpolationDLL.lib"
    IMPORTED_LOCATION "${INTERP_SDK_DIR}/bin/InterpolationDLL.dll"
    INTERFACE_INCLUDE_DIRECTORIES "${INTERP_SDK_DIR}/include"
)

add_executable(Project1_Implicit main.cpp)
target_link_libraries(Project1_Implicit PRIVATE InterpolationSDK)

if(MSVC)
    target_compile_options(Project1_Implicit PRIVATE /utf-8 /W4)
endif()

# Копіюємо DLL поруч з .exe, щоб Windows знайшла її під час запуску
add_custom_command(TARGET Project1_Implicit POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${INTERP_SDK_DIR}/bin/InterpolationDLL.dll"
            "$<TARGET_FILE_DIR:Project1_Implicit>"
)
