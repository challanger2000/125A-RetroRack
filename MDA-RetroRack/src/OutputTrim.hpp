#pragma once
#include <cmath>
#include <array>
#include <charconv>
#include <optional>
#include <string_view>
namespace mda_rack::output_trim {
// 0 = mute; 0 < normalized <= 1 maps linearly in dB from -80 to 0.
// Exact unity is an identity path, not a limiter.
inline float gain(float normalized) noexcept {
    if(normalized<=0.f)return 0.f;
    if(normalized>=1.f)return 1.f;
    return std::pow(10.f,4.f*(normalized-1.f));
}
inline float decibels(float normalized) noexcept {return 80.f*(normalized-1.f);}
// Invalid text must never select unity or otherwise change the current gain.
inline std::optional<float> parseDecibels(std::string_view value) noexcept {
    const auto trim=[](std::string_view s){
        constexpr std::string_view spaces=" \t\r\n";
        const auto first=s.find_first_not_of(spaces);
        if(first==std::string_view::npos)return std::string_view{};
        return s.substr(first,s.find_last_not_of(spaces)-first+1);
    };
    const auto lower=[](char c){return c>='A'&&c<='Z'?char(c-'A'+'a'):c;};
    value=trim(value);
    if(value.size()==4&&lower(value[0])=='m'&&lower(value[1])=='u'&&lower(value[2])=='t'&&lower(value[3])=='e')return 0.f;
    if(value.size()>=2&&lower(value[value.size()-2])=='d'&&lower(value.back())=='b'){
        value.remove_suffix(2);value=trim(value);
    }
    if(value.empty()||value.size()>32)return std::nullopt;
    std::array<char,32> buffer{};
    for(std::size_t i=0;i<value.size();++i)buffer[i]=value[i]==','?'.':value[i];
    const char* first=buffer.data();
    const char* last=first+value.size();
    if(*first=='+'){++first;if(first==last||*first=='-')return std::nullopt;}
    float db{};
    const auto result=std::from_chars(first,last,db,std::chars_format::fixed);
    if(result.ec!=std::errc{}||result.ptr!=last||!std::isfinite(db)||db< -80.f||db>0.f)return std::nullopt;
    return 1.f+db/80.f;
}
}
