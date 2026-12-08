#pragma once
#include "../Catalog.hpp"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <algorithm>
#include <string_view>

namespace mda_rack::plugin {
// Presentation only. Never reorder the underlying Fx enum or catalog:
// those indices are serialized in rack files and identify automation.
struct MenuEffect { std::string_view category; Fx type; };
inline constexpr MenuEffect menuEffects[]{
    {"Delay",Fx::Delay},{"Delay",Fx::DubDelay},{"Delay",Fx::Looplex},
    {"Distortion",Fx::Bandisto},{"Distortion",Fx::Combo},{"Distortion",Fx::Degrade},{"Distortion",Fx::Overdrive},
    {"Dynamics",Fx::DeEss},{"Dynamics",Fx::Dynamics},{"Dynamics",Fx::Limiter},{"Dynamics",Fx::MultiBand},{"Dynamics",Fx::Transient},
    {"Filter / EQ",Fx::Loudness},{"Filter / EQ",Fx::RezFilter},{"Filter / EQ",Fx::Splitter},
    {"Generators",Fx::BeatBox},{"Generators",Fx::Shepard},{"Generators",Fx::TestTone},
    {"Modulation",Fx::Leslie},{"Modulation",Fx::RingMod},{"Modulation",Fx::ThruZero},
    {"Pitch / Synthesis",Fx::Detune},{"Pitch / Synthesis",Fx::RePsycho},{"Pitch / Synthesis",Fx::SubSynth},{"Pitch / Synthesis",Fx::Tracker},
    {"Reverb",Fx::Ambience},
    {"Stereo",Fx::Image},{"Stereo",Fx::RoundPan},{"Stereo",Fx::Stereo},
    {"Utility",Fx::Dither},{"Utility",Fx::Envelope},{"Utility",Fx::SpecMeter},
    {"Vocoder",Fx::TalkBox},{"Vocoder",Fx::VocInput},{"Vocoder",Fx::Vocoder}
};
constexpr std::string_view menuEffectName(Fx type) noexcept {
    return type==Fx::Ambience ? std::string_view{"Ambience (Reverb)"} : effects[static_cast<std::size_t>(type)].name;
}
constexpr bool validMenuEffects() noexcept {
    if(std::size(menuEffects)!=std::size(effects))return false;
    std::array<bool,std::size(effects)> seen{};
    for(std::size_t i=0;i<std::size(menuEffects);++i){
        const auto& item=menuEffects[i];
        const auto k=static_cast<std::size_t>(item.type);
        if(k>=seen.size()||seen[k]||effects[k].type!=item.type||item.category.empty())return false;
        seen[k]=true;
        if(i>0){
            const auto& prev=menuEffects[i-1];
            if(prev.category>item.category)return false;
            if(prev.category==item.category&&menuEffectName(prev.type)>=menuEffectName(item.type))return false;
        }
    }
    return true;
}
static_assert(validMenuEffects(),"Every effect must appear exactly once in sorted categories");
inline juce::PopupMenu makeEffectPopupMenu(){
    auto str=[](std::string_view s){return juce::String::fromUTF8(s.data(),static_cast<int>(s.size()));};
    juce::PopupMenu menu;
    std::size_t i=0;
    while(i<std::size(menuEffects)){
        const auto category=menuEffects[i].category;
        juce::PopupMenu sub;
        do{
            const auto type=menuEffects[i].type;
            sub.addItem(static_cast<int>(type)+1,str(menuEffectName(type)));
            ++i;
        }while(i<std::size(menuEffects)&&menuEffects[i].category==category);
        menu.addSubMenu(str(category),std::move(sub));
    }
    return menu;
}
}
