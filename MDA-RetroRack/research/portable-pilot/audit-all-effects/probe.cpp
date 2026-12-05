#include "fixture.hpp"
#include "all_effects.inc"
int main(){try{allEffectsTest("stand-in");return 0;}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}}
