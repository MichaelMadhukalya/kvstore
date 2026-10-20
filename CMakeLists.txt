# CMakeList.txt : CMake project for kvstore, include source and define
# project specific logic here.
#
cmake_minimum_required (VERSION 3.20)

# Enable Hot Reload for MSVC compilers if supported.
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project ("kvstore")

# Add source to this project's executable.
add_executable (kvstore "kvstore.cpp" "kvstore.h")

if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET kvstore PROPERTY CXX_STANDARD 20)
endif()

# TODO: Add tests and install targets if needed.
if(WIN32)
    target_link_libraries(kvstore PRIVATE ws2_32)
endif()

find_package(spdlog CONFIG REQUIRED)
target_link_libraries(kvstore PRIVATE spdlog::spdlog)