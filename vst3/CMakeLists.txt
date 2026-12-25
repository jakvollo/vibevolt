cmake_minimum_required(VERSION 3.24)
project(VibeVoltVST3 VERSION 2.45.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(VIBEVOLT_BUILD_VST3 "Build Steinberg VST3 plugin target" ON)
option(VIBEVOLT_BUILD_SNAPSHOT_TOOL "Build headless Blend2D PNG snapshot tester" ON)
option(VIBEVOLT_BUILD_STANDALONE "Build native Standalone desktop executable (Windows Win32 / Linux X11)" OFF)

if(POLICY CMP0169)
  cmake_policy(SET CMP0169 OLD)
endif()

if(MSVC)
  # Match static CRT (/MT) across vst3sdk, blend2d, and VibeVolt
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  set(SMTG_USE_STATIC_CRT ON CACHE BOOL "Use static CRT (/MT) on Windows" FORCE)
  set(SMTG_USE_STDATOMIC_H OFF CACHE BOOL "Avoid C++23 <stdatomic.h> warning on MSVC" FORCE)
endif()

# Produce ONE self-contained VibeVolt.vst3 binary on Windows without requiring Admin symlink privileges
set(SMTG_CREATE_BUNDLE_FOR_WINDOWS OFF CACHE BOOL "Single-file .vst3 DLL output on Windows" FORCE)
set(SMTG_CREATE_PLUGIN_LINK OFF CACHE BOOL "Do not create admin symlink during build" FORCE)
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VSTGUI_SUPPORT OFF CACHE BOOL "" FORCE)
set(SMTG_RUN_VST_VALIDATOR OFF CACHE BOOL "" FORCE)

include(FetchContent)

