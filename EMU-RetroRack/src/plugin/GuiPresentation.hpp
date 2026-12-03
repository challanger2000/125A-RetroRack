#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <string>
#include <string_view>
#include <optional>
#include <cstdint>
namespace retrorack::plugin::presentation {
inline constexpr int baseWidth=920,baseHeight=600,columns=6,minWidth=740,maxWidth=1400;
inline constexpr int headerHeight=106,cellHeight=116;
inline constexpr int fieldWidth=132,fieldHeight=22,labelHeight=34;
inline int scaledHeight(int width) noexcept {return (width*baseHeight+baseWidth/2)/baseWidth;}
inline bool fractionalUnitless(std::string_view unit,double min,double max,double step) noexcept {
    return unit.empty()&&min>=-1.0&&max<=1.0&&step>0.0&&step<1.0;
}
inline std::string_view trim(std::string_view v) noexcept {while(!v.empty()&&(v.front()==' '||v.front()=='\t'))v.remove_prefix(1);while(!v.empty()&&(v.back()==' '||v.back()=='\t'))v.remove_suffix(1);return v;}
inline std::string_view displayUnit(std::string_view unit) noexcept {if(unit=="msec")return "ms";if(unit=="sec")return "s";if(unit==": 1")return ":1";return unit;}
inline std::optional<double> parseValue(std::string_view input,std::string_view unit,double lo,double hi){
    auto v=trim(input);unit=displayUnit(unit);
    if(!unit.empty()&&v.ends_with(unit))v=trim(v.substr(0,v.size()-unit.size()));
    if(v.empty()||v.size()>64)return {};
    std::string normalized(v);if(std::count(normalized.begin(),normalized.end(),',')>1|| (normalized.find(',')!=std::string::npos&&normalized.find('.')!=std::string::npos))return {};
    std::replace(normalized.begin(),normalized.end(),',','.');
    if(normalized.front()=='+'){normalized.erase(0,1);if(normalized.empty()||normalized.front()=='-'||normalized.front()=='+')return {};}
    if(normalized.empty())return {};
    double value{};auto parsed=std::from_chars(normalized.data(),normalized.data()+normalized.size(),value,std::chars_format::general);
    if(parsed.ec!=std::errc{}||parsed.ptr!=normalized.data()+normalized.size()||!std::isfinite(value)||value<lo||value>hi)return {};
    return value;
}
inline std::optional<std::uint64_t> parseId(std::string_view s)noexcept {if(s.empty())return {};std::uint64_t v=0;const auto r=std::from_chars(s.data(),s.data()+s.size(),v);if(!v||r.ec!=std::errc{}||r.ptr!=s.data()+s.size())return {};return v;}
inline std::string formatValue(double value,std::string_view unit,bool fixedFraction=false){
    if(!std::isfinite(value))return "--";
    if(std::abs(value)<0.005)value=0;
    char chars[64]{};
    const auto result=std::to_chars(chars,chars+sizeof chars,value,std::chars_format::fixed,2);
    if(result.ec!=std::errc{})return "--";
    std::string text(chars,result.ptr);
    if(!fixedFraction){while(!text.empty()&&text.back()=='0')text.pop_back();if(!text.empty()&&text.back()=='.')text.pop_back();}
    if(unit==": 1")return text+":1";
    if(unit=="msec")unit="ms";
    if(unit=="sec")unit="s";
    if(!unit.empty()){text+=' ';text.append(unit);}
    return text;
}
}
