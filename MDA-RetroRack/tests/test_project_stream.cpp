#include "../src/ProjectStream.hpp"
#include <cstdio>
#include <cstdlib>
using namespace mda_rack::project_stream;
static void check(bool b){if(!b)std::abort();}
static std::uint8_t pattern(std::size_t i){return static_cast<std::uint8_t>((i*73u)^(i>>9));}
int main(){
    unsigned roundtrips=0,rejections=0;
    for(std::size_t n:{1u,8191u,8192u,8193u,32767u,32768u,32769u,100003u,76800012u}){
        for(int fragment:{7,32768}){
            if(n>100003&&fragment==7)continue;
            for(auto eof:{StreamStatus::ok,StreamStatus::eof}){
                std::size_t offset=0;
                std::vector<std::uint8_t> bytes{99,98};
                auto reader=[&](std::uint8_t* dest,int requested){
                    const auto count=std::min({n-offset,std::size_t(requested),std::size_t(fragment)});
                    for(std::size_t j=0;j<count;++j)dest[j]=pattern(offset+j);
                    offset+=count;return Transfer{count?StreamStatus::ok:eof,static_cast<int>(count)};
                };
                check(readAll(reader,n,bytes)&&offset==n&&bytes.size()==n);
                for(std::size_t j=0;j<n;++j)check(bytes[j]==pattern(j));
                offset=0;
                auto writer=[&](const std::uint8_t* src,int requested){
                    const auto count=requested;
                    for(int j=0;j<count;++j)check(src[j]==pattern(offset+std::size_t(j)));
                    offset+=std::size_t(count);return Transfer{StreamStatus::ok,count};
                };
                check(writeAll(writer,bytes,n)&&offset==n);
                if(n>1){
                    offset=0;std::vector<std::uint8_t> retained{42};
                    check(!readAll(reader,n-1,retained)&&retained==std::vector<std::uint8_t>{42});++rejections;
                    offset=0;check(!writeAll(writer,bytes,n-1)&&offset==0);++rejections;
                }
                ++roundtrips;
            }
        }
    }
    for(auto invalid:{Transfer{StreamStatus::ok,-1},Transfer{StreamStatus::ok,32769},Transfer{StreamStatus::error,0},Transfer{StreamStatus::error,1}}){
        unsigned calls=0;std::vector<std::uint8_t> retained{12,34};
        auto reader=[&](std::uint8_t* dest,int){if(calls++==0){dest[0]=7;return Transfer{StreamStatus::ok,1};}return invalid;};
        check(!readAll(reader,65536,retained)&&retained==std::vector<std::uint8_t>({12,34}));++rejections;
        auto writer=[&](const std::uint8_t*,int){return invalid;};
        check(!writeAll(writer,retained,65536));++rejections;
    }
    // Simulate the documented Steinberg FileStream final partial read.
    // The real SDK FileStream/public ABI counterpart is a separate native test.
    unsigned partialReads=0;
    for(std::size_t n:{1u,28u,144u,32767u,32768u,32769u,65537u}){
        for(std::size_t budget:{n,n+1,n+32768}){
            std::size_t offset=0;unsigned calls=0;
            auto reader=[&](std::uint8_t* dest,int requested){
                ++calls;const auto count=std::min(n-offset,std::size_t(requested));
                for(std::size_t i=0;i<count;++i)dest[i]=pattern(offset+i);
                offset+=count;
                return Transfer{count<std::size_t(requested)?StreamStatus::eof:StreamStatus::ok,static_cast<int>(count)};
            };
            std::vector<std::uint8_t> bytes{99,98};
            check(readAll(reader,budget,bytes)&&offset==n&&bytes.size()==n&&calls>=2);
            for(std::size_t i=0;i<n;++i)check(bytes[i]==pattern(i));
            ++partialReads;
            if(n>1){
                offset=0;calls=0;bytes={99,98};
                check(!readAll(reader,n-1,bytes)&&bytes==std::vector<std::uint8_t>({99,98}));++rejections;
            }
        }
    }
    // A partial EOF-like status is not permission to hide later data or
    // ignore an actual stream error. Preserve the previous output on failure.
    for(auto trailing:{StreamStatus::ok,StreamStatus::error}){
        unsigned calls=0;std::vector<std::uint8_t> bytes{99,98};
        auto reader=[&](std::uint8_t* dest,int requested){
            dest[0]=42;++calls;
            if(calls==1)return Transfer{StreamStatus::eof,1};
            return Transfer{trailing,1};
        };
        check(!readAll(reader,1,bytes)&&bytes==std::vector<std::uint8_t>({99,98})&&calls==2);++rejections;
    }
    check(partialReads==21);
    std::printf("SDK partial-read semantics: %u positive cases PASS\n",partialReads);
    std::vector<std::uint8_t> retained{12,34};
    unsigned calls=0;
    auto empty=[&](std::uint8_t*,int){++calls;return Transfer{StreamStatus::ok,0};};
    check(!readAll(empty,0,retained)&&calls==0);
    check(!readAll(empty,signedLimit+1,retained)&&calls==0);
    check(!readAll(empty,8192,retained)&&calls==1&&retained==std::vector<std::uint8_t>({12,34}));rejections+=3;
    auto failing=[](std::uint8_t*,int)->Transfer{throw std::bad_alloc();};
    check(!readAll(failing,8192,retained)&&retained==std::vector<std::uint8_t>({12,34}));++rejections;
    unsigned writes=0;
    auto shortWrite=[&](const std::uint8_t*,int requested){return Transfer{StreamStatus::ok,++writes==1?requested-1:requested};};
    check(!writeAll(shortWrite,retained,8192)&&writes==1);++rejections;
    auto noProgress=[](const std::uint8_t*,int){return Transfer{StreamStatus::ok,0};};
    check(!writeAll(noProgress,retained,8192));++rejections;
    check(!writeAll(noProgress,{},8192));++rejections;
    std::printf("%u stream roundtrips; %u rejection checks; full-size synthetic record and exact limits PASS\n",roundtrips,rejections);
}
