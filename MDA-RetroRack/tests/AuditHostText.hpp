#pragma once
// Actual public VST3 parameter-string conversion and application.
static int auditHostText(const char* module){
    unsigned reproduced=0,preserved=0,controls=0,harnessErrors=0;
    Host h(module);require(h.recall(project(.75f,.5f)),"text baseline project");h.start();
    auto parse=[&](ParamID id,std::u16string_view input,ParamValue& value){
        String128 text{};require(input.size()<128,"text fixture size");
        for(unsigned i=0;i<input.size();++i)text[i]=static_cast<TChar>(input[i]);
        return h.controller->getParamValueByString(id,text,value);
    };
    auto test=[&](ParamID id,double initial,std::u16string_view input,double expected,bool valid){
        require(h.controller->setParamNormalized(id,initial)==kResultOk,"text initial edit");
        auto before=h.state().data;ParamValue value=-1;
        const auto result=parse(id,input,value);
        if(result==kResultOk)require(h.controller->setParamNormalized(id,value)==kResultOk,"apply returned text value");
        auto after=h.state().data;
        if(valid){
            require(result==kResultOk&&std::abs(value-expected)<1e-6&&before!=after,"valid text control");
            ++controls;return;
        }
        const bool unchanged=before==after;
        if(unchanged)++preserved;else ++reproduced;
        const std::string ascii(input.begin(),input.end());
        std::printf("HOST_TEXT id=%u input=%s result=%d parsed=%.9g state_unchanged=%d\n",unsigned(id),ascii.c_str(),int(result),value,int(unchanged));
    };
    try{
        for(auto id:{h.lane,h.master,h.trim}){
            for(auto input:{u".",u"12..3",u"junk",u"45%%",u"12abc",u"101%"})test(id,.75,input,.75,false);
            test(id,.75,u"0%",0,true);
        }
        for(auto input:{u"junk",u"2",u"12..3"})test(h.bypass,1.,input,1.,false);
        test(h.bypass,1.,u"Off",0.,true);
    }catch(const std::exception& e){++harnessErrors;std::fprintf(stderr,"HOST_TEXT_HARNESS_ERROR %s\n",e.what());}
    h.close();
    std::printf("HOST_TEXT_RESULT reproduced=%u no_defect=%u controls=%u harness_errors=%u\n",reproduced,preserved,controls,harnessErrors);
    return reproduced||harnessErrors||reproduced+preserved!=21||controls!=4?1:0;
}
