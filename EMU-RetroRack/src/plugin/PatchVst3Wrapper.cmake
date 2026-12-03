# Generate a narrow, product-specific adaptation from the exact pinned JUCE
# wrapper. Keep the dependency checkout clean; never silently patch a new JUCE
# revision. Original license header and all other wrapper code stay intact.
set(retro_wrapper_rel "modules/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp")
set(retro_wrapper "${RETRO_JUCE_DIR}/${retro_wrapper_rel}")
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${RETRO_JUCE_DIR}" rev-parse "HEAD:${retro_wrapper_rel}"
  OUTPUT_VARIABLE retro_wrapper_blob OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE retro_wrapper_rc)
if(NOT retro_wrapper_rc EQUAL 0 OR NOT retro_wrapper_blob STREQUAL "40d8a747328b09dfea5b032de27774c0a5f5af2a")
  message(FATAL_ERROR "Pinned VST3 wrapper source mismatch")
endif()
file(READ "${retro_wrapper}" retro_source)
string(REPLACE "\r\n" "\n" retro_source "${retro_source}")
function(retro_replace_once old replacement)
  string(FIND "${retro_source}" "${old}" first)
  if(first EQUAL -1)
    message(FATAL_ERROR "VST3 patch anchor missing: ${old}")
  endif()
  string(LENGTH "${old}" old_length)
  math(EXPR after "${first}+${old_length}")
  string(SUBSTRING "${retro_source}" ${after} -1 rest)
  string(FIND "${rest}" "${old}" second)
  if(NOT second EQUAL -1)
    message(FATAL_ERROR "VST3 patch anchor ambiguous: ${old}")
  endif()
  string(REPLACE "${old}" "${replacement}" retro_source "${retro_source}")
  set(retro_source "${retro_source}" PARENT_SCOPE)
