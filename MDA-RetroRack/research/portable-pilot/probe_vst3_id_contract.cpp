#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <set>
#include <string>
#include <string_view>
static void check(bool b){if(!b)std::abort();}
static std::uint32_t hash(std::string_view s){std::uint32_t h=0;for(unsigned char c:s)h=h*31u+c;return h;}
int main(){
 constexpr unsigned lanes=2+32*14+1;
 std::array<std::uint32_t,lanes> ids{};
 std::set<std::uint32_t> raw,masked;
 unsigned changed=0;
 for(unsigned i=0;i<lanes;++i){
  auto key="mda.v1."+std::to_string(i);
  auto h=hash(key);auto m=h&0x7fffffffu;
  check(raw.insert(h).second);check(masked.insert(m).second);
  check(m!=0&&m!=0x70727374u&&m!=0x62797073u&&m!=0x6d646d00u);
  ids[i]=m;changed+=h!=m;
 }
 unsigned pair=0;
 for(unsigned i=0;i<lanes;++i)for(unsigned j=i+1;j<lanes;++j){check(ids[i]!=ids[j]);++pair;}
#ifdef NEGATIVE
 ids.back()=ids.front();
#endif
 std::set<std::uint32_t> actual(ids.begin(),ids.end());
 check(actual.size()==lanes);
 std::printf("PARAM_ID_MODEL lanes=%u unique_raw=%zu unique_masked=%zu pair_checks=%u mask_changed=%u reserved_collisions=0 PASS\n",lanes,raw.size(),masked.size(),pair,changed);
}
