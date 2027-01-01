#pragma once
#include <mango/filesystem/file.hpp>
#include <memory>
#include <cstdlib>
#include <stdexcept>
#ifdef __EMSCRIPTEN__
namespace engine
{
    // Path and all open File mappings borrow the downloaded bytes.
    class Archive
    {
        std::unique_ptr<void,decltype(&std::free)> bytes;
        mango::filesystem::Path root;

    public:
        Archive(void* data,unsigned size)
            :bytes(data,std::free),
             root(mango::ConstMemory(static_cast<const mango::u8*>(data),size),".hbs") {}

        const mango::filesystem::Path& path() const { return root; }
    };
}
#else
#include <filesystem>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace engine
{
namespace fs = std::filesystem;
inline fs::path executable()
{
#ifdef _WIN32
    wchar_t path[32768];
    auto size=GetModuleFileNameW(nullptr,path,32768);
    if(!size || size>=32768)throw std::runtime_error("Cannot locate executable");
    return path;
#elif defined(__APPLE__)
    uint32_t size=0;
    _NSGetExecutablePath(nullptr,&size);
    std::string path(size,'\0');
    if(_NSGetExecutablePath(path.data(),&size))throw std::runtime_error("Cannot locate executable");
    return fs::canonical(path.c_str());
#else
    return fs::read_symlink("/proc/self/exe");
#endif
}

inline mango::filesystem::Path assetPath(const fs::path& archive,const fs::path& fallback)
{
    auto path=executable().parent_path()/archive;
    if(!fs::exists(path))path=fallback;
    auto utf8=path.generic_u8string();
    return mango::filesystem::Path(std::string(utf8.begin(),utf8.end())+"/");
}
}
#endif
