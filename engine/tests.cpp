#include "canvas.hpp"
#include "presentation.hpp"
#include <array>
#include <stdexcept>

static void check(bool valid,const char* message)
{
    if(!valid)throw std::runtime_error(message);
}

int main()
{
    using Scene=engine::SpriteCanvas<8,6,4>;
    Scene scene;
    constexpr uint32_t pixels[]={0xff123456,0xffabcdef};
    engine::Tile tile{0,2,1,2};
    scene.stamp(pixels,tile,-1,0,2,1,true);
    check(scene.image[0]==0x123456,"mirrored source after left clipping");
    scene.gpu=true;
    scene.scenery=Scene::deck;
    // The bottom of the stamp crosses into the HUD, which has no coverage rows.
    scene.stamp(pixels,tile,0,3,2,3,true);
    check(scene.batch.size()==1 && scene.batch.front().sw==-2,"signed sprite width");
    scene.below=true;
    check(scene.visibility(24)==0,"under cover");
    scene.below=false;
    check(scene.visibility(24)==255,"above cover");
    scene.textStrip(0,4,8,2,14);
    check(scene.batch.back().pitch==14,"independent text strip");
    size_t written=0;
    scene.upload([&](size_t offset,const void*,size_t bytes){
        check(offset==written,"noncontiguous scene storage");
        written+=bytes;
    });
    check(written==scene.storageBytes() && written==2*8*4*4+2*48,"plane and sprite sizes");

    scene.clearBatch();
    scene.beam({0,0},{6,0},{.intensity=0});
    check(scene.beams.strips.empty(),"zero power");
    scene.beam({0,0},{6,0});
    scene.box(0,1,2,2,0xffffff);
    scene.beam({2,2},{2,2},{.radius=2,.glow=3});
    scene.beam({6,2},{1,1});
    scene.box(0,3,1,1,0xffffff);
    check(scene.beams.strips.size()==3 && scene.beams.strips[1].row==49 &&
          scene.beams.strips[1].width==31 && scene.beams.height==129,"strip packing");
    unsigned next=0;
    constexpr unsigned indices[]={2,0,4,6,1};
    scene.drawBatch([&](bool beam,unsigned first,unsigned count) {
        check(next<5 && count==1 && first==indices[next++] && beam==(first>=2),"beam ordering");
    });
    check(next==5,"lost sprites");
    check(scene.storageBytes()==2*Scene::planeBytes+8*48,"beam storage layout");
    scene.clearBatch();
    check(scene.beams.strips.empty() && scene.beams.height==0,"beam reset");

    scene.gpu=false;
    scene.limit=2;
    std::fill(scene.image.begin(),scene.image.end(),0);
    scene.beam({0,0},{0,0},{.color={1,0,0},.glow=6});
    check(scene.image[0]==0xff0000 && scene.image[3]>0 &&
          !(scene.image[3]&0xffff) && !scene.image[16],"clipped red flare");

    auto box=engine::fit(1920,1080,320,240);
    check(box.x==240 && box.y==0 && box.width==1440 && box.height==1080,"aspect ratio");
    engine::History<int> history;
    check(history.advance(1,0,.02f).tail==0,"first frame");
    auto previous=history.advance(2,0,.02f);
    check(previous.image==1 && previous.tail>0,"phosphor persistence");
    check(history.advance(2,0,.02f).tail==0,"attachment reuse");
    check(history.advance(1,1,.02f).tail==0,"mode change");
    history.reset();
    check(history.advance(2,1,.02f).tail==0,"explicit reset");
}
