#include "GuiPresentation.hpp"
#include <cstdio>
#include <cstdlib>
using retrorack::plugin::presentation::parseValue;
int main(){for(auto s:{"+-1 dB","++1 dB","-+1 dB","--1 dB","+","-","+ -1 dB"})if(parseValue(s,"dB",-50,20)){std::fprintf(stderr,"invalid text accepted: %s\n",s);return 1;}if(parseValue("+1 dB","dB",-50,20)!=1.0||parseValue("-1 dB","dB",-50,20)!=-1.0||parseValue("+1,25 dB","dB",-50,20)!=1.25)return 2;std::puts("strict signed value text PASS");}
