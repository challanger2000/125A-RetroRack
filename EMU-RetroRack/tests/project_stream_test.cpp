#include "ProjectStream.hpp"
#include <cstdio>
#include <cstdlib>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
int main(){
    RackState rack;std::vector<std::uint8_t> chain,raw;
    check(RackStateCodec::encode(rack,[](const ModuleState&){return true;},chain),"rack encode");
    check(ProjectCodec::encode(920,600,false,chain,{},raw),"project encode");
    auto wrapped=raw;wrapped.insert(wrapped.end(),16,0);for(auto c:std::string_view("JUCEPrivateData"))wrapped.push_back(static_cast<std::uint8_t>(c));
    auto read=[&](const std::vector<std::uint8_t>& bytes,int chunk,bool reject=false,bool broken=false){std::size_t offset=0;unsigned restores=0;const bool ok=ProjectStream::read([&](void* data,int request,int& got){if(broken&&offset>0)return false;const auto n=std::min({static_cast<std::size_t>(request),static_cast<std::size_t>(chunk),bytes.size()-offset});if(n)std::copy_n(bytes.data()+offset,n,static_cast<std::uint8_t*>(data));offset+=n;got=static_cast<int>(n);return true;},[&](std::span<const std::uint8_t> data){++restores;check(std::equal(raw.begin(),raw.end(),data.begin(),data.end()),"exact raw state delivered");return !reject;});return std::pair{ok,restores};};
    for(int chunk:{1,7,4096}){check(read(raw,chunk)==std::pair{true,1u},"raw partial stream");check(read(wrapped,chunk)==std::pair{true,1u},"legacy JUCE trailer and partial stream");}
    check(read(wrapped,7,true)==std::pair{false,1u},"restore rejection propagates");check(read(wrapped,7,false,true)==std::pair{false,0u},"I/O failure no restore");
    for(std::size_t n=0;n<wrapped.size();++n){if(n==raw.size())continue;auto truncated=std::vector<std::uint8_t>(wrapped.begin(),wrapped.begin()+static_cast<std::ptrdiff_t>(n));check(read(truncated,7)==std::pair{false,0u},"truncation rejected");}
    auto corrupt=wrapped;corrupt[raw.size()+8]=255;check(read(corrupt,7)==std::pair{false,0u},"malformed trailer length rejected");
    std::vector<std::uint8_t> oversized(ProjectStream::maxBytes+1,0);check(read(oversized,4096)==std::pair{false,0u},"oversize rejected");
    check(ProjectStream::write(wrapped,[](void*,int n,int& written){written=n;return true;}),"exact write");
    check(!ProjectStream::write(wrapped,[](void*,int n,int& written){written=n-1;return true;}),"short write false success rejected");
    check(!ProjectStream::write(wrapped,[](void*,int n,int& written){written=n;return false;}),"failed write rejected");
    std::puts("project stream: actual restore result, partial reads, bounded trailer and short-write checks PASS");
}
