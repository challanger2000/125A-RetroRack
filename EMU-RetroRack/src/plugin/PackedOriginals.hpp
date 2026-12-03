#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>
#include <juce_core/juce_core.h>
#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace retrorack::plugin::archive {
// Only these exact basenames may be staged. No archive-provided path is
// used for filesystem writes. The private payload is never part of CI.
inline constexpr std::array<const wchar_t*,23> names{
    L"BigReverb2.dll",L"BigReverb3.dll",L"Chorus.dll",L"ChorusDelayMono.dll",
    L"Compressor.dll",L"Delay.dll",L"DelayBPM.dll",L"DelayMono.dll",
    L"EQ1Band.dll",L"EQ4Band.dll",L"EarlyReflections.dll",L"Flanger.dll",
    L"FlangerBPM.dll",L"Growl.dll",L"Limiter.dll",L"MonoVerbLite.dll",
    L"Phaser.dll",L"PitchShifter.dll",L"RingMod.dll",L"SP12.dll",
    L"TremulatorBPM.dll",L"Tube.dll",L"Twin.dll"};
inline constexpr std::size_t maxBytes=16*1024*1024;

class FileHandle final {
    HANDLE value_;
public:
    explicit FileHandle(HANDLE value):value_(value){}
    ~FileHandle(){if(value_!=INVALID_HANDLE_VALUE)CloseHandle(value_);}
    FileHandle(const FileHandle&)=delete;
    FileHandle& operator=(const FileHandle&)=delete;
    HANDLE get()const noexcept{return value_;}
    bool valid()const noexcept{return value_!=INVALID_HANDLE_VALUE;}
};
inline std::vector<std::uint8_t> readBounded(HANDLE file){
    LARGE_INTEGER size{};
    if(!GetFileSizeEx(file,&size)||size.QuadPart<=0||size.QuadPart>static_cast<LONGLONG>(maxBytes))
        throw std::runtime_error("Effect archive file size invalid");
    std::vector<std::uint8_t> data(static_cast<std::size_t>(size.QuadPart));
    DWORD total=0,n=static_cast<DWORD>(data.size());
    while(total<n){DWORD got=0;if(!ReadFile(file,data.data()+total,n-total,&got,nullptr)||!got)throw std::runtime_error("Effect archive file read failed");total+=got;}
    return data;
}
inline std::string sha256(const std::vector<std::uint8_t>& data){
    BCRYPT_ALG_HANDLE alg=nullptr;
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)throw std::runtime_error("Effect archive SHA provider");
    std::array<std::uint8_t,32> hash{};
    const auto rc=BCryptHash(alg,nullptr,0,const_cast<PUCHAR>(data.data()),static_cast<ULONG>(data.size()),hash.data(),static_cast<ULONG>(hash.size()));
    const auto closed=BCryptCloseAlgorithmProvider(alg,0);
    if(rc<0||closed<0)throw std::runtime_error("Effect archive SHA failed");
    std::string hex;hex.reserve(64);constexpr char chars[]="0123456789abcdef";
    for(auto h:hash){hex+=chars[h>>4];hex+=chars[h&15];}return hex;
}
inline void writeNew(const std::filesystem::path& path,const std::vector<std::uint8_t>& data){
    FileHandle file(CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    if(!file.valid())throw std::runtime_error("Cannot stage effect archive");
    DWORD total=0,n=static_cast<DWORD>(data.size());
    while(total<n){DWORD written=0;if(!WriteFile(file.get(),data.data()+total,n-total,&written,nullptr)||!written)throw std::runtime_error("Cannot write staged effect");total+=written;}
}
class PackedOriginals final {
    std::filesystem::path directory_;
    std::vector<std::unique_ptr<FileHandle>> locked_;
    PackedOriginals()=default;
    void extract(const std::vector<std::uint8_t>& data){
        juce::MemoryInputStream input(data.data(),data.size(),false);
        juce::ZipFile zip(input);
        if(zip.getNumEntries()!=static_cast<int>(names.size()))throw std::runtime_error("Effect archive entry count invalid");
        std::size_t total=0;
        for(auto name:names){
            const auto* entry=zip.getEntry(juce::String(name),false);
            if(!entry||entry->isSymbolicLink||entry->uncompressedSize<=0||
                entry->uncompressedSize>static_cast<juce::int64>(maxBytes-total))
                throw std::runtime_error("Effect archive entry invalid");
            total+=static_cast<std::size_t>(entry->uncompressedSize);
        }
        const auto root=std::filesystem::path(juce::File::getSpecialLocation(juce::File::tempDirectory).getFullPathName().toWideCharPointer());
        for(int i=0;i<8;++i){
            auto candidate=root/(std::wstring(L"125A-RetroRack-")+juce::Uuid().toString().toWideCharPointer());
            if(CreateDirectoryW(candidate.c_str(),nullptr)){directory_=std::move(candidate);break;}
        }
        if(directory_.empty())throw std::runtime_error("Cannot create effect staging directory");
        for(auto name:names){
            const auto* entry=zip.getEntry(juce::String(name),false);
            std::unique_ptr<juce::InputStream> stream(zip.createStreamForEntry(*entry));
            if(!stream)throw std::runtime_error("Cannot read effect archive entry");
            std::vector<std::uint8_t> bytes(static_cast<std::size_t>(entry->uncompressedSize));
            std::size_t read=0;
            while(read<bytes.size()){
                const auto n=stream->read(bytes.data()+read,static_cast<int>(bytes.size()-read));
                if(n<=0)throw std::runtime_error("Truncated effect archive entry");
                read+=static_cast<std::size_t>(n);
            }
            char extra{};
            if(stream->read(&extra,1)!=0)throw std::runtime_error("Oversized effect archive entry");
            const auto path=directory_/name;
            writeNew(path,bytes);
            // Deny modification/deletion while any engine can load this file.
            // Verify the exact bytes again AFTER acquiring the read lock.
            auto lock=std::make_unique<FileHandle>(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
            if(!lock->valid()||readBounded(lock->get())!=bytes)throw std::runtime_error("Staged effect identity mismatch");
            locked_.push_back(std::move(lock));
        }
    }
public:
    ~PackedOriginals(){
        locked_.clear();
        if(!directory_.empty()){std::error_code ec;std::filesystem::remove_all(directory_,ec);}
    }
    const std::filesystem::path& directory()const noexcept{return directory_;}
    // Called only during backend construction, never during audio processing.
    // Each process shares one verified extraction per source archive and hash.
    // A weak cache cannot keep files alive after the last engine releases them.
    static std::shared_ptr<PackedOriginals> open(const std::filesystem::path& path,std::string_view expected){
        if(!path.is_absolute()||expected.size()!=64)throw std::runtime_error("Effect archive identity invalid");
        using Key=std::pair<std::filesystem::path,std::string>;
        static std::mutex mutex;
        static std::map<Key,std::weak_ptr<PackedOriginals>> cache;
        const std::lock_guard guard(mutex);
        // Verify even when another instance has already staged this archive.
        FileHandle file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
        if(!file.valid())throw std::runtime_error("RetroRack.dat missing");
        auto data=readBounded(file.get());
        if(sha256(data)!=expected)throw std::runtime_error("RetroRack.dat SHA256 mismatch");
        for(auto i=cache.begin();i!=cache.end();){if(i->second.expired())i=cache.erase(i);else ++i;}
        const Key key{path,std::string(expected)};
        if(auto i=cache.find(key);i!=cache.end())if(auto shared=i->second.lock())return shared;
        auto result=std::shared_ptr<PackedOriginals>(new PackedOriginals);
        result->extract(data);
        cache[key]=result;
        return result;
    }
};
}
