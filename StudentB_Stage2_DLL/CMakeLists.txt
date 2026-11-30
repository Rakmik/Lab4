cmake_minimum_required(VERSION 3.20)
project(PolySolverDLL LANGUAGES CXX)

# Етап 2: динамічна бібліотека з C-ABI інтерфейсом (extern "C")
add_library(PolySolverDLL SHARED
    src/PolySolverCAPI.cpp
)

# Під час збирання DLL макрос POLY_API = __declspec(dllexport)
target_compile_definitions(PolySolverDLL PRIVATE POLYSOLVER_EXPORTS)

target_include_directories(PolySolverDLL PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(PolySolverDLL PUBLIC cxx_std_20)

# Розкладаємо результат збирання у структуру SDK-пакунка
set(SDK_OUT "${CMAKE_BINARY_DIR}/sdk")
set_target_properties(PolySolverDLL PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY "${SDK_OUT}/lib"   # .lib (бібліотека імпорту)
    LIBRARY_OUTPUT_DIRECTORY "${SDK_OUT}/lib"
    RUNTIME_OUTPUT_DIRECTORY "${SDK_OUT}/bin"   # .dll
)

# Заголовок і контракт README.md теж копіюються в SDK
add_custom_command(TARGET PolySolverDLL POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${SDK_OUT}/include"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/include/PolySolverCAPI.h" "${SDK_OUT}/include/"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/README.md" "${SDK_OUT}/"
)
