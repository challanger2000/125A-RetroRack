#include "BridgeProvider.hpp"
#include "BridgeCatalog.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>
#include <stdexcept>
#include "PackedOriginals.hpp"
namespace retrorack::plugin {
namespace {
struct VerifiedLibrary final {
    HANDLE file=INVALID_HANDLE_VALUE;
    HMODULE library=nullptr;
    void close() noexcept {if(library){FreeLibrary(library);library=nullptr;}if(file!=INVALID_HANDLE_VALUE){CloseHandle(file);file=INVALID_HANDLE_VALUE;}}
    explicit VerifiedLibrary(const std::filesystem::path& path,std::string_view expected){
        try {
            if(!path.is_absolute()||expected.size()!=64)throw std::runtime_error("engine identity invalid");
            file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("Private effect engine missing");
            LARGE_INTEGER size{};if(!GetFileSizeEx(file,&size)||size.QuadPart<=0||size.QuadPart>16*1024*1024)throw std::runtime_error("engine size");
            std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size.QuadPart));DWORD total=0,n=static_cast<DWORD>(bytes.size());
            while(total<n){DWORD got=0;if(!ReadFile(file,bytes.data()+total,n-total,&got,nullptr)||!got)throw std::runtime_error("engine read");total+=got;}
            BCRYPT_ALG_HANDLE alg=nullptr;if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)throw std::runtime_error("engine SHA provider");
            std::array<std::uint8_t,32> hash{};auto result=BCryptHash(alg,nullptr,0,bytes.data(),n,hash.data(),static_cast<ULONG>(hash.size()));auto closed=BCryptCloseAlgorithmProvider(alg,0);
            if(result<0||closed<0)throw std::runtime_error("engine SHA failure");
            std::string hex;hex.reserve(64);constexpr char chars[]="0123456789abcdef";for(auto h:hash){hex+=chars[h>>4];hex+=chars[h&15];}if(hex!=expected)throw std::runtime_error("Private effect engine SHA256 mismatch");
            library=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);if(!library)throw std::runtime_error("Private effect engine load failed");
            std::vector<wchar_t> loaded(32768);auto len=GetModuleFileNameW(library,loaded.data(),static_cast<DWORD>(loaded.size()));if(!len||len>=loaded.size())throw std::runtime_error("engine mapped path");
            HANDLE actual=CreateFileW(loaded.data(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);if(actual==INVALID_HANDLE_VALUE)throw std::runtime_error("engine mapped file");
            BY_HANDLE_FILE_INFORMATION a{},b{};bool same=GetFileInformationByHandle(file,&a)&&GetFileInformationByHandle(actual,&b)&&a.dwVolumeSerialNumber==b.dwVolumeSerialNumber&&a.nFileIndexHigh==b.nFileIndexHigh&&a.nFileIndexLow==b.nFileIndexLow;CloseHandle(actual);if(!same)throw std::runtime_error("engine mapped identity mismatch");
        }catch(...){close();throw;}
    }
    ~VerifiedLibrary(){close();}
    VerifiedLibrary(const VerifiedLibrary&)=delete;
    VerifiedLibrary& operator=(const VerifiedLibrary&)=delete;
    template<class T>T proc(const char* name){auto p=GetProcAddress(library,name);if(!p)throw std::runtime_error("engine export missing");return reinterpret_cast<T>(p);}
};
struct Api final {
    using U=std::uint32_t;
    // Last member destroyed: keep staged originals until the engine and
    // all reset/module handles have been released.
    std::shared_ptr<archive::PackedOriginals> originals;
    VerifiedLibrary image;
    std::unique_ptr<VerifiedLibrary> resetImage;
    int (*reset)(const void*,const void*,U)=nullptr;
    void* (*originalImage)(const void*,const void*,U)=nullptr;
    U (*version)();
    const std::uint8_t* (*catalog)(U*);
    void* (*create)(const wchar_t*,U,int,const float*,U);
    void (*destroy)(void*);
    int (*set)(void*,U,float);
    int (*trigger)(void*,U);
    void (*tempo)(void*,float);
    int (*render)(void*,float*);
    Api(const std::filesystem::path& p,std::string_view hash,std::string_view resetHash,std::string_view archiveHash):image(p,hash),
      version(image.proc<decltype(version)>("rr_version")),catalog(image.proc<decltype(catalog)>("rr_catalog")),create(image.proc<decltype(create)>("rr_create")),destroy(image.proc<decltype(destroy)>("rr_destroy")),set(image.proc<decltype(set)>("rr_set")),trigger(image.proc<decltype(trigger)>("rr_trigger")),tempo(image.proc<decltype(tempo)>("rr_tempo")),render(image.proc<decltype(render)>("rr_render")){
        if(version()!=1)throw std::runtime_error("engine ABI version");
        if(resetHash.empty()){
            // Public synthetic fixture supplies its own reset, no private image access.
            reset=image.proc<decltype(reset)>("rr_reset");
        }else{
            resetImage=std::make_unique<VerifiedLibrary>(p.parent_path()/L"RetroRackReset.dll",resetHash);
            auto v=resetImage->proc<U(*)()>("rr_reset_version");
            if(v()!=2)throw std::runtime_error("reset ABI version");
            reset=resetImage->proc<decltype(reset)>("rr_reset");
            originalImage=resetImage->proc<decltype(originalImage)>("rr_reset_image");
            originals=archive::PackedOriginals::open(p.parent_path()/L"RetroRack.dat",archiveHash);
        }
    }
    std::unique_ptr<VerifiedLibrary> verifyOriginal(void* handle,U index,const std::array<std::uint8_t,32>& hash){
        if(!originalImage)return {};
        auto mapped=originalImage(image.library,handle,index);
        if(!mapped)throw std::runtime_error("original image unavailable");
        std::vector<wchar_t> path(32768);
        auto n=GetModuleFileNameW(static_cast<HMODULE>(mapped),path.data(),static_cast<DWORD>(path.size()));
        if(!n||n>=path.size())throw std::runtime_error("original mapped path");
        std::string hex;hex.reserve(64);constexpr char chars[]="0123456789abcdef";
        for(auto h:hash){hex+=chars[h>>4];hex+=chars[h&15];}
        auto verified=std::make_unique<VerifiedLibrary>(std::filesystem::path(path.data()),hex);
        if(verified->library!=static_cast<HMODULE>(mapped))throw std::runtime_error("original mapped identity mismatch");
        return verified;
    }
};
class Module final:public RackModule {
    std::shared_ptr<Api> api_;void* handle_;std::uint32_t index_;
    std::unique_ptr<VerifiedLibrary> original_;
public:
    Module(std::uint64_t id,std::shared_ptr<Api> api,const wchar_t* dir,std::uint32_t index,int rate,const std::vector<float>& values,const std::array<std::uint8_t,32>& originalHash):RackModule(id),api_(std::move(api)),handle_(api_->create(dir,index,rate,values.data(),static_cast<std::uint32_t>(values.size()))),index_(index){
        if(!handle_)throw std::runtime_error("effect construction rejected");
        try{original_=api_->verifyOriginal(handle_,index_,originalHash);}
        catch(...){api_->destroy(handle_);throw;}
    }
    ~Module()override{api_->destroy(handle_);}
    bool setParameter(std::uint32_t key,float v)noexcept override{return api_->set(handle_,key,v)!=0;}
    bool trigger(std::uint32_t key)noexcept override{return api_->trigger(handle_,key)!=0;}
    void setTempo(float v)noexcept override{api_->tempo(handle_,v);}
    bool resetDSP()noexcept override{return api_->reset(api_->image.library,handle_,index_)!=0;}
    void render(QuantumStream::Block& b)noexcept override{if(!api_->render(handle_,b.data()))markRenderFailure();}
};
class BridgeBackend final:public Backend {
    std::shared_ptr<Api> api_;std::filesystem::path dir_;std::vector<EffectDescription> list_;
public:
    BridgeBackend(const std::filesystem::path& resources,std::string_view hash,std::string_view resetHash,std::string_view archiveHash):api_(std::make_shared<Api>(resources/L"RetroRackEngine.dll",hash,resetHash,archiveHash)),dir_(api_->originals?api_->originals->directory():resources/L"OriginalFX"){
        std::uint32_t n=0;const auto* p=api_->catalog(&n);if(!p||!n||n>1048576)throw std::runtime_error("engine catalog unavailable");list_=bridge::parseCatalog({p,n});
    }
    const std::vector<EffectDescription>& effects()const noexcept override{return list_;}
    bool supportsRate(int rate)const noexcept override{return rate==44100||rate==48000||rate==96000;}
    std::shared_ptr<RackModule> create(const ModuleState& m,int rate)override{
        const auto* d=find(m);if(!supportsRate(rate)||!d||!d->matches(m))throw std::runtime_error("effect state rejected");
        std::vector<float> vals;vals.reserve(m.parameters.size());for(auto v:m.parameters)vals.push_back(v.value);
        return std::make_shared<Module>(m.id,api_,dir_.c_str(),static_cast<std::uint32_t>(d-list_.data()),rate,vals,d->imageHash);
    }
};
class UnavailableBackend final:public Backend {
    std::vector<EffectDescription> empty_;std::string error_;
public:
    explicit UnavailableBackend(std::string error):error_(std::move(error)){}
    const std::vector<EffectDescription>& effects()const noexcept override{return empty_;}
    bool supportsRate(int r)const noexcept override{return r==44100||r==48000||r==96000;}
    std::shared_ptr<RackModule> create(const ModuleState&,int)override{throw std::runtime_error(error_);}
    const char* diagnostic()const noexcept override{return error_.c_str();}
};
}
std::filesystem::path resourceDirectory(){
    HMODULE self=nullptr;static int anchor=0;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&anchor),&self))throw std::runtime_error("plugin location unavailable");
    std::vector<wchar_t> path(32768);auto n=GetModuleFileNameW(self,path.data(),static_cast<DWORD>(path.size()));if(!n||n>=path.size())throw std::runtime_error("plugin path unavailable");
    return std::filesystem::path(path.data()).parent_path().parent_path()/L"Resources";
}
std::unique_ptr<Backend> loadBridgeBackend(const std::filesystem::path& resources,std::string_view sha,std::string_view resetSha,std::string_view archiveSha){return std::make_unique<BridgeBackend>(resources,sha,resetSha,archiveSha);}
std::unique_ptr<Backend> createBackend(){try{return loadBridgeBackend(resourceDirectory(),RETRO_ENGINE_SHA256,RETRO_RESET_SHA256,RETRO_ARCHIVE_SHA256);}catch(const std::exception& e){return std::make_unique<UnavailableBackend>(e.what());}}
}