# 1. nlohmann/json (single-header JSON parser for state recall, param catalog, presets & theme packs)
set(JSON_BuildTests OFF CACHE INTERNAL "")
FetchContent_Declare(
  nlohmann_json
  GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG v3.11.3
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(nlohmann_json)

# 2. AsmJit + Blend2D v0.21.3 (Static 2D vector engine with built-in TTF/OTF & PNG/JPEG codecs, zero WebView2/GPU)
FetchContent_Declare(
  asmjit
  GIT_REPOSITORY https://github.com/asmjit/asmjit.git
  GIT_TAG 677a10bac2c24f7e068cf1f9e675bf51c7b534ea
)
FetchContent_GetProperties(asmjit)
if(NOT asmjit_POPULATED)
  FetchContent_Populate(asmjit)
endif()
set(ASMJIT_DIR "${asmjit_SOURCE_DIR}" CACHE PATH "AsmJit directory for Blend2D" FORCE)
set(BLEND2D_STATIC TRUE CACHE BOOL "" FORCE)
set(BLEND2D_NO_JIT_LOGGING TRUE CACHE BOOL "" FORCE)
set(BLEND2D_TEST OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
  blend2d
  GIT_REPOSITORY https://github.com/blend2d/blend2d.git
  GIT_TAG 58ca9460b4138af6e793184682e9324e0a8053b2
)
FetchContent_MakeAvailable(blend2d)

# 3. Format-agnostic Native C++20 UI Static Library (shared by VST3, future CLAP, Standalone, and PNG Snapshot CLI)
add_library(vibevolt_ui STATIC
  generated/vibevolt_config.h
  generated/vibevolt_defaults.h
  generated/vibevolt_assets.h
  generated/vibevolt_assets.cpp
  src/PresetManager.h
  src/PresetManager.cpp
  src/dsp/DspCommon.h
  src/dsp/LegacyAliases.h
  src/dsp/UiTelemetry.h
  src/ui/I18n.h
  src/ui/UserConfig.h
  src/ui/UserConfig.cpp
  src/ui/StudioBridge.h
  src/ui/StudioModel.cpp
  src/ui/ThemeEngine.h
  src/ui/ThemeEngine.cpp
  src/ui/PbrSpriteBank.h
  src/ui/PbrSpriteBank.cpp
  src/ui/HardpixelSprites.h
  src/ui/HardpixelSprites.cpp
  src/ui/Widgets.h
  src/ui/Widgets.cpp
  src/ui/UiApp.h
  src/ui/UiApp.cpp
  src/ui/QolLinks.h
  src/ui/QolLinks.cpp
  src/ui/views/QolLinksView.h
  src/ui/views/QolLinksView.cpp
  src/ui/views/StudioViews.cpp
  src/ui/panels/PanelsWave1.cpp
  src/ui/panels/PanelsWave2.cpp
  src/ui/panels/PanelsWave3.cpp
  src/ui/panels/PanelsWave6.cpp
  src/ui/panels/PanelsWave4.cpp
  src/ui/panels/PanelsWave5.cpp
)
set(SKIN_PACK ${CMAKE_CURRENT_BINARY_DIR}/generated/SkinAssets.cpp)
file(GLOB SKIN_PNG CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/skin/*.png)
add_custom_command(OUTPUT ${SKIN_PACK}
  COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/assets/skin -DOUT=${SKIN_PACK}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/PackAssets.cmake
  DEPENDS ${SKIN_PNG} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/PackAssets.cmake VERBATIM)
target_sources(vibevolt_ui PRIVATE src/ui/SkinSurfaces.cpp src/ui/SkinKit.cpp src/ui/Cockpit.cpp src/ui/VoltSkin.cpp src/ui/VectorSkin.cpp src/ui/NovaBank.cpp src/ui/NovaSkin.cpp src/ui/ForgeNew.cpp ${SKIN_PACK})

target_include_directories(vibevolt_ui PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
  ${CMAKE_CURRENT_SOURCE_DIR}/generated
)

target_link_libraries(vibevolt_ui PUBLIC
  blend2d::blend2d
  nlohmann_json::nlohmann_json
)

if(MSVC)
  target_compile_definitions(vibevolt_ui PUBLIC _CRT_SECURE_NO_WARNINGS NOMINMAX UNICODE _UNICODE)
  target_compile_options(vibevolt_ui PRIVATE /utf-8 $<$<CONFIG:Release>:/O2 /Oi /Ot /fp:precise>)
else()
  target_compile_options(vibevolt_ui PRIVATE $<$<CONFIG:Release>:-O3>)
endif()

# 4. Headless Blend2D PNG Snapshot Tester (Single-source-of-truth visual verification!)
if(VIBEVOLT_BUILD_SNAPSHOT_TOOL)
  add_executable(vibevolt-ui-snapshot
    tools/ui_snapshot.cpp
  )
  target_link_libraries(vibevolt-ui-snapshot PRIVATE vibevolt_ui)
  add_executable(vibevolt-preset-levels EXCLUDE_FROM_ALL tools/preset_levels.cpp
    src/dsp/SynthsPart1.cpp src/dsp/SynthsPart2.cpp src/dsp/SynthsPart3.cpp src/dsp/SynthV303.cpp
    src/dsp/Drums.cpp src/dsp/MasterFxRack.cpp src/dsp/NativeDspHost.cpp)
  target_include_directories(vibevolt-preset-levels PRIVATE src src/dsp generated)
  if(MSVC)
    target_compile_definitions(vibevolt-preset-levels PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
    target_compile_options(vibevolt-preset-levels PRIVATE /utf-8)
  endif()
  target_link_libraries(vibevolt-preset-levels PRIVATE vibevolt_ui)
  if(WIN32)
    target_link_libraries(vibevolt-preset-levels PRIVATE shell32 ole32 advapi32 user32 comdlg32)
  endif()
  if(WIN32)
    target_link_libraries(vibevolt-ui-snapshot PRIVATE shell32 ole32 advapi32 user32 comdlg32)
  endif()
endif()

# 5. Steinberg VST3 Plugin Target (100% Native C++20 DSP + 100% Native C++20 Blend2D UI)
if(VIBEVOLT_BUILD_VST3)
  FetchContent_Declare(
    vst3sdk
    GIT_REPOSITORY https://github.com/steinbergmedia/vst3sdk.git
    GIT_TAG v3.7.12_build_20
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(vst3sdk)
  # SDK 3.7.12 uses this directory to attach linuxmain.cpp (ModuleEntry).
  # FetchContent exposes the SDK target but leaves the helper variable scoped.
  if(SMTG_LINUX AND NOT public_sdk_SOURCE_DIR)
    set(public_sdk_SOURCE_DIR "${vst3sdk_SOURCE_DIR}/public.sdk")
  endif()

  set(VIBEVOLT_VST3_SOURCES
    src/VibeVoltUIDs.h
    src/VibeVoltEditor.h
    src/VibeVoltPlugin.h
    src/VibeVoltPlugin.cpp
    src/dsp/SynthsPart1.h
    src/dsp/SynthsPart1.cpp
    src/dsp/SynthsPart2.h
    src/dsp/SynthsPart2.cpp
    src/dsp/SynthsPart3.h
    src/dsp/SynthV303.cpp src/dsp/SynthsPart3.cpp
    src/dsp/Drums.h
    src/dsp/Drums.cpp
    src/dsp/MasterFxRack.h
    src/dsp/MasterFxRack.cpp
    src/dsp/NativeDspHost.h
    src/dsp/NativeDspHost.cpp
  )

  if(WIN32)
    list(APPEND VIBEVOLT_VST3_SOURCES src/VibeVoltEditor_win.cpp)
  else()
    list(APPEND VIBEVOLT_VST3_SOURCES src/VibeVoltEditor_stub.cpp)
  endif()

  smtg_add_vst3plugin(VibeVolt ${VIBEVOLT_VST3_SOURCES})

  target_include_directories(VibeVolt PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp
    ${CMAKE_CURRENT_SOURCE_DIR}/generated
  )

  # Preserve /fp:precise (MSVC) and avoid -ffast-math (GCC/Clang) so std::isfinite() NaN guards remain intact!
  if(MSVC)
    target_compile_options(VibeVolt PRIVATE /utf-8 $<$<CONFIG:Release>:/O2 /Oi /Ot /fp:precise>)
  else()
    target_compile_options(VibeVolt PRIVATE $<$<CONFIG:Release>:-O3>)
  endif()

  target_link_libraries(VibeVolt PRIVATE
    sdk
    vibevolt_ui
  )

  if(WIN32)
    target_compile_definitions(VibeVolt PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX UNICODE _UNICODE)
    target_link_libraries(VibeVolt PRIVATE gdi32 user32 shell32 ole32 oleaut32 version advapi32 shlwapi comdlg32)
    # Always place install-vst3.bat right next to built VST3 binaries
    add_custom_command(TARGET VibeVolt POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/install-vst3.bat"
        "$<TARGET_FILE_DIR:VibeVolt>/install-vst3.bat"
      COMMENT "Copying install-vst3.bat next to built VST3 binaries"
    )
  elseif(APPLE)
    target_link_libraries(VibeVolt PRIVATE "-framework Cocoa")
  endif()

  set_target_properties(VibeVolt PROPERTIES
    OUTPUT_NAME "VibeVolt"
  )
endif()

# 6. Native Standalone Desktop App (Windows Win32 + WASAPI / Linux X11 + PulseAudio/ALSA via miniaudio)
if(VIBEVOLT_BUILD_STANDALONE)
  FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 0.11.21
    GIT_SHALLOW TRUE
  )
  FetchContent_GetProperties(miniaudio)
  if(NOT miniaudio_POPULATED)
    FetchContent_Populate(miniaudio)
  endif()

  set(VIBEVOLT_STANDALONE_SOURCES
    standalone/main.cpp
    src/dsp/SynthsPart1.h
    src/dsp/SynthsPart1.cpp
    src/dsp/SynthsPart2.h
    src/dsp/SynthsPart2.cpp
    src/dsp/SynthsPart3.h
    src/dsp/SynthV303.cpp src/dsp/SynthsPart3.cpp
    src/dsp/Drums.h
    src/dsp/Drums.cpp
    src/dsp/MasterFxRack.h
    src/dsp/MasterFxRack.cpp
    src/dsp/NativeDspHost.h
    src/dsp/NativeDspHost.cpp
  )

  if(WIN32)
    add_executable(VibeVoltStandalone WIN32 ${VIBEVOLT_STANDALONE_SOURCES})
  else()
    add_executable(VibeVoltStandalone ${VIBEVOLT_STANDALONE_SOURCES})
  endif()

  target_include_directories(VibeVoltStandalone PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp
    ${CMAKE_CURRENT_SOURCE_DIR}/generated
    ${miniaudio_SOURCE_DIR}
  )

  if(MSVC)
    target_compile_definitions(VibeVoltStandalone PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX UNICODE _UNICODE)
    target_compile_options(VibeVoltStandalone PRIVATE /utf-8 $<$<CONFIG:Release>:/O2 /Oi /Ot /fp:precise>)
  else()
    target_compile_options(VibeVoltStandalone PRIVATE $<$<CONFIG:Release>:-O3>)
  endif()

  target_link_libraries(VibeVoltStandalone PRIVATE vibevolt_ui)

  if(WIN32)
    target_link_libraries(VibeVoltStandalone PRIVATE gdi32 user32 shell32 ole32 oleaut32 version advapi32 shlwapi comdlg32)
  elseif(UNIX AND NOT APPLE)
    find_package(X11 REQUIRED)
    target_include_directories(VibeVoltStandalone PRIVATE ${X11_INCLUDE_DIR})
    target_link_libraries(VibeVoltStandalone PRIVATE ${X11_LIBRARIES} pthread dl m)
  endif()

  set_target_properties(VibeVoltStandalone PROPERTIES
    OUTPUT_NAME "VibeVolt"
  )
endif()

option(VIBEVOLT_BUILD_MACRO_TESTS "Build native macro ownership regression tests" OFF)
if(VIBEVOLT_BUILD_MACRO_TESTS)
  enable_testing()
  add_executable(vibevolt-macro-tests tests/macro_ownership.cpp tests/rhythm_tools.cpp tests/delay_response.cpp
    src/dsp/NativeDspHost.cpp src/dsp/SynthsPart1.cpp src/dsp/SynthsPart2.cpp
    src/dsp/SynthV303.cpp src/dsp/SynthsPart3.cpp src/dsp/Drums.cpp src/dsp/MasterFxRack.cpp)
  target_link_libraries(vibevolt-macro-tests PRIVATE vibevolt_ui)
  if(WIN32)
    target_link_libraries(vibevolt-macro-tests PRIVATE shell32 ole32 advapi32 user32 comdlg32)
  endif()
  add_test(NAME macro-ownership COMMAND vibevolt-macro-tests)
  add_test(NAME calibrator COMMAND vibevolt-macro-tests --calibrator)
  add_test(NAME acid COMMAND vibevolt-macro-tests --acid)
  add_test(NAME rhythm-tools COMMAND vibevolt-macro-tests --rhythm)
  add_test(NAME delay-response COMMAND vibevolt-macro-tests --delay)
  add_test(NAME external-input COMMAND vibevolt-macro-tests --extin)
endif()
