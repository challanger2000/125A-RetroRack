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
[=[        FUnknownPtr<IBStream> stateRefHolder (state); // just in case the caller hasn't properly ref-counted the stream object
        if (auto* mda = dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance))
        {
            if (state->seek (0, IBStream::kIBSeekSet, nullptr) != kResultTrue)
                return kResultFalse;
            std::array<char, mda_rack::plugin::maximumProjectBytes + 1> bytes;
            size_t used = 0;
            while (used < bytes.size())
            {
                const auto capacity = static_cast<Steinberg::int32> (bytes.size() - used);
                Steinberg::int32 read = 0;
                const auto result = state->read (bytes.data() + used, capacity, &read);
                if (read < 0 || read > capacity || (result != kResultTrue && (result != kResultFalse || read != 0)))
                    return kResultFalse;
                if (read == 0)
                    return mda->restoreProjectState (bytes.data(), static_cast<int> (used)) ? kResultTrue : kResultFalse;
                used += static_cast<size_t> (read);
            }
            return kResultFalse;
        }]=])

    replace_exact([=[        MemoryBlock mem;
        getStateInformation (mem);]=]
[=[        if (auto* mda = dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance))
        {
            MemoryBlock project;
            mda->getStateInformation (project);
            Steinberg::int32 written = 0;
            const auto size = static_cast<Steinberg::int32> (project.getSize());
            const auto status = state->write (project.getData(), size, &written);
            return size > 0 && status == kResultTrue && written == size ? kResultTrue : kResultFalse;
        }
        MemoryBlock mem;
        getStateInformation (mem);]=])

    # Reject unsupported rates before JUCE updates setup, precision or processor state.
    replace_exact([=[        ScopedInSetupProcessingSetter inSetupProcessingSetter (juceVST3EditController.get());]=]
[=[        if (! std::isfinite (newSetup.sampleRate) || newSetup.sampleRate < 44100.0 || newSetup.sampleRate > 96000.0)
            return kResultFalse;

        ScopedInSetupProcessingSetter inSetupProcessingSetter (juceVST3EditController.get());]=])

    replace_exact([=[#include <juce_audio_plugin_client/VST3/juce_VST3ModuleInfo.h>]=]
        [=[#include <juce_audio_plugin_client/VST3/juce_VST3ModuleInfo.h>
#include "MdaRackProcessorForWrapper.hpp"]=])
    set(generated "${CMAKE_CURRENT_BINARY_DIR}/MdaVst3Wrapper.cpp")
    string(REPLACE "MdaRackProcessorForWrapper.hpp" "${CMAKE_CURRENT_SOURCE_DIR}/src/plugin/Processor.hpp" source "${source}")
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
