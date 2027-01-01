#include "assets.hpp"
#include <engine/assets.hpp>
#ifdef __EMSCRIPTEN__
#include <optional>

static std::optional<engine::Archive> archive;

void mountArchive(void* data,unsigned size)
{
    archive.emplace(data,size);
    for(auto name : {"commando.bin","art/title.jpg","demo.input"})
        if(!assets().isFile(name))throw std::runtime_error(std::string("Incomplete archive. Missing ")+name);
}

const mango::filesystem::Path& assets()
{
    return archive->path();
}
#else
const mango::filesystem::Path& assets()
{
    static const auto root=[] {
        auto path=engine::assetPath(GAME_ARCHIVE,GAME_DATA);
        if(!path.isFile("commando.bin"))throw std::runtime_error("Missing commando.bin in game assets");
        return path;
    }();
    return root;
}
#endif
