cmake_minimum_required(VERSION 3.20)
project(For4er VERSION 2.0.1 LANGUAGES CXX)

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
  src/core/paths.cpp
  src/core/history.cpp
  src/core/bookmarks.cpp
  src/core/downloads.cpp
  src/core/json.cpp
  src/core/extension.cpp
  src/core/sites.cpp
  src/core/update.cpp
  src/core/steam.cpp
  src/core/tabs.cpp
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
  src/win/MainWindow.Settings.cpp
  src/win/MainWindow.Find.cpp
  src/win/MainWindow.History.cpp
  src/win/MainWindow.Bookmarks.cpp
  src/win/MainWindow.Extensions.cpp
  src/win/DefaultBrowser.cpp
  src/win/Image.cpp
  src/win/SteamScan.cpp
  src/win/Update.cpp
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
  user32 gdi32 gdiplus shell32 shlwapi dwmapi ole32 oleaut32 uuid
  advapi32 comctl32 psapi winhttp
)
target_compile_definitions(for4er PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(for4er PRIVATE -Wall -Wextra -Wno-unused-parameter
  -Wno-missing-field-initializers -Wno-unknown-pragmas)
# Ship zero non-system DLLs: the LLVM-MinGW runtime (libc++, libunwind) must be linked in,
# otherwise a clean machine fails with "libc++.dll not found".
target_link_options(for4er PRIVATE -static)

add_custom_command(TARGET for4er POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${F4_WEBVIEW2_DLL} $<TARGET_FILE_DIR:for4er>)

if(WIN32)
  # The .rc is generated at configure time so it can embed an absolute icon path.
  target_sources(for4er PRIVATE ${CMAKE_BINARY_DIR}/for4er.rc)
  set_source_files_properties(${CMAKE_BINARY_DIR}/for4er.rc PROPERTIES
    COMPILE_FLAGS "-I${CMAKE_CURRENT_SOURCE_DIR}/src/win")
endif()

# ---------------------------------------------------------------- setup / installer
if(WIN32)
  set(SETUP_PAYLOAD_RC ${CMAKE_BINARY_DIR}/setup_payload.rc)
  file(WRITE ${SETUP_PAYLOAD_RC}
    "#include <windows.h>\n"
    "201 RCDATA \"${CMAKE_BINARY_DIR}/for4er.exe\"\n"
    "202 RCDATA \"${CMAKE_BINARY_DIR}/WebView2Loader.dll\"\n")

  add_executable(for4er_setup WIN32
    src/setup/Setup.cpp
    ${SETUP_PAYLOAD_RC}
    ${CMAKE_BINARY_DIR}/for4er.rc
  )
  add_dependencies(for4er_setup for4er)
  set_target_properties(for4er_setup PROPERTIES OUTPUT_NAME "For4erSetup")
  target_include_directories(for4er_setup PRIVATE
    ${CMAKE_BINARY_DIR}/generated
    ${CMAKE_SOURCE_DIR}/src
  )
  target_link_libraries(for4er_setup PRIVATE
    shell32 ole32 uuid advapi32 comctl32 user32 gdi32
  )
  target_compile_definitions(for4er_setup PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_compile_options(for4er_setup PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-unknown-pragmas)
  target_link_options(for4er_setup PRIVATE -static)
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

  if(TARGET for4er_setup)
    add_test(NAME setup_roundtrip
             COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File
                     ${CMAKE_SOURCE_DIR}/scripts/test-install.ps1
                     -Setup $<TARGET_FILE:for4er_setup>)
    set_tests_properties(setup_roundtrip PROPERTIES TIMEOUT 120)

    add_test(NAME no_external_dlls
             COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File
                     ${CMAKE_SOURCE_DIR}/scripts/check-imports.ps1
                     -Files "$<TARGET_FILE:for4er>,$<TARGET_FILE:for4er_setup>")
    set_tests_properties(no_external_dlls PROPERTIES TIMEOUT 60)
  endif()

  add_test(NAME portable_paths
           COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File
                   ${CMAKE_SOURCE_DIR}/scripts/test-portable.ps1
                   -Binary $<TARGET_FILE:for4er>
                   -Loader ${F4_WEBVIEW2_DLL})
  set_tests_properties(portable_paths PROPERTIES TIMEOUT 120)
endif()

# ---------------------------------------------------------------- install
install(TARGETS for4er RUNTIME DESTINATION .)
install(FILES ${F4_WEBVIEW2_DLL} DESTINATION .)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/assets/for4er.portable DESTINATION .)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/README.md DESTINATION . OPTIONAL)
