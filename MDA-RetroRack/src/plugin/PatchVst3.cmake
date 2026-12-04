# The pinned JUCE wrapper's AudioProcessor::setStateInformation is void.
# Propagate MDA's transactional result at the actual VST3 stream boundary.
function(mda_patch_vst3)
    set(upstream "${MDA_JUCE_SOURCE}/modules/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp")
    file(READ "${upstream}" source)
    function(replace_exact project_before project_after)
        string(FIND "${source}" "${project_before}" first)
        string(FIND "${source}" "${project_before}" last REVERSE)
        if(first LESS 0 OR NOT first EQUAL last)
            message(FATAL_ERROR "Unexpected pinned JUCE VST3 state code")
        endif()
        string(REPLACE "${project_before}" "${project_after}" source "${source}")
        set(source "${source}" PARENT_SCOPE)
    endfunction()

    replace_exact([=[        FUnknownPtr<IBStream> stateRefHolder (state); // just in case the caller hasn't properly ref-counted the stream object]=]
[=[        if (auto* mda = dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance))
        {
            // Reserve before QueryInterface/AddRef, seek or read can reenter.
            const auto ticket = mda->beginProjectRecall();
            if (ticket == 0)
                return kResultFalse;
            FUnknownPtr<IBStream> stateRefHolder (state);
            if (state->seek (0, IBStream::kIBSeekSet, nullptr) != kResultTrue)
                return kResultFalse;
            using mda_rack::project_stream::Status;
            using mda_rack::project_stream::Transfer;
            std::vector<std::uint8_t> bytes;
            const auto read = [state] (std::uint8_t* dest, std::int32_t capacity) -> Transfer
            {
                Steinberg::int32 count = 0;
                const auto result = state->read (dest, capacity, &count);
                return { result == kResultTrue ? Status::ok : result == kResultFalse ? Status::eof : Status::error, count };
            };
            if (! mda_rack::project_stream::readAll (read, mda_rack::plugin::maximumProjectBytes, bytes))
                return kResultFalse;
            return mda->restoreProjectState (bytes.data(), static_cast<int> (bytes.size()), ticket) ? kResultTrue : kResultFalse;
        }
        FUnknownPtr<IBStream> stateRefHolder (state); // just in case the caller hasn't properly ref-counted the stream object]=])

    replace_exact([=[        MemoryBlock mem;
        getStateInformation (mem);]=]
[=[        if (auto* mda = dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance))
        {
            MemoryBlock project;
            if (! mda->saveProjectState (project))
                return kResultFalse;
            using mda_rack::project_stream::Status;
            using mda_rack::project_stream::Transfer;
            const auto write = [state] (const std::uint8_t* src, std::int32_t size) -> Transfer
            {
                Steinberg::int32 written = 0;
                const auto result = state->write (const_cast<std::uint8_t*> (src), size, &written);
                return { result == kResultTrue ? Status::ok : Status::error, written };
            };
            const std::span<const std::uint8_t> bytes (static_cast<const std::uint8_t*> (project.getData()), project.getSize());
            return mda_rack::project_stream::writeAll (write, bytes, mda_rack::plugin::maximumProjectBytes) ? kResultTrue : kResultFalse;
        }
        MemoryBlock mem;
        getStateInformation (mem);]=])

    # Bracket the complete host queue group, before any queue callback,
    # including zero-frame flush. A partial group must not become a state.
    replace_exact([=[        if (data.inputParameterChanges != nullptr)
            processParameterChanges (*data.inputParameterChanges);]=]
[=[        if (data.inputParameterChanges != nullptr)
        {
            if (auto* mda = dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance))
            {
                auto group = mda->beginHostParameterGroup();
                if (! group)
                    return kResultFalse;
                processParameterChanges (*data.inputParameterChanges);
            }
            else
                processParameterChanges (*data.inputParameterChanges);
        }]=])

    # Reject unsupported rates before JUCE updates setup, precision or processor state.
    replace_exact([=[        ScopedInSetupProcessingSetter inSetupProcessingSetter (juceVST3EditController.get());]=]
[=[        if (! std::isfinite (newSetup.sampleRate) || newSetup.sampleRate < 44100.0 || newSetup.sampleRate > 96000.0)
            return kResultFalse;

        ScopedInSetupProcessingSetter inSetupProcessingSetter (juceVST3EditController.get());]=])

    replace_exact([=[#include <juce_audio_plugin_client/VST3/juce_VST3ModuleInfo.h>]=]
        [=[#include <juce_audio_plugin_client/VST3/juce_VST3ModuleInfo.h>
#include "MdaRackProcessorForWrapper.hpp"
#include "MdaProjectStreamForWrapper.hpp"]=])
    set(generated "${CMAKE_CURRENT_BINARY_DIR}/MdaVst3Wrapper.cpp")
    string(REPLACE "MdaRackProcessorForWrapper.hpp" "${CMAKE_CURRENT_SOURCE_DIR}/src/plugin/Processor.hpp" source "${source}")
    string(REPLACE "MdaProjectStreamForWrapper.hpp" "${CMAKE_CURRENT_SOURCE_DIR}/src/ProjectStream.hpp" source "${source}")
    file(WRITE "${generated}" "${source}")
    get_target_property(sources juce_audio_plugin_client_VST3 INTERFACE_SOURCES)
    list(FIND sources "${upstream}" index)
    if(index LESS 0)
        message(FATAL_ERROR "Pinned VST3 wrapper absent from JUCE target")
    endif()
    list(REMOVE_AT sources ${index})
    list(APPEND sources "${generated}")
    set_property(TARGET juce_audio_plugin_client_VST3 PROPERTY INTERFACE_SOURCES "${sources}")
endfunction()
