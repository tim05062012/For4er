cmake_minimum_required(VERSION 3.20)
project(For4er VERSION 1.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(F4_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(F4_WEBVIEW2_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/vendor/webview2/include)
set(F4_WEBVIEW2_DLL ${CMAKE_CURRENT_SOURCE_DIR}/vendor/webview2/x64/WebView2Loader.dll)

if(NOT EXISTS ${F4_WEBVIEW2_INCLUDE}/WebView2.h OR NOT EXISTS ${F4_WEBVIEW2_DLL})
  message(FATAL_ERROR "WebView2 SDK missing. Run: powershell -ExecutionPolicy Bypass -File scripts/fetch-webview2.ps1")
endif()

configure_file(src/core/version.h.in ${CMAKE_BINARY_DIR}/generated/version.h @ONLY)

if(WIN32)
  enable_language(RC)
  configure_file(assets/for4er.rc.in ${CMAKE_BINARY_DIR}/for4er.rc @ONLY)
endif()

# ---------------------------------------------------------------- core (no OS deps, unit tested)
add_library(f4core STATIC
  src/core/url.cpp
  src/core/config.cpp
  src/core/game.cpp
  src/core/format.cpp
  src/core/metrics.cpp
  src/core/theme.cpp
  src/core/search.cpp
)
target_include_directories(f4core PUBLIC
  ${F4_SRC_DIR}
  ${CMAKE_BINARY_DIR}/generated
)
target_compile_options(f4core PRIVATE -Wall -Wextra -Wno-unused-parameter)

# ---------------------------------------------------------------- browser
add_executable(for4er WIN32
  src/win/main.cpp
  src/win/MainWindow.cpp
  src/win/MainWindow.Web.cpp
  src/win/MainWindow.Game.cpp
  src/win/WebHost.cpp
  src/win/InternalPages.cpp
  src/win/ProcStats.cpp
  src/win/Power.cpp
  src/win/Store.cpp
  src/win/Selftest.cpp
  src/win/Trace.cpp
  src/win/MainWindow.Settings.cpp
  src/win/WebView2Iids.cpp
)
target_include_directories(for4er PRIVATE ${F4_WEBVIEW2_INCLUDE} ${CMAKE_SOURCE_DIR}/assets)
target_link_libraries(for4er PRIVATE
  f4core
  user32 gdi32 shell32 shlwapi dwmapi ole32 oleaut32 uuid
  advapi32 comctl32 psapi
)
target_compile_definitions(for4er PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(for4er PRIVATE -Wall -Wextra -Wno-unused-parameter
  -Wno-missing-field-initializers -Wno-unknown-pragmas)

add_custom_command(TARGET for4er POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${F4_WEBVIEW2_DLL} $<TARGET_FILE_DIR:for4er>)

if(WIN32)
  # The .rc is generated at configure time so it can embed an absolute icon path.
  target_sources(for4er PRIVATE ${CMAKE_BINARY_DIR}/for4er.rc)
  set_source_files_properties(${CMAKE_BINARY_DIR}/for4er.rc PROPERTIES
    COMPILE_FLAGS "-I${CMAKE_CURRENT_SOURCE_DIR}/src/win")
endif()

# ---------------------------------------------------------------- tests
enable_testing()
add_executable(f4tests tests/test_main.cpp)
target_link_libraries(f4tests PRIVATE f4core)
target_compile_options(f4tests PRIVATE -Wall -Wextra)
add_test(NAME core COMMAND f4tests)

if(WIN32 AND TARGET for4er)
  add_test(NAME browser_selftest
           COMMAND for4er --selftest ${CMAKE_BINARY_DIR}/selftest.json)
  set_tests_properties(browser_selftest PROPERTIES TIMEOUT 120)
endif()

# ---------------------------------------------------------------- install
install(TARGETS for4er RUNTIME DESTINATION .)
install(FILES ${F4_WEBVIEW2_DLL} DESTINATION .)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/README.md DESTINATION . OPTIONAL)
