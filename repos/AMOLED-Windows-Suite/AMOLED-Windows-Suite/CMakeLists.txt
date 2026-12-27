# CMakeList.txt: проект CMake для AMOLED-Windows-Suite; включите исходный код и определения,
# укажите здесь логику для конкретного проекта.
#

# Добавьте источник в исполняемый файл этого проекта.
add_executable (AMOLED-Windows-Suite "AMOLED-Windows-Suite.cpp" "AMOLED-Windows-Suite.h")

if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET AMOLED-Windows-Suite PROPERTY CXX_STANDARD 20)
endif()

# TODO: Добавьте тесты и целевые объекты, если это необходимо.
