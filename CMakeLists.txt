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
add_executable (kvstore "kvstore.cpp" "logger.cpp")

# Add the include directory in target
target_include_directories(kvstore PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

include(FetchContent)

# 1. Pull a modern, fixed version of fmt
FetchContent_Declare(
    fmt
    GIT_REPOSITORY https://github.com/fmtlib/fmt.git
    GIT_TAG        10.2.1 # or newer
)
FetchContent_MakeAvailable(fmt)

# 2. Tell spdlog to use external fmt and pull spdlog
set(SPDLOG_FMT_EXTERNAL ON CACHE BOOL "" FORCE)

FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG        v1.14.1 # or newer version that supports modern MSVC
)
FetchContent_MakeAvailable(spdlog)

# 3. Pull zlib
FetchContent_Declare(
    zlib
    GIT_REPOSITORY https://github.com/madler/zlib.git
    GIT_TAG v1.3.1
)

FetchContent_MakeAvailable(zlib)

if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET kvstore PROPERTY CXX_STANDARD 20)
endif()

# TODO: Add tests and install targets if needed.
if(WIN32)
    target_link_libraries(kvstore PRIVATE ws2_32)
endif()

find_package(spdlog CONFIG REQUIRED)
target_link_libraries(kvstore PRIVATE spdlog::spdlog)

find_package(ZLIB CONFIG REQUIRED)
target_link_libraries(kvstore PRIVATE ZLIB::ZLIB)