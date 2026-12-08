cmake_minimum_required(VERSION 3.25)
project(MdaRetroRack VERSION 0.1.0 LANGUAGES C CXX)

include(CTest)
option(MDA_BUILD_PLUGIN "Compile the 125A MDA RetroRack JUCE VST3" OFF)
option(MDA_BUILD_HOST_TESTS "Build the standalone VST3 API test host" OFF)
set(MDA_JUCE_SOURCE "" CACHE PATH "Local checkout of pinned JUCE")
set(MDA_BRANDING_SOURCE "" CACHE PATH "Local checkout of pinned 125A Branding")
set(MDA_PUBLIC_LOGO_SOURCE "" CACHE PATH "Pinned public Chopperator checkout containing byte-identical master logo")
set(MDA_KNOBS_SOURCE "" CACHE PATH "Pinned approved 125A Knob Designer asset checkout")

function(mda_strict_arithmetic target)
    target_compile_features("${target}" PUBLIC cxx_std_20)
    if(MSVC)
        target_compile_options("${target}" PRIVATE /fp:strict)
    else()
        target_compile_options("${target}" PRIVATE -fno-fast-math -ffp-contract=off)
    endif()
endfunction()

if(BUILD_TESTING)
    add_executable(probe_leslie_scalar_math EXCLUDE_FROM_ALL research/portable-pilot/probe_leslie_scalar_math.cpp)
    mda_strict_arithmetic(probe_leslie_scalar_math)
    add_executable(probe_original_looplex EXCLUDE_FROM_ALL tests/probe_original_looplex.cpp)
    mda_strict_arithmetic(probe_original_looplex)
    add_executable(probe_original_rack EXCLUDE_FROM_ALL tests/probe_original_rack.cpp)
    mda_strict_arithmetic(probe_original_rack)
    if(MSVC)
        target_link_options(probe_original_rack PRIVATE /STACK:33554432)
    endif()
    file(GLOB suite CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_*.cpp")
    # Retain previously standalone independent self-audit tests in every regression.
    list(APPEND suite "${CMAKE_CURRENT_SOURCE_DIR}/tests/audit_curve_exhaustive.cpp"
                      "${CMAKE_CURRENT_SOURCE_DIR}/tests/audit_rez_stationary.cpp")
    foreach(source IN LISTS suite)
        get_filename_component(name "${source}" NAME_WE)
        add_executable("${name}" "${source}")
        mda_strict_arithmetic("${name}")
        if(MSVC)
            target_link_options("${name}" PRIVATE /STACK:33554432)
        endif()
        add_test(NAME "${name}" COMMAND "${name}")
    endforeach()
endif()

if(MDA_BUILD_PLUGIN)
    if(NOT WIN32 AND NOT MDA_LOCAL_HOST_FIXTURE)
        message(FATAL_ERROR "The distributable target is Windows x64. Use MDA_LOCAL_HOST_FIXTURE=ON for a local ABI test build.")
    endif()
    if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR "MDA RetroRack requires Windows x64.")
    endif()

    find_package(Git REQUIRED)
    function(mda_require_pin directory commit)
        execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${directory}" rev-parse HEAD
                        RESULT_VARIABLE status OUTPUT_VARIABLE head OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(NOT status EQUAL 0 OR NOT head STREQUAL commit)
            message(FATAL_ERROR "Expected checkout ${commit} at ${directory}, got ${head}")
        endif()
        # The wrapper generator reads the actual dependency working tree.
        # A matching HEAD alone does not establish source identity.
        execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${directory}"
                                status --porcelain --untracked-files=normal --ignore-submodules=none
                        RESULT_VARIABLE dirty_status OUTPUT_VARIABLE dirty
                        OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(NOT dirty_status EQUAL 0 OR NOT dirty STREQUAL "")
            message(FATAL_ERROR "Dependency checkout must be clean: ${directory}\n${dirty}")
        endif()
    endfunction()
    mda_require_pin("${MDA_JUCE_SOURCE}" dabd5ad13cd869cba41046947fffc8e5ce5cd662)
    add_subdirectory("${MDA_JUCE_SOURCE}" juce EXCLUDE_FROM_ALL)
    include(src/plugin/PatchVst3.cmake)
    mda_patch_vst3()
    juce_add_plugin(MdaRetroRack
        COMPANY_NAME "125A Systems"
        BUNDLE_ID "com.125a.mda-retrorack"
        PLUGIN_MANUFACTURER_CODE A125
        PLUGIN_CODE MdRk
        PRODUCT_NAME "125A MDA RetroRack"
        FORMATS VST3
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        VST3_CATEGORIES Fx
        VST3_AUTO_MANIFEST TRUE
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(MdaRetroRack PRIVATE src/plugin/Processor.cpp src/plugin/Editor.cpp)
    target_compile_definitions(MdaRetroRack PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(MdaRetroRack PRIVATE
        juce::juce_audio_processors juce::juce_gui_basics)
    # The public, already-published copy must be byte-identical to the
    # authoritative Branding master. Never expose the private checkout in CI.
    if(MDA_BRANDING_SOURCE)
        mda_require_pin("${MDA_BRANDING_SOURCE}" 20c4d9d2a3b37e6a8d17e693ed76d9351203c288)
        set(logo "${MDA_BRANDING_SOURCE}/125A_Logo_Master_FINAL.svg")
    elseif(MDA_PUBLIC_LOGO_SOURCE)
        mda_require_pin("${MDA_PUBLIC_LOGO_SOURCE}" 67a31cce288c988878f0649b09d1e41ef0e3bf15)
        set(logo "${MDA_PUBLIC_LOGO_SOURCE}/resources/125A_Logo_Master_FINAL.svg")
    else()
        message(FATAL_ERROR "The authoritative 125A logo is required for every MDA plugin build")
    endif()
    file(SHA256 "${logo}" logo_hash)
    if(NOT logo_hash STREQUAL "54984ddaea38043e1449b2e5a8e80351ed73e66d922533814701b98b8fc3bc39")
        message(FATAL_ERROR "Authoritative logo SHA-256 mismatch: ${logo_hash}")
    endif()
    mda_require_pin("${MDA_KNOBS_SOURCE}" c09cff5d958969eb025fe09255173e65103deae9)
    set(asset_dir "${CMAKE_CURRENT_BINARY_DIR}/mda-visual-assets")
    file(MAKE_DIRECTORY "${asset_dir}")
    configure_file("${logo}" "${asset_dir}/mda_logo.svg" COPYONLY)
    set(asset_files "${asset_dir}/mda_logo.svg")
    function(mda_knob_asset pixels scale expected_blob)
        set(source "${MDA_KNOBS_SOURCE}/assets/mixengine/knobs/125A_MixEngine_Analog_S_${pixels}px_${scale}pct_128f.png")
        execute_process(COMMAND "${GIT_EXECUTABLE}" hash-object "${source}"
                        RESULT_VARIABLE status OUTPUT_VARIABLE blob OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(NOT status EQUAL 0 OR NOT blob STREQUAL expected_blob)
            message(FATAL_ERROR "Approved knob asset mismatch: ${source}")
        endif()
        set(dest "${asset_dir}/mda_knob_${scale}.png")
        configure_file("${source}" "${dest}" COPYONLY)
        set(asset_files "${asset_files};${dest}" PARENT_SCOPE)
    endfunction()
    mda_knob_asset(64 100 f273d308cc71616ad6c006293ad8e965afd0ed5c)
    mda_knob_asset(96 150 72b60d2e088d0bb3966143ebde1bbc2230e1232d)
    mda_knob_asset(128 200 f228c6187aef44ab328a91eede7329e15d9c8372)
    mda_knob_asset(192 300 697a2e1ddd730227de91b6da9c0280088a510974)
    juce_add_binary_data(MdaVisualAssets HEADER_NAME MdaVisualAssets.h
        NAMESPACE MdaVisualAssets SOURCES ${asset_files})
    target_link_libraries(MdaRetroRack PRIVATE MdaVisualAssets)
    set(resources "$<TARGET_FILE_DIR:MdaRetroRack_VST3>/../Resources")
    add_custom_command(TARGET MdaRetroRack_VST3 POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${resources}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${logo}" "${resources}"
        VERBATIM)
    mda_strict_arithmetic(MdaRetroRack)
    if(MDA_BUILD_GUI_AUDIT)
        # Audit-only executable: actual editor and processor shared code.
        add_executable(mda_gui_audit tests/audit_gui_controls.cpp)
        target_link_libraries(mda_gui_audit PRIVATE MdaRetroRack juce::juce_audio_processors juce::juce_gui_basics)
        mda_strict_arithmetic(mda_gui_audit)
        add_executable(mda_audit_all_kernels tests/audit_all_kernels_poison.cpp)
        add_executable(mda_audit_beatbox_finite tests/audit_beatbox_finite.cpp)
        foreach(audit_target IN ITEMS mda_audit_all_kernels mda_audit_beatbox_finite)
            mda_strict_arithmetic(${audit_target})
            if(MSVC)
                target_link_options(${audit_target} PRIVATE /STACK:33554432)
            endif()
        endforeach()
    endif()
    if(MDA_BUILD_HOST_TESTS)
        add_executable(mda_vst3_host tests/vst3_host.cpp)
        target_include_directories(mda_vst3_host PRIVATE
            "${MDA_JUCE_SOURCE}/modules/juce_audio_processors_headless/format_types/VST3_SDK")
        mda_strict_arithmetic(mda_vst3_host)
        if(NOT WIN32)
            find_package(X11 REQUIRED)
            target_link_libraries(mda_vst3_host PRIVATE ${CMAKE_DL_LIBS} X11::X11)
        endif()
    endif()
endif()
