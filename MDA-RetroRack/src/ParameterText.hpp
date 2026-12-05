#pragma once
#include <charconv>
#include <cmath>
#include <optional>
#include <string_view>

namespace mda_rack::parameter_text {
inline std::string_view trim(std::string_view s) noexcept {
    constexpr std::string_view spaces=" \t\r\n";
    const auto first=s.find_first_not_of(spaces);
    return first==std::string_view::npos?std::string_view{}:
        s.substr(first,s.find_last_not_of(spaces)-first+1);
}
// Accept a complete decimal percentage, with at most one optional suffix.
// Invalid input cannot be confused with the valid value zero.
inline std::optional<double> percent(std::string_view s) noexcept {
    s=trim(s);
    if(!s.empty()&&s.back()=='%'){s.remove_suffix(1);s=trim(s);}
    if(s.empty()||s.size()>32||s.find_first_not_of("0123456789.")!=std::string_view::npos)return std::nullopt;
    double v{};
    const auto r=std::from_chars(s.data(),s.data()+s.size(),v,std::chars_format::fixed);
    if(r.ec!=std::errc{}||r.ptr!=s.data()+s.size()||!std::isfinite(v)||v<0.||v>100.)return std::nullopt;
    return v;
}
}
