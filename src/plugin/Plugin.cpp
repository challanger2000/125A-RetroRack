#include "Plugin.hpp"
#include "Editor.hpp"
namespace retrorack::plugin {
Processor::Processor():Processor(createBackend()){}
Processor::Processor(std::unique_ptr<Backend> backend):AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true)),backend_(std::move(backend)),runtime_(std::make_unique<HostRuntime>(*backend_,48000)){
    master_=new juce::AudioParameterFloat(juce::ParameterID{"master_mix",1},"Master Mix",juce::NormalisableRange<float>(0,100),100,juce::AudioParameterFloatAttributes().withLabel("%"));
    addParameter(master_);
    bypass_=new juce::AudioParameterBool(juce::ParameterID{"host_bypass",1},"Host Bypass",false);
    addParameter(bypass_);
    setLatencySamples(static_cast<int>(QuantumStream::frames));startTimerHz(20);
}
Processor::~Processor(){stopTimer();}
void Processor::timerCallback(){const juce::ScopedLock l(control_);if(runtime_){runtime_->collect();if(runtime_->consumeTriggerFailure())status_="Original trigger rejected";}}
void Processor::prepareToPlay(double sampleRate,int){const juce::ScopedLock l(control_);ready_=false;fallback_.reset();setLatencySamples(static_cast<int>(QuantumStream::frames));
    if(!std::isfinite(sampleRate)||sampleRate<1||sampleRate>384000||std::floor(sampleRate)!=sampleRate||!backend_->supportsRate(static_cast<int>(sampleRate))){status_="Unsupported sample rate - delayed dry";return;}
    try{std::vector<std::uint8_t> bytes;if(!runtime_||!runtime_->save(bytes,master_->get()/100.f)){status_="Cannot save previous rack";return;}auto candidate=std::make_unique<HostRuntime>(*backend_,static_cast<int>(sampleRate));if(candidate->restore(bytes)!=Result::accepted){status_="Original rack could not be prepared - delayed dry";return;}runtime_=std::move(candidate);ready_=true;status_.clear();}catch(...){status_="Prepare failed - delayed dry";}
}
void Processor::releaseResources(){const juce::ScopedLock l(control_);ready_=false;fallback_.reset();if(runtime_)runtime_->collect();}
void Processor::render(juce::AudioBuffer<float>& b,bool bypassed) noexcept{
    juce::ScopedNoDenormals noDenormals;
    if(b.getNumChannels()!=2){b.clear();return;}const auto n=static_cast<std::size_t>(b.getNumSamples());std::optional<double> bpm;
    if(auto* ph=getPlayHead())if(auto pos=ph->getPosition())if(auto tempo=pos->getBpm())bpm=*tempo;
    auto* l=b.getWritePointer(0);auto* r=b.getWritePointer(1);
    if(ready_&&runtime_){runtime_->process(l,r,n,bpm,bypassed,master_->get()/100.f);return;}
    QuantumStream::Block scratch{};for(std::size_t offset=0;offset<n;){auto count=std::min(n-offset,QuantumStream::frames);for(std::size_t i=0;i<count;++i){scratch[i*2]=l[offset+i];scratch[i*2+1]=r[offset+i];}fallback_.process(std::span(scratch).first(count*2),[](QuantumStream::Block&)noexcept{});for(std::size_t i=0;i<count;++i){l[offset+i]=scratch[2*i];r[offset+i]=scratch[2*i+1];}offset+=count;}
}
bool Processor::snapshot(RackState& s,juce::String& status){const juce::ScopedLock l(control_);status=status_.isEmpty()?juce::String::fromUTF8(backend_->diagnostic()):status_;if(!runtime_||!runtime_->snapshot(s))return false;s.masterWet=master_->get()/100.f;return true;}
bool Processor::chainSave(juce::MemoryBlock& dest){const juce::ScopedLock l(control_);std::vector<std::uint8_t> bytes;if(!runtime_||!runtime_->save(bytes,master_->get()/100.f))return false;dest.replaceAll(bytes.data(),bytes.size());return true;}
bool Processor::loadLocked(const void* ptr,std::size_t n){
    if(!ptr||!n||n>65536||!runtime_)return false;
    auto bytes=std::span(static_cast<const std::uint8_t*>(ptr),n);RackState candidate;
    if(!RackStateCodec::decode(bytes,[this](const ModuleState& m){return backend_->validates(m);},candidate)||runtime_->restore(bytes)!=Result::accepted){status_="Chain rejected; previous rack preserved";return false;}
    master_->setValueNotifyingHost(candidate.masterWet);status_.clear();return true;
}
bool Processor::chainLoad(const void* ptr,std::size_t n){const juce::ScopedLock l(control_);return loadLocked(ptr,n);}
void Processor::getStateInformation(juce::MemoryBlock& dest){
    const juce::ScopedLock l(control_);juce::MemoryBlock state;if(!chainSave(state))return;juce::MemoryBlock candidate;juce::MemoryOutputStream out(candidate,false);
    out.writeInt(0x52525032);out.writeInt(width.load());out.writeInt(height.load());out.writeInt(bypass_->get()?1:0);out.writeInt(static_cast<int>(state.getSize()));out.write(state.getData(),state.getSize());out.flush();dest.swapWith(candidate);
}
void Processor::setStateInformation(const void* ptr,int n){
    if(!ptr||n<16||n>65556)return;juce::MemoryInputStream in(ptr,static_cast<std::size_t>(n),false);const auto magic=in.readInt(),w=in.readInt(),h=in.readInt();
    if(w<740||w>1400||h<320||h>1100)return;
    const bool version2=magic==0x52525032;if(!version2&&magic!=0x52525031)return;
    if(version2&&n<20)return;
    const int bypass=version2?in.readInt():0,len=in.readInt(),header=version2?20:16;
    if((bypass!=0&&bypass!=1)||len<=0||len!=n-header)return;
    const juce::ScopedLock l(control_);
    if(loadLocked(static_cast<const std::uint8_t*>(ptr)+header,static_cast<std::size_t>(len))){width.store(w);height.store(h);bypass_->setValueNotifyingHost(static_cast<float>(bypass));}
}
juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new retrorack::plugin::Processor;}
