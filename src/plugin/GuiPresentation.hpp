#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <string>
#include <string_view>
namespace retrorack::plugin::presentation {
inline constexpr int baseWidth=920,baseHeight=600,columns=6,minWidth=740,maxWidth=1400;
inline constexpr int headerHeight=106,cellHeight=116;
inline int scaledHeight(int width) noexcept {return (width*baseHeight+baseWidth/2)/baseWidth;}
inline bool fractionalUnitless(std::string_view unit,double min,double max,double step) noexcept {
    return unit.empty()&&min>=-1.0&&max<=1.0&&step>0.0&&step<1.0;
}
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
