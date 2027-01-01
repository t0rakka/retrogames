// Only linked into the game's private static mango-image. Mango 3.19
// calls these built-in registrars even with all optional formats disabled.
#include <mango/core/memory.hpp>

namespace mango::image
{
    const char* detectImageCodecPNM(ConstMemory) { return nullptr; }
    void registerImageCodecTGA() {}
    void registerImageCodecPKM() {}
    void registerImageCodecDDS() {}
    void registerImageCodecBMP() {}
    void registerImageCodecCEL() {}
    void registerImageCodecPCX() {}
    void registerImageCodecHDR() {}
    void registerImageCodecGIF() {}
    void registerImageCodecKTX() {}
    void registerImageCodecPVR() {}
    void registerImageCodecASTC() {}
    void registerImageCodecZPNG() {}
    void registerImageCodecSGI() {}
    void registerImageCodecPNM() {}
    void registerImageCodecQOI() {}
    void registerImageCodecPIC() {}
    void registerImageCodecRAW() {}
}
