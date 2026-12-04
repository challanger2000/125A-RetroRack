#pragma once
#include "RecordedPcmWire.hpp"
#include <array>
#include <limits>

namespace mda_rack::project_pcm {
// Candidate control-thread envelope. The MDR1 configuration remains byte
// identical, and is still validated semantically by Processor on restore.
// MDR2: magic, LE32 config bytes, LE32 record count, MDR1 config, records,
// outer CRC32. Each record: LE32 automation bank, LE32 payload bytes,
// RecordedPcmWire payload. Exactly one record per Looplex row, even empty.
// No audio callback or host integration here. All views borrow input bytes.
using Bytes=std::span<const std::uint8_t>;
using recorded_pcm::get32;
using recorded_pcm::put32;
inline constexpr std::uint32_t legacyMagic=0x3152444d, magic=0x3252444d;
inline constexpr unsigned banks=32, looplexType=32;
inline constexpr std::size_t configHeader=24, configRow=58, envelopeHeader=12;
inline constexpr std::size_t hostLimit=std::numeric_limits<int>::max();
inline constexpr auto crcTable=[] {
    std::array<std::uint32_t,256> table{};
    for(std::uint32_t i=0;i<256;++i){
        auto c=i;for(unsigned bit=0;bit<8;++bit)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));
        table[i]=c;
    }
    return table;
}();
inline std::uint32_t crc32(Bytes bytes) noexcept {
    std::uint32_t c=0xffffffffu;
    for(auto byte:bytes)c=(c>>8)^crcTable[(c^byte)&255u];
    return ~c;
}
inline bool legacyLayout(Bytes config,std::uint32_t& loopBanks) noexcept {
    if(config.size()<configHeader+4||get32(config.data())!=legacyMagic)return false;
    const auto count=get32(config.data()+20),reserved=get32(config.data()+16);
    if(count>banks||config.size()!=configHeader+count*configRow+4)return false;
    if(crc32(config.first(config.size()-4))!=get32(config.data()+config.size()-4))return false;
    std::uint32_t seen=0,loops=0;
    for(unsigned i=0;i<count;++i){
        const auto* row=config.data()+configHeader+i*configRow;
        if(row[1]>=banks)return false;
        const auto bit=std::uint32_t(1)<<row[1];
        if((seen&bit)||!(reserved&bit))return false;
        seen|=bit;if(row[0]==looplexType)loops|=bit;
    }
    loopBanks=loops;return true;
}
struct Record { unsigned bank; mda_loop::RecordedPcm pcm; };
struct View {
    Bytes configuration;
    std::array<Bytes,banks> payloads{};
    bool legacy{};
};
inline bool validPcm(unsigned rate,unsigned seconds,std::size_t frames) noexcept {
    return rate>=44100&&rate<=96000&&recorded_pcm::valid(rate,seconds,frames);
}
struct Descriptor { unsigned bank{},rate{},seconds{}; std::size_t frames{}; };
// Caller supplies its actual resource budget; host API int bound is mandatory.
// Fail before allocating or reading sample content when the total exceeds it.
inline bool measureDescriptors(Bytes config,std::span<const Descriptor> records,std::size_t budget,std::size_t& total) noexcept {
    budget=std::min(budget,hostLimit);
    std::uint32_t loops=0,seen=0;
    if(!legacyLayout(config,loops)||records.size()>banks)return false;
    auto size=envelopeHeader+config.size()+4;
    if(size>budget)return false;
    for(const auto& record:records){
        if(record.bank>=banks||!validPcm(record.rate,record.seconds,record.frames))return false;
        const auto bit=std::uint32_t(1)<<record.bank;
        if((seen&bit)||!(loops&bit))return false;
        seen|=bit;
        const auto extra=8+recorded_pcm::headerBytes+record.frames*4;
        if(extra>budget-size)return false;
        size+=extra;
    }
    if(seen!=loops)return false;
    total=size;return true;
}
inline bool describeRecords(std::span<const Record> records,std::span<Descriptor> dest) noexcept {
    if(records.size()!=dest.size()||records.size()>banks)return false;
    for(std::size_t i=0;i<records.size();++i){
        const auto& pcm=records[i].pcm;
        if(pcm.samples.size()%2)return false;
        dest[i]={records[i].bank,pcm.rate,pcm.seconds,pcm.samples.size()/2};
    }
    return true;
}
inline bool measure(Bytes config,std::span<const Record> records,std::size_t budget,std::size_t& total) noexcept {
    std::array<Descriptor,banks> storage{};
    if(records.size()>storage.size())return false;
    const auto descriptors=std::span(storage).first(records.size());
    return describeRecords(records,descriptors)&&measureDescriptors(config,descriptors,budget,total);
}
// All writes target a private staging vector; only publish a complete,
// coherent envelope. Fill writes exact little-endian stereo frame bytes.
template<class Fill,class Consistent>
bool encodeDescriptors(Bytes config,std::span<const Descriptor> records,std::size_t budget,
                       Fill fill,Consistent consistent,std::vector<std::uint8_t>& out) {
    std::size_t size=0;if(!consistent()||!measureDescriptors(config,records,budget,size))return false;
    try {
        std::vector<std::uint8_t> next(size);
        put32(next.data(),magic);put32(next.data()+4,std::uint32_t(config.size()));
        put32(next.data()+8,std::uint32_t(records.size()));
        std::copy(config.begin(),config.end(),next.begin()+envelopeHeader);
        auto offset=envelopeHeader+config.size();
        for(std::size_t i=0;i<records.size();++i){
            const auto& record=records[i];const auto bytes=recorded_pcm::headerBytes+record.frames*4;
            auto* p=next.data()+offset;
            put32(p,record.bank);put32(p+4,std::uint32_t(bytes));
            put32(p+8,record.rate);put32(p+12,record.seconds);put32(p+16,std::uint32_t(record.frames));
            if(!consistent()||!fill(i,std::span(next).subspan(offset+20,record.frames*4)))return false;
            offset+=8+bytes;
        }
        if(!consistent())return false;
        // Independent, verified bytes no longer depend on live audio state.
        put32(next.data()+offset,crc32(Bytes(next).first(offset)));
        out.swap(next);return true;
    } catch(const std::bad_alloc&) {return false;}
}
inline bool encode(Bytes config,std::span<const Record> records,std::size_t budget,std::vector<std::uint8_t>& out) {
    std::array<Descriptor,banks> storage{};
    if(records.size()>storage.size())return false;
    const auto descriptors=std::span(storage).first(records.size());
    if(!describeRecords(records,descriptors))return false;
    return encodeDescriptors(config,descriptors,budget,[&](std::size_t i,std::span<std::uint8_t> dest){
        const auto& pcm=records[i].pcm;
        for(std::size_t j=0;j<pcm.samples.size();++j){
            const auto v=std::bit_cast<std::uint16_t>(pcm.samples[j]);
            dest[2*j]=std::uint8_t(v);dest[2*j+1]=std::uint8_t(v>>8);
        }
        return true;
    },[]{return true;},out);
}
inline bool inspect(Bytes bytes,std::size_t budget,View& out) noexcept {
    if(bytes.size()<4||bytes.size()>std::min(budget,hostLimit))return false;
    View next;
    std::uint32_t loops=0,seen=0;
    if(get32(bytes.data())==legacyMagic){
        if(!legacyLayout(bytes,loops))return false;
        next.configuration=bytes;next.legacy=true;out=next;return true;
    }
    if(get32(bytes.data())!=magic||bytes.size()<envelopeHeader+4)return false;
    const auto limit=bytes.size()-4;
    const auto configSize=get32(bytes.data()+4),count=get32(bytes.data()+8);
    if(count>banks||configSize>limit-envelopeHeader)return false;
    next.configuration=bytes.subspan(envelopeHeader,configSize);
    if(!legacyLayout(next.configuration,loops))return false;
    auto offset=envelopeHeader+configSize;
    for(unsigned i=0;i<count;++i){
        if(limit-offset<8)return false;
        const auto bank=get32(bytes.data()+offset),size=get32(bytes.data()+offset+4);
        offset+=8;
        if(bank>=banks||size<recorded_pcm::headerBytes||size>limit-offset)return false;
        const auto bit=std::uint32_t(1)<<bank;
        if((seen&bit)||!(loops&bit))return false;
        const auto payload=bytes.subspan(offset,size);
        const auto rate=get32(payload.data()),seconds=get32(payload.data()+4),frames=get32(payload.data()+8);
        if(!validPcm(rate,seconds,frames)||size-recorded_pcm::headerBytes!=std::size_t(frames)*4)return false;
        seen|=bit;next.payloads[bank]=payload;offset+=size;
    }
    if(seen!=loops||offset!=limit||crc32(bytes.first(limit))!=get32(bytes.data()+limit))return false;
    out=next;return true;
}
}
