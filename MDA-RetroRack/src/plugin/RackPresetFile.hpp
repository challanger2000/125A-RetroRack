#pragma once
#include "Processor.hpp"
namespace mda_rack::plugin {
// Only the exact path which the file chooser confirmed is eligible.
// Reject all other suffixes before capture or write, never rewrite the path.
inline bool saveSelectedRackFile(Processor& processor,const juce::File& selected){
    if(selected==juce::File{}||!selected.hasFileExtension("mdarack"))return false;
    juce::MemoryBlock bytes;
    return processor.saveProjectState(bytes)&&selected.replaceWithData(bytes.getData(),bytes.getSize());
}
}
