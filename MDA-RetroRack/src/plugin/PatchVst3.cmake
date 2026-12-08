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
            using mda_rack::project_stream::StreamStatus;
            using mda_rack::project_stream::Transfer;
            std::vector<std::uint8_t> bytes;
            const auto read = [state] (std::uint8_t* dest, std::int32_t capacity) -> Transfer
            {
                Steinberg::int32 count = 0;
                const auto result = state->read (dest, capacity, &count);
                return { result == kResultTrue ? StreamStatus::ok : result == kResultFalse ? StreamStatus::eof : StreamStatus::error, count };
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
            using mda_rack::project_stream::StreamStatus;
            using mda_rack::project_stream::Transfer;
            const auto write = [state] (const std::uint8_t* src, std::int32_t size) -> Transfer
            {
                Steinberg::int32 written = 0;
                const auto result = state->write (const_cast<std::uint8_t*> (src), size, &written);
                return { result == kResultTrue ? StreamStatus::ok : StreamStatus::error, written };
            };
            const std::span<const std::uint8_t> bytes (static_cast<const std::uint8_t*> (project.getData()), project.getSize());
            return mda_rack::project_stream::writeAll (write, bytes, mda_rack::plugin::maximumProjectBytes) ? kResultTrue : kResultFalse;
        }
        MemoryBlock mem;
        getStateInformation (mem);]=])

    # The SDK base controller ignores Param::setNormalized's bool result.
    # Route public stopped-controller writes through MDA's explicit result,
    # before modifying the controller cache. Playback still uses queues.
    replace_exact([=[                if (! owner.vst3IsPlaying)
                    setValueAndNotifyIfChanged (param, (float) v);]=]
[=[                if (! owner.vst3IsPlaying
                    && dynamic_cast<mda_rack::plugin::Processor*> (owner.getPluginInstance()) == nullptr)
                    setValueAndNotifyIfChanged (param, (float) v);]=])

    replace_exact([=[    tresult PLUGIN_API setComponentState (IBStream*) override]=]
[=[    tresult PLUGIN_API setParamNormalized (Vst::ParamID id, Vst::ParamValue value) override
    {
        if (auto* mda = dynamic_cast<mda_rack::plugin::Processor*> (getPluginInstance()))
        {
            if (! std::isfinite (value) || value < 0.0 || value > 1.0)
                return kResultFalse;
            auto* param = audioProcessor->getParamForVSTParamID (id);
            if (param == nullptr)
                return kResultFalse;
            const auto lane = param->getParameterIndex();
            if (lane < 0 || lane >= static_cast<int> (mda_rack::plugin::parameterCount)
                || &mda->parameter (static_cast<unsigned> (lane)) != param)
                return kResultFalse;
            if (! vst3IsPlaying)
            {
                const ScopedValueSetter<bool> flag (inParameterChangedCallback, true);
                if (! mda->editParameter (static_cast<unsigned> (lane), mda->parameterEpoch(), (float) value))
                    return kResultFalse;
            }
            return EditController::setParamNormalized (id, value);
        }
        return EditController::setParamNormalized (id, value);
    }

    tresult PLUGIN_API setComponentState (IBStream*) override]=])

    replace_exact([=[            auto* pluginInstance = getPluginInstance();

            for (auto vstParamId : audioProcessor->getParamIDs())
            {]=]
[=[            auto* pluginInstance = getPluginInstance();
            auto* mda = dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance);
            std::array<float, mda_rack::plugin::parameterCount> snapshot {};
            if (mda != nullptr && ! mda->copyParameterValues (snapshot))
                return kResultFalse;

            for (auto vstParamId : audioProcessor->getParamIDs())
            {
                if (mda != nullptr)
                {
                    auto* param = audioProcessor->getParamForVSTParamID (vstParamId);
                    if (param == nullptr)
                        return kResultFalse;
                    const auto lane = param->getParameterIndex();
                    if (lane < 0 || lane >= static_cast<int> (snapshot.size()))
                        return kResultFalse;
                    EditController::setParamNormalized (vstParamId, snapshot[static_cast<unsigned> (lane)]);
                    continue;
                }]=])

    # Optional ProcessContext is not an implicit STOP. A rejected queue must
    # not publish transport either. MDA does not consume JUCE's playhead in DSP.
    replace_exact([=[        if (data.processContext != nullptr)
        {
            processContext = *data.processContext;

            if (juceVST3EditController != nullptr)
                juceVST3EditController->vst3IsPlaying = (processContext.state & Vst::ProcessContext::kPlaying) != 0;
        }
        else
        {
            zerostruct (processContext);

            if (juceVST3EditController != nullptr)
                juceVST3EditController->vst3IsPlaying = false;
        }]=]
[=[        if (dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance) == nullptr)
        {
            if (data.processContext != nullptr)
            {
                processContext = *data.processContext;
    
                if (juceVST3EditController != nullptr)
                    juceVST3EditController->vst3IsPlaying = (processContext.state & Vst::ProcessContext::kPlaying) != 0;
            }
            else
            {
                zerostruct (processContext);
    
                if (juceVST3EditController != nullptr)
                    juceVST3EditController->vst3IsPlaying = false;
            }
        }
        // MDA publishes transport only after accepting the entire callback.]=])

    # Retain JUCE's bus remapper and lifecycle, but use MDA's sample-local
    # timeline rather than stock last-point delivery for MDA parameters.
    replace_exact([=[        if (data.inputParameterChanges != nullptr)
            processParameterChanges (*data.inputParameterChanges);]=]
[=[        if (data.inputParameterChanges != nullptr && dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance) == nullptr)
            processParameterChanges (*data.inputParameterChanges);]=])

    replace_exact([=[        if (data.numSamples != 0 || data.numInputs != 0 || data.numOutputs != 0)
        {
            if      (processSetup.symbolicSampleSize == Vst::kSample32) processAudio<float>  (data);]=]
[=[        if (auto* mda = dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance); mda != nullptr && data.inputParameterChanges != nullptr)
        {
            mda_rack::plugin::Processor::HostBlock block (*mda, data.numSamples);
            if (! block)
                return kResultFalse;
            const auto count = data.inputParameterChanges->getParameterCount();
            if (count < 0 || count > static_cast<Steinberg::int32> (mda_rack::plugin::parameterCount))
                return kResultFalse;
            for (Steinberg::int32 i = 0; i < count; ++i)
            {
                auto* queue = data.inputParameterChanges->getParameterData (i);
                if (queue == nullptr)
                    return kResultFalse;
                auto* param = comPluginInstance->getParamForVSTParamID (queue->getParameterId());
                if (param == nullptr)
                    continue; // Preserve stock JUCE's treatment of unknown IDs.
                const auto lane = param->getParameterIndex();
                if (lane < 0 || lane >= static_cast<int> (mda_rack::plugin::parameterCount)
                    || &mda->parameter (static_cast<unsigned> (lane)) != param)
                    return kResultFalse;
                const mda_rack::automation::QueueReader reader { queue,
                    [] (void* object, int index, mda_rack::automation::Point& point) noexcept
                    {
                        Steinberg::int32 offset = 0;
                        Vst::ParamValue value = 0;
                        const auto result = static_cast<Vst::IParamValueQueue*> (object)->getPoint (index, offset, value);
                        point = { offset, value };
                        return result == kResultTrue;
                    } };
                if (! block.addQueue (static_cast<unsigned> (lane), reader, queue->getPointCount()))
                    return kResultFalse;
            }
            const InParameterChangedCallbackSetter scopedSetter { inParameterChangedCallback };
            if (data.numSamples == 0 && data.numInputs == 0 && data.numOutputs == 0)
            {
                if (! block.run (nullptr))
                    return kResultFalse;
            }
            else
            {
                if (processSetup.symbolicSampleSize != Vst::kSample32)
                    return kResultFalse;
                ClientRemappedBuffer<float> remappedBuffer { bufferMapper, data };
                auto& buffer = remappedBuffer.buffer;
                pluginInstance->setNonRealtime (data.processMode == Vst::kOffline);
                const auto suspended = pluginInstance->isSuspended();
                if (suspended)
                    buffer.clear();
                if (! block.run (suspended ? nullptr : &buffer))
                    return kResultFalse;
            }
        }
        else if (data.numSamples != 0 || data.numInputs != 0 || data.numOutputs != 0)
        {
            if      (processSetup.symbolicSampleSize == Vst::kSample32) processAudio<float>  (data);]=])

    # The last kPlaying callback is not the current stopped lifecycle state.
    replace_exact([=[    tresult PLUGIN_API setProcessing (TBool state) override
    {
        if (! state)
            getPluginInstance().reset();]=]
[=[    tresult PLUGIN_API setProcessing (TBool state) override
    {
        if (! state)
        {
            if (juceVST3EditController != nullptr)
                juceVST3EditController->vst3IsPlaying = false;
            getPluginInstance().reset();
        }]=])
    replace_exact([=[        const auto willBeActive = (state != 0);

        active = false;]=]
[=[        const auto willBeActive = (state != 0);
        if (! willBeActive && juceVST3EditController != nullptr)
            juceVST3EditController->vst3IsPlaying = false;

        active = false;]=])

    # A void JUCE prepareToPlay cannot communicate a failed graph rebuild.
    # The VST3 adapter must not advertise activation after preparation fails.
    replace_exact([=[        const auto willBeActive = (state != 0);]=]
[=[        auto willBeActive = (state != 0);]=])
    replace_exact([=[            preparePlugin (sampleRate, bufferSize, CallPrepareToPlay::yes);]=]
[=[            try
            {
                preparePlugin (sampleRate, bufferSize, CallPrepareToPlay::yes);
            }
            catch (const std::bad_alloc&)
            {
                getPluginInstance().releaseResources();
                willBeActive = false;
                return kResultFalse;
            }
            if (auto* mda = dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance);
                mda != nullptr && ! mda->readyForAudio())
            {
                willBeActive = false;
                return kResultFalse;
            }]=])

    # Reject nonempty audio while inactive/unprepared, before buffer mapping
    # or automation publication. Zero-sample parameter flush remains valid.
    replace_exact([=[        if ((processSetup.symbolicSampleSize == Vst::kSample64) != pluginInstance->isUsingDoublePrecision())]=]
[=[        if (auto* mda = dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance);
            mda != nullptr && (data.numSamples < 0 || (data.numSamples > 0 && ! mda->readyForAudio())))
            return kResultFalse;
        if ((processSetup.symbolicSampleSize == Vst::kSample64) != pluginInstance->isUsingDoublePrecision())]=])

    # Retain JUCE's suspension mutual exclusion, but never wait in audio.
    # Take the single try-lock before touching host queues, mapper, or state;
    # release it before the outgoing host notification callbacks.
    replace_exact([=[        if (pluginInstance == nullptr)
            return kResultFalse;

        if (auto* mda = dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance);]=]
[=[        if (pluginInstance == nullptr)
            return kResultFalse;

        // JUCE CriticalSection is recursive on the same thread. A separate
        // per-instance owner covers both audio paths, including zero-frame
        // flush and outgoing host callbacks, until process() actually returns.
        std::optional<mda_rack::AudioCallbackOwner::Guard> mdaProcessOwner;
        if (auto* owner = dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance))
        {
            mdaProcessOwner.emplace (owner->callbackOwnership());
            if (! *mdaProcessOwner)
                return kResultFalse;
        }
        std::optional<ScopedTryLock> mdaCallbackLock;
        mdaCallbackLock.emplace (pluginInstance->getCallbackLock());
        if (! mdaCallbackLock->isLocked())
            return kResultFalse;

        if (auto* mda = dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance);]=])
    replace_exact([=[            const ScopedLock sl (pluginInstance->getCallbackLock());

            pluginInstance->setNonRealtime]=]
[=[            // Already held by the nonwaiting entry guard in process().
            pluginInstance->setNonRealtime]=])
    replace_exact([=[        if (auto* changes = data.outputParameterChanges)]=]
[=[        if (dynamic_cast<mda_rack::plugin::Processor*> (pluginInstance) != nullptr && data.processContext != nullptr)
        {
            processContext = *data.processContext;
            if (juceVST3EditController != nullptr)
                juceVST3EditController->vst3IsPlaying = (processContext.state & Vst::ProcessContext::kPlaying) != 0;
        }
        mdaCallbackLock.reset();
        if (auto* changes = data.outputParameterChanges)]=])

    # The FL Studio lifecycle guard may still wait on the control thread,
    # but process() must never wait for activation/bus reconfiguration.
    replace_exact([=[    tresult PLUGIN_API process (Vst::ProcessData& data) override
    {
        const FLStudioDIYSpecificationEnforcementLock lock (flStudioDIYSpecificationEnforcementMutex);]=]
[=[    tresult PLUGIN_API process (Vst::ProcessData& data) override
    {
        const FLStudioDIYSpecificationEnforcementLock lock (flStudioDIYSpecificationEnforcementMutex, true);
        if (! lock.acquired())
            return kResultFalse;]=])
    replace_exact([=[        explicit FLStudioDIYSpecificationEnforcementLock (CriticalSection& mutex)
        {
            static const auto lockRequired = PluginHostType().isFruityLoops();

            if (lockRequired)
                lock.emplace (mutex);
        }

    private:
        std::optional<ScopedLock> lock;]=]
[=[        explicit FLStudioDIYSpecificationEnforcementLock (CriticalSection& mutex, bool nonwaiting = false)
        {
            static const auto lockRequired = PluginHostType().isFruityLoops();

            if (lockRequired)
            {
                if (nonwaiting)
                    tryLock.emplace (mutex);
                else
                    lock.emplace (mutex);
            }
        }

        bool acquired() const noexcept { return ! tryLock || tryLock->isLocked(); }

    private:
        std::optional<ScopedLock> lock;
        std::optional<ScopedTryLock> tryLock;]=])

    # Reject unsupported rates before JUCE updates setup, precision or processor state.
    replace_exact([=[        ScopedInSetupProcessingSetter inSetupProcessingSetter (juceVST3EditController.get());]=]
[=[        if (! std::isfinite (newSetup.sampleRate) || newSetup.sampleRate < 44100.0 || newSetup.sampleRate > 96000.0
            || newSetup.maxSamplesPerBlock < 0
            || (newSetup.processMode != Vst::kRealtime && newSetup.processMode != Vst::kPrefetch && newSetup.processMode != Vst::kOffline))
            return kResultFalse;

        ScopedInSetupProcessingSetter inSetupProcessingSetter (juceVST3EditController.get());]=])

    replace_exact([=[#include <juce_audio_plugin_client/VST3/juce_VST3ModuleInfo.h>]=]
        [=[#include <juce_audio_plugin_client/VST3/juce_VST3ModuleInfo.h>
#include "MdaRackProcessorForWrapper.hpp"
#include "MdaProjectStreamForWrapper.hpp"]=])
    # Scope factory boundary hardening to the generated product wrapper.
    # Do not edit the clean pinned checkout or the standalone manifest helper.
    set(wrapper_source "${source}")
    file(READ "${MDA_JUCE_SOURCE}/modules/juce_audio_plugin_client/VST3/juce_VST3ModuleInfo.h" source)
    replace_exact([=[        if (info == nullptr)
        {
            jassertfalse;
            return Steinberg::kInvalidArgument;
        }]=]
[=[        if (info == nullptr || index < 0 || static_cast<size_t> (index) >= getClassEntries().size)
            return Steinberg::kInvalidArgument;]=])
    replace_exact([=[        *obj = nullptr;

        Steinberg::TUID tuid;]=]
[=[        if (obj == nullptr)
            return Steinberg::kInvalidArgument;
        *obj = nullptr;
        if (cid == nullptr || sourceIid == nullptr)
            return Steinberg::kInvalidArgument;

        Steinberg::TUID tuid;]=])
    replace_exact([=[        if (cid == nullptr || sourceIid == nullptr || ! sourceFuid.isValid())]=]
[=[        if (! sourceFuid.isValid())]=])
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/MdaVst3ModuleInfo.hpp" "${source}")
    set(source "${wrapper_source}")
    replace_exact([=[#include <juce_audio_plugin_client/VST3/juce_VST3ModuleInfo.h>]=]
                  [=[#include "MdaVst3ModuleInfo.hpp"]=])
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
