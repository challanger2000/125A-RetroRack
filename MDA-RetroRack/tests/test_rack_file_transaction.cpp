#include "../src/RackFileTransaction.hpp"
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <vector>
using namespace mda_rack::rack_file;
static void check(bool b,std::source_location at=std::source_location::current()){
    if(!b){std::fprintf(stderr,"rack file check failed line %u\n",at.line());std::abort();}
}
// Deterministic I/O boundary fault model. The same production transaction
// algorithm runs against this adapter; actual JUCE/Windows I/O remains separate.
enum class Fault {none,openWrite,shortWrite,flush,openRead,shortRead,wrongRead,extraByte,endRead,replace};
struct Io {
    std::vector<std::uint8_t> destination,temporary;
    Fault fault{};unsigned failChunk{};
    std::size_t offset{};unsigned writes{},reads{},commits{};
    bool writing{},written{},reading{},verified{};
    bool openWrite(){check(!writing&&!written&&!reading&&!verified);return writing=fault!=Fault::openWrite;}
    bool write(std::span<const std::uint8_t> data){
        check(writing&&!written&&!reading&&!verified);
        if(writes++==failChunk&&fault==Fault::shortWrite){
            temporary.insert(temporary.end(),data.begin(),data.end()-1);return false;
        }
        temporary.insert(temporary.end(),data.begin(),data.end());return true;
    }
    bool finishWrite(){check(writing&&!written);writing=false;return written=fault!=Fault::flush;}
    bool openRead(std::size_t size){check(written&&!writing&&!reading&&!verified);return reading=fault!=Fault::openRead&&temporary.size()==size;}
    bool read(std::span<std::uint8_t> data){
        check(reading&&!verified&&offset+data.size()<=temporary.size());
        std::copy_n(temporary.data()+offset,data.size(),data.data());offset+=data.size();
        if(reads++==failChunk){
            if(fault==Fault::shortRead)return false;
            if(fault==Fault::wrongRead)data.back()^=1;
        }
        return true;
    }
    bool finishRead(){check(reading&&offset==temporary.size());reading=false;return verified=fault!=Fault::extraByte&&fault!=Fault::endRead;}
    bool commit(){check(verified&&!reading&&!writing);++commits;if(fault==Fault::replace)return false;destination=temporary;return true;}
};
static void checkRead(){
    using namespace mda_rack::project_stream;
    unsigned controls=0,failures=0;
    const std::vector<std::uint8_t> original{11,22,33};
    for(std::size_t size:{std::size_t(1),std::size_t(32767),std::size_t(32768),std::size_t(32769),std::size_t(65553)}){
        std::vector<std::uint8_t> data(size);
        for(std::size_t i=0;i<size;++i)data[i]=static_cast<std::uint8_t>(i*31+17);
        for(std::size_t limit:{std::size_t(7),std::size_t(32768)}){
            std::size_t offset=0;
            auto read=[&](std::uint8_t* dest,std::int32_t n)->Transfer{
                auto count=std::min({limit,std::size_t(n),data.size()-offset});
                std::copy_n(data.data()+offset,count,dest);offset+=count;
                return {StreamStatus::ok,static_cast<std::int32_t>(count)};
            };
            auto out=original;check(readVerified(read,static_cast<std::int64_t>(size),size,out)&&out==data&&offset==size);++controls;
        }
        // Negative transport, short/trailing data, invalid lengths and actual
        // callback failure at the final EOF probe. No commit on any failure.
        for(int fault=0;fault<9;++fault){
            auto out=original;std::size_t offset=0;unsigned calls=0;
            const auto actual=size+(fault==1?1u:0u)-(fault==0?1u:0u);
            auto read=[&](std::uint8_t* dest,std::int32_t n)->Transfer{
                ++calls;check(offset<=size+1);
                if(fault==2)return {StreamStatus::error,0};
                if(fault==3)return {StreamStatus::ok,-1};
                if(fault==4)return {StreamStatus::ok,n+1};
                if(fault==5&&offset==size)return {StreamStatus::error,0};
                if(fault==8)throw std::bad_alloc();
                const auto count=std::min(std::size_t(n),actual-offset);
                for(std::size_t i=0;i<count;++i)dest[i]=static_cast<std::uint8_t>((offset+i)*31+17);
                offset+=count;return {StreamStatus::ok,static_cast<std::int32_t>(count)};
            };
            const auto declared=fault==6?0:static_cast<std::int64_t>(size);
            const auto budget=fault==7?size-1:size;
            check(!readVerified(read,declared,budget,out)&&out==original&&offset<=size+1);
            if(fault==6||fault==7)check(calls==0);
            ++failures;
        }
    }
    auto out=original;auto never=[](std::uint8_t*,std::int32_t)->Transfer{std::abort();};
    check(!readVerified(never,-1,1024,out)&&out==original);++failures;
    check(!readVerified(never,1,signedLimit+1,out)&&out==original);++failures;
    check(controls==10&&failures==47);
    std::printf("RACK_FILE_READ %u exact reads, %u rejected transport/size/allocation cases PASS\n",controls,failures);
}
int main(){
    checkRead();
    unsigned controls=0,failures=0;
    for(const std::size_t size:{std::size_t(1),chunkBytes-1,chunkBytes,chunkBytes+1,2*chunkBytes+17}){
        std::vector<std::uint8_t> data(size);
        for(std::size_t i=0;i<size;++i)data[i]=static_cast<std::uint8_t>(i*31+17);
        for(bool existing:{false,true}){
            const std::vector<std::uint8_t> original=existing?std::vector<std::uint8_t>{19,32,55,121}:std::vector<std::uint8_t>{};
            Io good{original,{}};check(replaceVerified(good,data)&&good.commits==1&&good.destination==data);++controls;
            for(auto fault:{Fault::openWrite,Fault::flush,Fault::openRead,Fault::extraByte,Fault::endRead,Fault::replace}){
                Io io{original,{},fault};check(!replaceVerified(io,data));
                check(io.destination==original&&io.commits==(fault==Fault::replace?1u:0u));++failures;
            }
            for(unsigned chunk=0;chunk<(size+chunkBytes-1)/chunkBytes;++chunk)
                for(auto fault:{Fault::shortWrite,Fault::shortRead,Fault::wrongRead}){
                    Io io{original,{},fault,chunk};check(!replaceVerified(io,data));
                    check(io.destination==original&&io.commits==0);++failures;
                }
            Io empty{original,{}};check(!replaceVerified(empty,{})&&empty.destination==original&&empty.commits==0);++failures;
        }
    }
    check(controls==10&&failures==118);
    std::printf("RACK_FILE_TRANSACTION %u exact create/overwrite controls, %u rejected I/O/empty cases, destination preserved PASS\n",controls,failures);
}
