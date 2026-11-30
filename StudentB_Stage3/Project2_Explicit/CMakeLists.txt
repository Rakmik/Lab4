cmake_minimum_required(VERSION 3.20)
project(Project2_Explicit LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "InterpolationDLL зібрана під x64 - оберіть конфігурацію x64.")
endif()

set(INTERP_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../sdk" CACHE PATH "Interpolation SDK folder")

# Явне зв'язування: НЕ підключаємо include/ і НЕ лінкуємо .lib.
add_executable(Project2_Explicit main.cpp)

if(MSVC)
    target_compile_options(Project2_Explicit PRIVATE /utf-8 /W4)
endif()

# Єдине, що потрібно від SDK, - сама .dll поруч з .exe (для LoadLibrary)
add_custom_command(TARGET Project2_Explicit POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${INTERP_SDK_DIR}/bin/InterpolationDLL.dll"
            "$<TARGET_FILE_DIR:Project2_Explicit>"
)
