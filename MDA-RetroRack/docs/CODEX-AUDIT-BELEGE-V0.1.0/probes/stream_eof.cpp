#include "ProjectStream.hpp"
#include "public.sdk/source/vst/vstpresetfile.h"
#include <bit>
#include <cstdio>
#include <cstring>
#include <cstdlib>

namespace ps = mda_rack::project_stream;
using Steinberg::Vst::FileStream;
using Steinberg::Vst::ReadOnlyBStream;

static void check(bool valid,const char* why) {
    if (!valid) { std::fprintf(stderr,"%s\n",why); std::exit(2); }
}

static std::uint32_t crc32(std::span<const std::uint8_t> bytes) {
    std::uint32_t crc = 0xffffffffu;
    for (auto byte : bytes) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
    }
    return ~crc;
}

static void put(std::vector<std::uint8_t>& bytes, std::uint32_t word) {
    for (int byte = 0; byte < 4; ++byte) bytes.push_back(std::uint8_t(word >> (byte * 8)));
}

static std::vector<std::uint8_t> validProject() {
    std::vector<std::uint8_t> bytes;
    for (auto word : {0x3152444du, 920u, std::bit_cast<std::uint32_t>(.75f), 0u, 0u, 0u}) put(bytes,word);
    put(bytes,crc32(bytes));
    return bytes;
}

int main(int argc,char** argv) {
    check(argc == 2,"provide a fresh scratch path");
    const auto expected = validProject();
    std::FILE* file = std::fopen(argv[1],"wbx");
    check(file != nullptr,"open scratch path");
    check(std::fwrite(expected.data(),1,expected.size(),file) == expected.size() && std::fclose(file) == 0,"write scratch fixture");
    auto* raw = FileStream::open(argv[1], "rb");
    check(raw != nullptr,"open pinned Steinberg FileStream");
    auto tryRead = [&](Steinberg::IBStream& stream, bool bounded) {
        using namespace Steinberg;
        using Status = ps::Status;
        std::vector<std::uint8_t> bytes{0xfe};
        int calls = 0;
        const auto read = [&](std::uint8_t* dest, std::int32_t cap) -> ps::Transfer {
            int32 actual = 0;
            const auto code = stream.read(dest,cap,&actual);
            ++calls;
            std::printf("%s read[%d]: requested=%d actual=%d kResultFalse=%d\n",bounded?"bounded":"direct",calls,cap,actual,code==kResultFalse);
            return { code == kResultTrue ? Status::ok : code == kResultFalse ? Status::eof : Status::error, actual };
        };
        const bool ok = ps::readAll(read,ps::signedLimit,bytes);
        std::printf("%s accepted=%d exact=%d retained_preexisting=%d\n",bounded?"bounded":"direct",ok,bytes==expected,bytes==std::vector<std::uint8_t>{0xfe});
        return ok && bytes==expected;
    };
    const bool direct = tryRead(*raw,false);
    ReadOnlyBStream bounded(raw,0,static_cast<Steinberg::TSize>(expected.size()));
    check(tryRead(bounded,true),"bounded control SDK ReadOnlyBStream rejected");
    raw->release();
    return direct ? 0 : 1;
}
