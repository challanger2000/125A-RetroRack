#pragma once
#include "Processor.hpp"
#include "../RackFileTransaction.hpp"
#include <optional>
namespace mda_rack::plugin {
namespace detail {
// This adapter is used on the editor thread, never the audio callback.
// JUCE File::replaceWithData ignores appendData's result in the pinned revision.
// Do not publish a partial temporary file or rely on destructor flushing.
class RackFileTransaction {
    juce::TemporaryFile temporary;
    std::optional<juce::FileOutputStream> writer;
    std::optional<juce::FileInputStream> reader;
public:
    explicit RackFileTransaction(const juce::File& selected)
        :temporary(selected,juce::TemporaryFile::useHiddenFile){}
    bool openWrite(){
        writer.emplace(temporary.getFile(),0); // direct writes, no pending JUCE buffer
        return writer->openedOk()&&writer->getPosition()==0;
    }
    bool write(std::span<const std::uint8_t> bytes){
        return writer->write(bytes.data(),bytes.size())&&writer->getStatus().wasOk();
    }
    bool finishWrite(){
        writer->flush();
        const bool ok=writer->getStatus().wasOk();
        writer.reset();
        return ok;
    }
    bool openRead(std::size_t size){
        reader.emplace(temporary.getFile());
        return reader->openedOk()&&reader->getTotalLength()==static_cast<juce::int64>(size);
    }
    bool read(std::span<std::uint8_t> bytes){
        return reader->read(bytes.data(),static_cast<int>(bytes.size()))==static_cast<int>(bytes.size())
            &&reader->getStatus().wasOk();
    }
    bool finishRead(){
        std::uint8_t extra{};
        const bool ok=reader->read(&extra,1)==0&&reader->getStatus().wasOk();
        reader.reset();
        return ok;
    }
    bool commit(){return temporary.overwriteTargetFileWithTemporary();}
};
}
// Only the exact path which the file chooser confirmed is eligible.
// Reject all other suffixes before capture or write, never rewrite the path.
inline bool saveSelectedRackFile(Processor& processor,const juce::File& selected){
    if(selected==juce::File{}||!selected.hasFileExtension("mdarack")||selected.isDirectory())return false;
    try {
        juce::MemoryBlock bytes;
        if(!processor.saveProjectState(bytes)||bytes.getSize()==0)return false;
        detail::RackFileTransaction io(selected);
        return rack_file::replaceVerified(io,{static_cast<const std::uint8_t*>(bytes.getData()),bytes.getSize()});
    }catch(const std::bad_alloc&){return false;}
}
}