endfunction()
retro_replace_once([=[#include <juce_audio_plugin_client/VST3/juce_VST3ModuleInfo.h>]=]
[=[#include <juce_audio_plugin_client/VST3/juce_VST3ModuleInfo.h>
#include "RetroVst3AutomationBridge.hpp"]=])
retro_replace_once([=[void processParameterChanges (Vst::IParameterChanges& paramChanges)]=]
[=[void processParameterChanges (Vst::IParameterChanges& paramChanges, retrorack::plugin::Processor* retroProcessor)]=])
retro_replace_once([=[        const auto numParamsChanged = paramChanges.getParameterCount();]=]
[=[        const auto numParamsChanged = paramChanges.getParameterCount();
        if (retroProcessor != nullptr)
        {
            const bool valid = retrorack::Vst3InputContract::queues (numParamsChanged, [&] (int index) noexcept
            {
                auto* queue = paramChanges.getParameterData (index);
                if (queue == nullptr) return false;
                auto* param = comPluginInstance->getParamForVSTParamID (queue->getParameterId());
                return param != nullptr && retrorack::plugin::acceptTimedQueue (*retroProcessor, *param, *queue);
            });
            if (! valid) retroProcessor->rejectVst3Block();
            return;
        }]=])
retro_replace_once([=[        midiBuffer.clear();

        if (data.inputParameterChanges != nullptr)
            processParameterChanges (*data.inputParameterChanges);]=]
[=[        midiBuffer.clear();

        auto* retroProcessor = dynamic_cast<retrorack::plugin::Processor*> (pluginInstance);
        retrorack::plugin::Vst3BlockScope retroScope (retroProcessor, data.numSamples);
        if (data.inputParameterChanges != nullptr)
            processParameterChanges (*data.inputParameterChanges, retroProcessor);]=])
# Publish transport only after queue and host input validation.
retro_replace_once([=[        if (data.processContext != nullptr)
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

]=]
[=[]=])
# Malformed or stale-before-render input never advances the quantum adapter.
retro_replace_once([=[        // If all of these are zero, the host is attempting to flush parameters without processing audio.]=]
[=[        if (retroProcessor != nullptr && ! retroProcessor->validateVst3Block())
        {
            (void) retroScope.finish();
            return kResultFalse;
        }
        if (data.processContext != nullptr)
        {
            processContext = *data.processContext;

            if (juceVST3EditController != nullptr)
                juceVST3EditController->vst3IsPlaying = (processContext.state & Vst::ProcessContext::kPlaying) != 0;
        }
        else
        {
            // No optional context is not evidence that playback stopped.
            // Clear stale tempo/position, retain last known transport policy.
            zerostruct (processContext);
        }

        // If all of these are zero, the host is attempting to flush parameters without processing audio.]=])
retro_replace_once([=[        if (auto* changes = data.outputParameterChanges)]=]
[=[        const bool retroAutomationOk = retroScope.finish();
        if (retroAutomationOk && retroProcessor != nullptr && data.numSamples == 0
            && data.processContext != nullptr && (processContext.state & Vst::ProcessContext::kTempoValid) != 0)
            retroProcessor->acceptVst3FlushTempo (processContext.tempo);

        if (auto* changes = data.outputParameterChanges)]=])
# JUCE normally appends a private trailer even to empty product state. An
# explicit failed coherent save must propagate kResultFalse, not a 31-byte
# apparent success. JUCE's existing getState already rejects empty mem.
retro_replace_once([=[        pluginInstance->getStateInformation (destData);]=]
[=[        pluginInstance->getStateInformation (destData);
        if (dynamic_cast<retrorack::plugin::Processor*> (pluginInstance) != nullptr && destData.isEmpty())
            return;]=])
# Value refresh from project/route synchronization is not a user gesture.
retro_replace_once([=[void audioProcessorChanged (AudioProcessor*, const ChangeDetails& details) override
    {
        int32 flags = 0;]=]
[=[void audioProcessorChanged (AudioProcessor* processor, const ChangeDetails& details) override
    {
        int32 flags = 0;
        if (auto* retro = dynamic_cast<retrorack::plugin::Processor*> (processor); retro != nullptr && audioProcessor != nullptr && retro->isHostValueRefresh())
        {
            for (auto id : audioProcessor->getParamIDs())
                if (auto* view = parameters.getParameter (id))
                    if (auto* actual = audioProcessor->getParamForVSTParamID (id))
                        view->Vst::Parameter::setNormalized (actual->getValue());
            flags |= Vst::kParamValuesChanged;
        }]=])
# Direct RetroRack state path: bounded partial-read accumulation, exact
# trailer validation, real product restore result, checked write count.
retro_replace_once([=[        FUnknownPtr<IBStream> stateRefHolder (state); // just in case the caller hasn't properly ref-counted the stream object]=]
[=[        FUnknownPtr<IBStream> stateRefHolder (state); // just in case the caller hasn't properly ref-counted the stream object
        if (auto* retro = dynamic_cast<retrorack::plugin::Processor*> (pluginInstance))
        {
            if (state->seek (0, IBStream::kIBSeekSet, nullptr) != kResultTrue)
                return kResultFalse;
            bool unusedState = false;
            auto& flagToSet = juceVST3EditController != nullptr ? juceVST3EditController->inSetState : unusedState;
            const ScopedValueSetter<bool> scope (flagToSet, true);
            const bool ok = retrorack::ProjectStream::read ([&] (void* data, int requested, int& received)
            {
                Steinberg::int32 count = 0;
                const auto status = state->read (data, requested, &count);
                received = count;
                return status == kResultTrue || (status == kResultFalse && count == 0);
            }, [&] (std::span<const std::uint8_t> raw)
            {
                return retro->restoreProjectState (raw.data(), static_cast<int> (raw.size()));
            });
            return ok ? kResultTrue : kResultFalse;
        }]=])
retro_replace_once([=[        return state->write (mem.getData(), (Steinberg::int32) mem.getSize());]=]
[=[        if (dynamic_cast<retrorack::plugin::Processor*> (pluginInstance) != nullptr)
        {
            const bool ok = retrorack::ProjectStream::write (std::span (static_cast<std::uint8_t*> (mem.getData()), mem.getSize()),
                [&] (void* data, int requested, int& written)
                {
                    Steinberg::int32 count = 0;
                    const auto status = state->write (data, requested, &count);
                    written = count;
                    return status == kResultTrue;
                });
            return ok ? kResultTrue : kResultFalse;
        }
        return state->write (mem.getData(), (Steinberg::int32) mem.getSize());]=])
retro_replace_once([=[        return kResultTrue;
    }

private:
    /*  FL's Patcher]=]
[=[        return retroAutomationOk ? kResultTrue : kResultFalse;
    }

private:
    /*  FL's Patcher]=])
# Controller's cache updates (including recall and GUI gesture echo) must not
# replay writes. The public UI-thread entry is the explicit second producer.
retro_replace_once([=[                if (! owner.vst3IsPlaying)
                    setValueAndNotifyIfChanged (param, (float) v);]=]
[=[                if (! owner.vst3IsPlaying && dynamic_cast<retrorack::plugin::Processor*> (owner.getPluginInstance()) == nullptr)
                    setValueAndNotifyIfChanged (param, (float) v);]=])
retro_replace_once([=[    tresult PLUGIN_API setComponentState (IBStream*) override]=]
[=[    tresult PLUGIN_API setParamNormalized (Vst::ParamID id, Vst::ParamValue value) override
    {
        if (auto* retro = dynamic_cast<retrorack::plugin::Processor*> (getPluginInstance()); retro != nullptr && audioProcessor != nullptr)
        {
            if (auto* p = audioProcessor->getParamForVSTParamID (id))
            {
                if (! std::isfinite (value) || value < 0.0 || value > 1.0)
                    return kInvalidArgument;
                if (! vst3IsPlaying && ! retro->setControllerParameter (p->getParameterIndex(), (float) value))
                    return kResultFalse;
                return EditController::setParamNormalized (id, value);
            }
        }
        return EditController::setParamNormalized (id, value);
    }

    tresult PLUGIN_API setComponentState (IBStream*) override]=])
retro_replace_once([=[                setParamNormalized (vstParamId, paramValue);]=]
[=[                if (dynamic_cast<retrorack::plugin::Processor*> (pluginInstance) != nullptr)
                    EditController::setParamNormalized (vstParamId, paramValue);
                else
                    setParamNormalized (vstParamId, paramValue);]=])
# RetroRack has no suspendProcessing callers; topology, recall and parameter
# edits already use independent immutable publication. Its wrapper buffers
# and prepare/release must have one owner. Nonconforming lifecycle overlap
# is rejected BEFORE touching audio/state instead of waiting in the callback.
retro_replace_once([=[    tresult PLUGIN_API terminate() override
    {
        getPluginInstance().releaseResources();]=]
[=[    tresult PLUGIN_API terminate() override
    {
        retrorack::Vst3CallGate::Lease retroLease (retroCallGate);
        if (! retroLease) return kResultFalse;
        getPluginInstance().releaseResources();]=])
retro_replace_once([=[    tresult PLUGIN_API setActive (TBool state) override
    {
        const FLStudioDIYSpecificationEnforcementLock lock (flStudioDIYSpecificationEnforcementMutex);]=]
[=[    tresult PLUGIN_API setActive (TBool state) override
    {
        retrorack::Vst3CallGate::Lease retroLease (retroCallGate);
        if (! retroLease) return kResultFalse;
        if (! state && juceVST3EditController != nullptr)
            juceVST3EditController->vst3IsPlaying = false;
        const FLStudioDIYSpecificationEnforcementLock lock (flStudioDIYSpecificationEnforcementMutex);]=])
retro_replace_once([=[    tresult PLUGIN_API activateBus (Vst::MediaType type,
                                    Vst::BusDirection dir,
                                    Steinberg::int32 index,
                                    TBool state) override
    {
        const FLStudioDIYSpecificationEnforcementLock lock (flStudioDIYSpecificationEnforcementMutex);]=]
[=[    tresult PLUGIN_API activateBus (Vst::MediaType type,
                                    Vst::BusDirection dir,
                                    Steinberg::int32 index,
                                    TBool state) override
    {
        retrorack::Vst3CallGate::Lease retroLease (retroCallGate);
        if (! retroLease) return kResultFalse;
        const FLStudioDIYSpecificationEnforcementLock lock (flStudioDIYSpecificationEnforcementMutex);]=])
retro_replace_once([=[    tresult PLUGIN_API setBusArrangements (Vst::SpeakerArrangement* inputs, Steinberg::int32 numIns,
                                           Vst::SpeakerArrangement* outputs, Steinberg::int32 numOuts) override
    {
        const FLStudioDIYSpecificationEnforcementLock lock (flStudioDIYSpecificationEnforcementMutex);]=]
[=[    tresult PLUGIN_API setBusArrangements (Vst::SpeakerArrangement* inputs, Steinberg::int32 numIns,
                                           Vst::SpeakerArrangement* outputs, Steinberg::int32 numOuts) override
    {
        retrorack::Vst3CallGate::Lease retroLease (retroCallGate);
        if (! retroLease) return kResultFalse;
        const FLStudioDIYSpecificationEnforcementLock lock (flStudioDIYSpecificationEnforcementMutex);]=])
retro_replace_once([=[    tresult PLUGIN_API setupProcessing (Vst::ProcessSetup& newSetup) override
    {
        ScopedInSetupProcessingSetter inSetupProcessingSetter (juceVST3EditController.get());]=]
[=[    tresult PLUGIN_API setupProcessing (Vst::ProcessSetup& newSetup) override
    {
        retrorack::Vst3CallGate::Lease retroLease (retroCallGate);
        if (! retroLease) return kResultFalse;
        ScopedInSetupProcessingSetter inSetupProcessingSetter (juceVST3EditController.get());]=])
retro_replace_once([=[    tresult PLUGIN_API setProcessing (TBool state) override
    {
        if (! state)]=]
[=[    tresult PLUGIN_API setProcessing (TBool state) override
    {
        retrorack::Vst3CallGate::Lease retroLease (retroCallGate);
        if (! retroLease) return kResultFalse;
        if (! state && juceVST3EditController != nullptr)
            juceVST3EditController->vst3IsPlaying = false;
        if (! state)]=])
retro_replace_once([=[    tresult PLUGIN_API process (Vst::ProcessData& data) override
    {
        const FLStudioDIYSpecificationEnforcementLock lock (flStudioDIYSpecificationEnforcementMutex);]=]
[=[    tresult PLUGIN_API process (Vst::ProcessData& data) override
    {
        retrorack::Vst3CallGate::Lease retroLease (retroCallGate);
        if (! retroLease) return kResultFalse;
        // The same component gate now covers FL's lifecycle overlap.
        if (! retrorack::Vst3InputContract::validFrames (data.numSamples, processSetup.maxSamplesPerBlock))
            return kInvalidArgument;]=])
retro_replace_once([=[    CriticalSection flStudioDIYSpecificationEnforcementMutex;]=]
[=[    CriticalSection flStudioDIYSpecificationEnforcementMutex;
    retrorack::Vst3CallGate retroCallGate;]=])
retro_replace_once([=[            const ScopedLock sl (pluginInstance->getCallbackLock());]=]
[=[            // The product-specific component gate is held across process().
            // No product control path depends on JUCE's callback mutex.
            std::optional<ScopedLock> sl;
            if (dynamic_cast<retrorack::plugin::Processor*> (pluginInstance) == nullptr)
                sl.emplace (pluginInstance->getCallbackLock());]=])
retro_replace_once([=[        processSetup = newSetup;]=]
[=[        if (auto* retro = dynamic_cast<retrorack::plugin::Processor*> (pluginInstance))
            if (! retro->configureVst3Maximum (newSetup.maxSamplesPerBlock))
                return kInvalidArgument;
        processSetup = newSetup;]=])
retro_replace_once([=[            preparePlugin (sampleRate, bufferSize, CallPrepareToPlay::yes);]=]
[=[            if (auto* retro = dynamic_cast<retrorack::plugin::Processor*> (pluginInstance))
                if (! retro->configureVst3Maximum (bufferSize))
                {
                    willBeActive = false;
                    return kInvalidArgument;
                }
            preparePlugin (sampleRate, bufferSize, CallPrepareToPlay::yes);]=])
retro_replace_once([=[        const auto willBeActive = (state != 0);]=]
[=[        auto willBeActive = (state != 0);]=])
set(retro_generated_wrapper "${CMAKE_CURRENT_BINARY_DIR}/RetroRackPinnedVst3Wrapper.cpp")
file(WRITE "${retro_generated_wrapper}" "${retro_source}")
get_target_property(retro_wrapper_sources juce_audio_plugin_client_VST3 INTERFACE_SOURCES)
list(FIND retro_wrapper_sources "${retro_wrapper}" retro_wrapper_index)
if(retro_wrapper_index EQUAL -1)
  message(FATAL_ERROR "Pinned JUCE VST3 wrapper not in expected target sources: ${retro_wrapper_sources}")
endif()
list(REMOVE_AT retro_wrapper_sources ${retro_wrapper_index})
list(APPEND retro_wrapper_sources "${retro_generated_wrapper}")
set_property(TARGET juce_audio_plugin_client_VST3 PROPERTY INTERFACE_SOURCES "${retro_wrapper_sources}")
