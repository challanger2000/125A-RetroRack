#pragma once
#include "RackState.hpp"
#include <optional>
#include <algorithm>

namespace retrorack {
enum class ParameterKind { continuous, choice, trigger };
// Original domain, independent of host parameter IDs. Continuous step is a UI
// hint; do not quantize original preset values. Normalization is provisionally
// linear, not a claim about the original application's control taper.
struct ParameterDomain {
    std::uint32_t key{};
    ParameterKind kind{};
    float minimum{}, maximum{}, initial{}, step{};
    std::uint32_t choices{};
    bool valid() const noexcept {
        switch (kind) {
        case ParameterKind::continuous:
            return choices==0 && std::isfinite(minimum) && std::isfinite(maximum) && minimum<maximum &&
                std::isfinite(step) && step>=0 && std::isfinite(initial) && initial>=minimum && initial<=maximum;
        case ParameterKind::choice:
            return choices>1 && choices<=256 && minimum==0 && maximum==static_cast<float>(choices-1) &&
                std::isfinite(initial) && initial>=0 && initial<=maximum && std::trunc(initial)==initial;
        case ParameterKind::trigger:
            return choices==0 && minimum==0 && maximum==1 && initial==0;
        }
        return false;
    }
    bool accepts(float v) const noexcept {
        if (!valid() || !std::isfinite(v) || kind==ParameterKind::trigger || v<minimum || v>maximum) return false;
        return kind==ParameterKind::continuous || std::trunc(v)==v;
    }
    std::optional<float> fromNormalized(double v) const noexcept {
        if (!valid() || kind==ParameterKind::trigger || !std::isfinite(v) || v<0 || v>1) return {};
        if (v==0) return minimum;
        if (v==1) return maximum;
        const double raw=static_cast<double>(minimum)+v*(static_cast<double>(maximum)-minimum);
        if (kind==ParameterKind::choice) return static_cast<float>(std::floor(raw+0.5));
        return static_cast<float>(raw);
    }
    std::optional<double> toNormalized(float v) const noexcept {
        if (!accepts(v)) return {};
        return (static_cast<double>(v)-minimum)/(static_cast<double>(maximum)-minimum);
    }
};
class ParameterSchema final {
    std::span<const ParameterDomain> domains_;
public:
    explicit ParameterSchema(std::span<const ParameterDomain> domains) noexcept : domains_(domains) {}
    bool valid() const noexcept {
        if (domains_.size()>64) return false;
        for (std::size_t i=0;i<domains_.size();++i)
            if (!domains_[i].valid() || (i && domains_[i-1].key>=domains_[i].key)) return false;
        return true;
    }
    const ParameterDomain* find(std::uint32_t key) const noexcept {
        for (const auto& d:domains_) if(d.key==key)return &d;
        return nullptr;
    }
    bool acceptsState(std::span<const ParameterState> values) const noexcept {
        if (!valid()) return false;
        std::size_t i=0;
        for (const auto& d:domains_) {
            if (d.kind==ParameterKind::trigger) continue;
            if(i==values.size() || values[i].key!=d.key || !d.accepts(values[i].value))return false;
            ++i;
        }
        return i==values.size();
    }
    // Sparse original presets are merged with constructor defaults, not with the
    // previous patch. Reject unknown, duplicate, unsorted or trigger entries.
    bool resolvePreset(std::span<const ParameterState> sparse,std::vector<ParameterState>& dest) const noexcept {
        try {
            if(!valid() || sparse.size()>domains_.size())return false;
            std::vector<ParameterState> complete;complete.reserve(domains_.size());
            std::size_t i=0;
            for(const auto& d:domains_){
                if(d.kind==ParameterKind::trigger)continue;
                if(i<sparse.size() && sparse[i].key<d.key)return false;
                float value=d.initial;
                if(i<sparse.size() && sparse[i].key==d.key){value=sparse[i].value;++i;}
                if(!d.accepts(value))return false;
                complete.push_back({d.key,value});
            }
            if(i!=sparse.size())return false;
            dest.swap(complete);return true;
        }catch(...){return false;}
    }
};
} // namespace retrorack
