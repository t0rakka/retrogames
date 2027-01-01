#pragma once
#include <mango/filesystem/file.hpp>
#include <sstream>

#ifdef __EMSCRIPTEN__
void mountArchive(void* data,unsigned size);
#endif

// One read-only mount for all runtime inputs. Saves and exports use native paths.
const mango::filesystem::Path& assets();

inline std::istringstream demoInput()
{
    mango::filesystem::File input(assets(),"demo.input");
    return std::istringstream(std::string(reinterpret_cast<const char*>(input.data()),input.size()));
}
