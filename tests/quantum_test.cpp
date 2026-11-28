#include "QuantumStream.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <vector>
using retrorack::QuantumStream;
static void require(bool ok, const char* message) {
    if (!ok) { std::fprintf(stderr, "%s\n", message); std::exit(1); }
}
struct Fixture {
    int calls = 0;
    float previous = 0;
    void operator()(QuantumStream::Block& b) noexcept {
        ++calls;
        for (auto& sample : b) { const float x = sample; sample = x + previous * 0.25f; previous = x; }
    }
};
int main(int argc, char**) {
    constexpr std::size_t n = 4096;
    std::vector<float> input(n * 2);
    for (std::size_t i = 0; i < input.size(); ++i)
        input[i] = static_cast<float>(static_cast<int>(i % 79) - 39) / 64.0f;
    std::vector<float> expected(input.size(), 0.0f);
    for (std::size_t i = QuantumStream::frames * 2; i < expected.size(); ++i) {
        const auto j = i - QuantumStream::frames * 2;
        expected[i] = input[j] + (j ? input[j - 1] * 0.25f : 0.0f);
    }
    if (argc > 1) expected[QuantumStream::frames * 2] += 1.0f; // deliberate false oracle
    for (auto chunks : {std::array<std::size_t, 9>{64,64,64,64,64,64,64,64,64},
                        std::array<std::size_t, 9>{1,63,0,127,7,512,65,3,1024}}) {
        QuantumStream stream;
        Fixture f;
        auto actual = input;
        std::size_t pos = 0, k = 0;
        while (pos < n) {
            auto size = std::min(chunks[k++ % chunks.size()], n - pos);
            require(stream.process(std::span<float>(actual).subspan(pos*2,size*2),f), "process rejected");
            pos += size;
        }
        require(actual == expected, "PCM mismatch");
        require(f.calls == static_cast<int>(n/64), "wrong render count");
        std::array<float, 3> malformed{1,2,3};
        require(!stream.process(malformed,f) && malformed == std::array<float,3>{1,2,3}, "malformed input mutated");
        stream.reset();
        std::array<float, 128> zero{};
        require(stream.process(zero,f) && std::all_of(zero.begin(),zero.end(),[](float x){return x==0;}), "stale stream output after reset");
    }
    std::puts("QuantumStream: exact PCM, latency, irregular/zero blocks, malformed rejection and stream reset PASS");
}
