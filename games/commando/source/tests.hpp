#pragma once
#include "intro.hpp"
#include "bridge_fixture.hpp"
#include "effects.hpp"
#include "wavetable.hpp"
#include <thread>

inline void check(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

inline void testIntro()
{
    Textures introArt{Textures::IntroOnly{}};
    Remix r{introArt};
    auto strip=[&](unsigned tick) {
        r.box(0,0,r.width,r.height,0);
        intro::scroll(r,tick);
        return r.image;
    };
    auto start=strip(0);
    check(start!=strip(1),"Intro scroller stopped");
    check(start==strip(intro::scrollTicks),"Intro scroller failed to wrap");
    intro::draw(r,0);
    auto bars=r.image;
    intro::draw(r,0,true);
    check(r.image!=bars,"Missing loading prompt");
    intro::draw(r,25,true);
    check(!std::equal(bars.begin(),bars.begin()+60*r.width,r.image.begin()),"Intro stalled while loading");
    intro::draw(r,25);
    check(!std::equal(bars.begin(),bars.begin()+60*r.width,r.image.begin()),"Intro background stopped");
}

inline void hashGame(uint32_t& hash, const Game& game)
{
    for (int i = 0x402; i < 0x505; ++i)
        if (i < 0x405 || (i >= 0x40d && i < 0x4c2) || i >= 0x4ea)
            hash = (hash ^ game.m[i]) * 16777619u;
}

inline void testBatch(Remix& scene,const Game& game)
{
    scene.gpu=true;
    scene.draw(game,false);
    check(!scene.batch.empty(),"Missing Vulkan commands");
    bool ground=false,painting=false,prompt=false,helpHint=false;
    for(const auto& strip:scene.beams.strips)
        check(strip.height==49 && strip.width>=strip.height && strip.first<=scene.batch.size(),"Invalid laser strip");
    for(const auto& q:scene.batch)
    {
        check(q.w>0 && q.h>0 && q.clip<=Raster::height,"Invalid draw extent");
        if(q.start==Raster::glowTile)
        {
            check(q.pitch>0 && q.h==2*q.pitch+1 && q.w>=q.h,"Invalid glow bounds");
            continue;
        }
        if(q.start==-1)continue;
        if(q.start==-4)
        {
            check(game.title() && scene.vectorTitle,"Unexpected title lettering");
            if(q.w==Remix::digitWidth)
            {
                check(q.y==363 && q.h==15 && q.pitch>=Remix::digitsRow && q.pitch<Remix::digitsRow+150,
                      "Invalid volume digit");
                continue;
            }
            check(q.w==640,"Invalid title strip width");
            if(q.h==40 && 2*q.y+q.h==Remix::height)prompt=true;
            else if(q.y==363 && q.h==15)helpHint=true;
            else check(false,"Invalid title text placement");
            continue;
        }
        if(q.start==-3)
        {
            painting=true;
            check(game.title() && q.w==Remix::paintingWidth && q.h==Remix::height,"Invalid title crop");
            continue;
        }
        if(q.start==-2)
        {
            check(q.sw==Raster::width && q.sh==Raster::field,"Invalid terrain plane");
            ground=true;
            continue;
        }
        check(q.start>=0 && q.sw && q.sh>0 && std::abs(q.sw)<=q.pitch,"Invalid tile");
        size_t end=q.start+(q.sh-1)*q.pitch+std::abs(q.sw);
        check(end<=scene.art.pixels.size(),"Texture read outside atlas");
    }
    check(painting==game.title(),"Missing title painting");
    if(game.title() && scene.vectorTitle)
    {
        check(helpHint,"Missing help prompt");
        if(scene.frame%60==0)check(prompt,"Missing centered start prompt");
        if(scene.frame%60==30)check(!prompt,"Start prompt did not blink off");
    }
    check(ground==(!game.title() && !game.textMode()),"Unexpected terrain layer");
}

inline void testRemixPoses()
{
    Game g;
    g.start();
    Remix r;
    auto& m=g.m;
    // Check both stride extremes and their mirrored shadow masks.
    const auto& art=r.art;
    for(int cell=0;cell<30;++cell)
    {
        int opaque=0;
        for(int y=0;y<64;++y)
        for(int x=0;x<64;++x)
        {
            int i=art.troops.start+y*art.troops.pitch+cell*64+x;
            if(!(art.pixels[i]>>24))continue;
            ++opaque;
            check(x>0 && x<63 && y>0 && y<63,"Clipped hero pose");
            for(int offset:{-1,1,-art.troops.pitch,art.troops.pitch})
                if(!(art.pixels[i+offset]>>24))
                    check(!(art.pixels[i]&0xe0e0e0),"Missing hero outline");
        }
        check(opaque>400,"Missing hero pose");
    }
    for(int flip:{0,1})
    {
        auto shadow=art.heroShadows;
        int diff=0;
        for(int y=0;y<24;++y)
        for(int x=0;x<96;++x)
        {
            int i=shadow.start+(flip*24+y)*shadow.pitch+x;
            diff+=art.pixels[i]!=art.pixels[i+2*96];
        }
        check(diff>20,"Hero shadow ignores stride");
    }

    // A held trigger can spawn several bullets, even across different slots.
    g.stick=111;
    g.m[0x45e]=0x90;
    r.advance(g);
    check(r.shot,"Missing first rifle burst");
    g.m[0x45f]=0x90;
    r.advance(g);
    check(!r.shot,"Second bullet restarted the burst");
    g.stick=127;
    r.advance(g);
    g.stick=111;
    g.m[0x460]=0x90;
    r.advance(g);
    check(r.shot,"New fire press did not rearm rifle");
    r.reset();
    // Keep slot 5 isolated at native pixel (240,152), including on blank frames.
    std::fill_n(&m[0x45d],16,255);
    std::fill_n(&m[0x492],11,0);
    m[0x412]=0;
    m[0x422]=132;
    m[0x432]=120;
    auto sample=[&](int state,int id,int age) {
        m[0x492]=state;
        m[0x462]=id;
        m[0x4b7]=age;
        std::fill(r.image.begin(),r.image.end(),0);
        r.actors(g);
        uint32_t hash=2166136261u;
        int filled=0;
        for(int y=110;y<180;++y)
        for(int x=200;x<280;++x)
        {
            auto c=r.image[y*Remix::width+x];
            filled+=c!=0;
            hash=(hash^c)*16777619u;
        }
        check(filled>400,"Missing Remix animation frame");
        return hash;
    };
    for(int age=0;age<24;++age)
        check(sample(6,255,age)==sample(6,0xbe,age),"Enemy death flicker");
    check(sample(6,255,0)!=sample(6,255,20),"Enemy fall");
    r.area=1;
    m[0x492]=0x1d;
    r.gpu=true;
    for(int age=0;age<20;++age)
    {
        m[0x4b7]=age;
        r.clearBatch();
        r.encounter(g,5,240,152,age<10?0xcb:0xcc);
        if(age<11)
            check(r.batch.size()==1 && r.batch.front().y+r.batch.front().h==157,
                  "Stage 2 gunner moved the trench edge");
        else check(r.batch.empty(),"Stage 2 gunner left a temporary foxhole");
    }
    r.area=3;
    r.scroll=6;
    for(int wy:{30,32,158,160})
    for(int age=0;age<20;++age)
    {
        m[0x4b7]=age;
        r.clearBatch();
        int y=wy-2*r.scroll;
        r.encounter(g,5,118,y,age<10?0xcb:0xcc);
        int bottom=(wy<96?37:155)-2*r.scroll;
        if(age<11)
            check(!r.batch.empty() && r.batch.front().y+r.batch.front().h==bottom &&
                  (age==0 || r.batch.size()==1),
                  "Fortress gunner crossed the sill");
        else check(r.batch.empty(),"Fortress gunner left a temporary foxhole");
    }
    r.clearBatch();
    r.encounter(g,5,106,152,0xcc);
    // At this scroll position the same screen location is still inside the fort.
    check(r.batch.empty(),"Fortress gunner reappeared");
    r.scroll=1035;
    r.encounter(g,5,106,152,0xcc);
    check(!r.batch.empty(),"Field gunner lost the pit animation");
    r.scroll=0;
    r.gpu=false;
    r.area=0;
    r.grove.push_back({240,152,0,42});
    check(sample(6,255,7)==sample(6,0xbf,7),"Canopy opacity flicker");
    r.grove.clear();
    auto windup=sample(13,0xce,1),pitch=sample(13,0xcf,4);
    auto release=sample(13,0xcf,8),follow=sample(13,0xce,16);
    check(windup!=pitch && pitch!=release && release!=follow,"Enemy throw");
}

inline void testRemixLayers()
{
    Game g;
    bridgeFixture(g);
    auto& m=g.m;
    Remix r;
    r.limit=Remix::field;
    r.ground(g);
    auto background=r.image;
    auto changes=[&](int priority) {
        m[0x43d]=priority;
        r.image=background;
        r.actors(g);
        int n=0;
        for(int y=154;y<207;y++)
        for(int x=290;x<350;x++)
        {
            int i=y*Remix::width+x;
            n+=r.image[i]!=background[i];
        }
        return n;
    };
    check(changes(255)==0,"Player or shadow leaks through overpass");
    check(changes(0)>400,"Traffic hidden on bridge deck");
    r.muzzle(320,2*r.scroll+190,2,true);
    r.image=background;
    r.drawParticles();
    check(r.image==background,"Muzzle flash leaked through the road");
    r.particles.fill({});
    r.scenery=176;
    r.trunk({320,120,0,42});
    r.scenery=0;
    int i=155*Remix::width+320;
    r.feet=160;
    check(r.visibility(i)==0,"Behind foreground");
    r.feet=190;
    check(r.visibility(i)==255,"In front of foreground");
    r.feet=0;

    r.previous[0]=0x98;
    r.steps[0]={300,2400,0};
    for(int x=302;x<=316;x+=2)r.footstep(g,0,x,2400,0x98);
    check(r.nextPuff==1,"Running dust");
    for(int k=0;k<30;k++)r.footstep(g,0,316,2400,0x98);
    check(r.nextPuff==1,"Stationary dust");
}

inline void testBloodTrails()
{
    Game g;
    g.start();
    Remix r;
    r.stains[0]={220,184,0,0,1,7,false,false};
    for(int tick=0;tick<1500;++tick)r.advanceBlood(g,0);
    check(r.stains[0].age>1500,"Pool disappeared during fortress fight");
    for(int slot:{0,5})
    {
        unsigned base=r.nextPrint;
        r.previous[slot]=0x98;
        r.steps[slot]={220,200,0};
        for(int y=200;y>=0;y-=4)r.footstep(g,slot,220,y,0x98);
        check(r.nextPrint==base+9,"Unexpected bloody trail length");
        const auto& left=r.prints[base];
        const auto& right=r.prints[base+1];
        check(left.x>220 && right.x<220 && left.strength>right.strength,"Boots did not alternate and fade");
        r.trackBlood(slot,220,200,0,2,false,false);
        check(r.boots[slot].wet,"Missed pool between strides");
        r.footstep(g,slot,220,200,0x98);
        check(!r.boots[slot].wet,"Blood transferred to a reused slot");
    }
    r.trackBlood(6,220,200,0,2,true,true);
    check(!r.boots[6].wet,"Blood transferred between deck and tunnel");
    r.clearBlood();
    check(!r.nextPrint && !r.prints[0].life && !r.stains[0].age,"Gore toggle left footprints");
}

inline void testScenery()
{
    Game g;
    g.boot();
    Remix r;
    r.limit=Remix::field;
    for(int area:{0,1,3})
    {
        g.newGame(area);
        auto draw=[&](int position) {
            g.m[0x403]=position/8;
            g.m[0x402]=position%8;
            r.clearBatch();
            r.ground(g);
            for(auto p:r.grove)r.canopy(p,256);
        };
        r.gpu=false;
        draw(0);
        check(r.image[48*Remix::width+48]==r.wall(48,48),"Missing fortress masonry");
        // Compare world pixels across tile boundaries with animation frozen.
        for(int row:{1,7,13,22,56,65,67,75,78,84,90,94,98,101,106,108,118,124,131,144,152,169,175})
        {
            draw(row*8-1);
            auto previous=r.image;
            draw(row*8);
            check(std::equal(r.image.begin(),r.image.begin()+Remix::width*(Remix::field-2),
                             previous.begin()+2*Remix::width),"Scrolling scenery shifted");
        }
        r.gpu=true;
        auto visible=[&](Textures::Tile t) {
            return std::any_of(r.batch.begin(),r.batch.end(),[&](const auto& q){
                return q.start==t.start && std::abs(q.sw)==t.width && q.sh==t.height;
            });
        };
        draw(0);
        check(visible(r.art.ruins),"Missing gate ruins");
        if(area==0)
        {
            draw(90*8);
            check(r.cover[(Remix::mortarY-90*16)*Remix::width+Remix::mortarX+14].feet==
                  Remix::mortarY-90*16+30,"Missing first bridge mortar");
            draw(118*8);
            check(visible(r.art.mound) && visible(r.art.crag),"Missing grass or rocks before rescue");
            for(int x=216;x<400;x+=16)
                check(r.cover[96*Remix::width+x].alpha>200,"Gap in the blocked crest");
            draw(144*8);
            check(visible(r.art.plant(1)) && visible(r.art.plant(3)) &&
                  r.cover[119*Remix::width+609].feet>128,"Missing permanent bunny cover");
            draw(20*8);
            check(std::any_of(r.batch.begin(),r.batch.end(),[&](const auto& q){
                return q.start==r.art.bags.start && q.x<=0 && q.x+q.w>=160;
            }),"Missing left-edge gunner barricade");
            draw(74*8);
            check(std::any_of(r.batch.begin(),r.batch.end(),[](const auto& q){
                return (q.tint&0xffffff)==0x21161c && q.x<328 && q.x+q.w>328 && q.y==146;
            }),"Missing empty foxhole above the road");
        }
        if(area==1)
        {
            draw(0);
            check(visible(r.art.crag) && visible(r.art.boulders) && visible(r.art.cliff),
                  "Missing exit rocks");
            draw(61*8);
            auto clearWater=r.batch.size();
            r.scopeTick=70;
            draw(61*8);
            check(r.batch.size()>clearWater && r.limit==Remix::field,"Missing periscope or leaked water clip");
            r.scopeTick=150;
            draw(61*8);
            check(r.batch.size()==clearWater,"Periscope left a permanent wake");
            r.scopeTick=0;
            int partial=0;
            for(int y=64;y<88;++y)
            for(int x=112;x<272;++x)
            {
                auto opacity=r.image[y*Remix::width+x]>>24;
                partial+=opacity>0 && opacity<255;
            }
            check(partial>500,"Hard edge on river bridge");
            draw(101*8);
            for(int x=272;x<352;++x)
            {
                int i=20*Remix::width+x;
                check(r.cover[i].feet==Remix::deck && (r.image[i]&0xffffff)==r.road(x,1636),
                      "Road interrupted above boombox tunnel");
            }
            check(r.cover[120*Remix::width+312].alpha<128,"Tunnel entrance blocked");
            draw(84*8);
            check(visible(r.art.hangar),"Missing hangar");
            check(visible(r.art.wreck) && visible(r.art.flame) && visible(r.art.soot),
                  "Missing burning helicopter");
            r.frame=7;
            draw(84*8);
            auto flame=r.art.flame;
            flame.start+=7*flame.pitch*flame.height;
            check(visible(flame),"Wreck fire did not advance");
            r.frame=0;
            draw(100*8);
            check(!visible(r.art.soot),"Wreck smoke lingered past hangar");
        }
        if(area==3)
        {
            auto hasColor=[&](unsigned color) {
                return std::any_of(r.batch.begin(),r.batch.end(),[&](const auto& q){
                    return (q.tint&0xffffff)==color;
                });
            };
            for(int tick:{0,60,114,170,228,342})
            {
                r.frame=tick;
                draw(125*8);
                check(hasColor(0xe2faff),"Missing katana edge");
                check(hasColor(0xc32838)==(tick==114 || tick==342),"Ninja headband visible in wrong pose");
            }
            r.frame=0;
            draw(60*8);
            check(visible(r.art.tower),"Missing airfield tower");
            draw(118*8);
            check(visible(r.art.barricade),"Missing runway barricade");
            check(visible(r.art.plane),"Missing airfield plane");
            check((r.image[580]&0xffffff)==r.road(580,118*16),"Sand under parked plane");
        }
    }
}

inline void testCampaign(bool debugProtection)
{
    testRemixPoses();
    testRemixLayers();
    testScenery();
    testBloodTrails();
    using Screen = Game::Screen;
    Game game;
    Canvas canvas;
    game.start();
    uint32_t hash = 2166136261u;
    for (int frame = 0; frame < 800; ++frame)
    {
        hashGame(hash, game);
        game.tick(frame%10 < 7 ? 0x6e : 0x7e, frame%100 == 50);
    }
    check(hash == 0x82342467 && !game.depth, "Respawn trace mismatch");
    game.start();
    game.trainer=debugProtection;
    for(int frame=0;frame<800;++frame)
    {
        game.tick(frame%10 < 7 ? 0x6e : 0x7e, frame%100 == 50);
        check(!game.m[0x503] && game.m[0x500]>=5,"Trainer took damage");
    }
    game.newGame();
    check(game.trainer,"Trainer lost on restart");
    // Make every terrain type lethal for the movement probe.
    std::fill_n(&game.m[game.word(0x2a)],256,4);
    game.f3aaa();
    check(!game.m[0x503],"Trainer died on lethal terrain");
    game.trainer=false;
    game.f3aaa();
    check(game.m[0x503]==2,"Lethal terrain probe missed");
    game.boot();
    Remix remix, gpu;
    static_assert(Remix::width==640 && Remix::height==384);
    check(remix.image.size()==4*canvas.pixels.size(), "Remix resolution");
    uint32_t classic = 2166136261u;
    auto classicFrame = [&] {
        for (auto index : canvas.pixels) classic = (classic ^ index)*16777619u;
    };
    for (int i = 0; i < 8; ++i)
    {
        check(game.page == i, "Attract sequence");
        canvas.draw(game);
        if (!i) classicFrame();
        remix.draw(game,false);
        gpu.vectorTitle=true;
        gpu.frame=0;
        testBatch(gpu,game);
        gpu.frame=30;
        testBatch(gpu,game);
        gpu.frame=0;
        for (int n = 0; n < 255; ++n) game.tick(127, false);
    }
    game.tick(127, false);
    game.tick(111, false);
    for(int tick:{0,45,48,58,72,110})
    {
        gpu.insertion=tick;
        testBatch(gpu,game);
        if(tick==48)
        {
            auto visible=[&](int start) {
                return std::any_of(gpu.batch.begin(),gpu.batch.end(),[&](auto q){return q.start==start;});
            };
            check(visible(gpu.art.huey.start),"Missing insertion helicopter");
            check(visible(gpu.art.troops.start+15*64+6*gpu.art.troops.pitch),"Missing door pose");
        }
        if(tick==58)check(gpu.wash==100 && gpu.washX==2*Remix::sx(game,0)+24,"Drop off target");
    }
    gpu.insertion=Remix::duration;
    using Choice=Remix::Choice;
    check(Remix::buttonHit(Remix::quitButtons,286,203)==Choice::Yes && Remix::buttonHit(Remix::quitButtons,354,203)==Choice::No &&
          Remix::buttonHit(Remix::quitButtons,320,203)==Choice::NoneSelected && Remix::buttonHit(Remix::quitButtons,286,193)==Choice::NoneSelected &&
          Remix::buttonHit(Remix::quitButtons,253,203)==Choice::NoneSelected && Remix::buttonHit(Remix::quitButtons,387,203)==Choice::NoneSelected,
          "Quit button hit areas");
    check(Remix::buttonHit(Remix::titleButtons,187,370)==Choice::Help &&
          Remix::buttonHit(Remix::titleButtons,271,370)==Choice::Highscore &&
          Remix::buttonHit(Remix::titleButtons,226,370)==Choice::NoneSelected,"Title button hit areas");
    check(gpu.volume==60 && Remix::volumeAt(370)==0 && Remix::volumeAt(427)==60 &&
          Remix::volumeAt(460)==100,"Master volume default and slider limits");
    check(Remix::pauseHit(320,186)==PauseMenu::Resume && Remix::pauseHit(320,210)==PauseMenu::MainMenu &&
          Remix::pauseHit(320,198)==PauseMenu::None && Remix::pauseHit(388,210)==PauseMenu::None,
          "Remix pause button bounds");
    gpu.draw(game,true,{PauseMenu::MainMenu});
    check(gpu.batch.back().start==-4 && gpu.batch.back().pitch==Remix::pauseRow+Remix::quitH+3*Remix::controlsH,
          "Selected pause item uses highlighted title lettering");
    gpu.drawQuit();
    check(gpu.batch.back().start==-4 && gpu.batch.back().pitch==Remix::quitRow,
          "Quit dialog title font");
    check(Remix::buttonHit(Remix::helpButtons,548,31)==Choice::Help &&
          Remix::buttonHit(Remix::helpButtons,548,41)==Choice::NoneSelected,"Help return button");
    gpu.drawHelp();
    check(gpu.batch.back().start==-4 && gpu.batch.back().pitch==Remix::helpRow,"Help text layer");
    check(!gpu.batch.empty() && gpu.batch.front().start==-3,"Help background missing");
    {
        Game approach=game;
        approach.trainer=true;
        Remix walker;
        for(int n=0;n<330;++n)
        {
            // Walk left from the landing zone, then north past the radio.
            approach.tick(n<48?123:126,false,true);
            walker.advance(approach);
            if(n==120)check(!walker.laserSight,"Sight collected before reaching case");
            if(n==170)check(walker.laserSight && walker.bunny<0,"Missed sight before radio");
            if(n==260)
            {
                check(walker.laserSight && Remix::radioGain(approach)>2.f,"Missing sight at radio");
                testBatch(walker,approach);
            }
        }
        check(walker.laserSight,"Lost sight past radio");
        testBatch(walker,approach);
        check(walker.beams.strips.size()==1,"Missing sight beam");
        auto tip=Remix::barrelTip(2*Remix::sx(approach,0)+24,2*Remix::sy(approach,0)+20,
                                  Remix::facing(approach.m[0x45d]));
        auto& sight=walker.beams.strips.front();
        check(sight.x==tip.x && sight.y==tip.y && sight.dy<0,"Sight aim");
        walker.reset();
        check(!walker.laserSight,"New run kept laser sight");
    }
    auto demo=demoInput();
    hash = 2166136261u;
    int count = 0, reports = 0, finales = 0;
    for (int input; (input = demo.get()) != EOF; ++count)
    {
        auto before = game.screen;
        if (before == Screen::Play) hashGame(hash,game);
        game.tick(input & 127, input & 128);
        remix.advance(game);
        gpu.advance(game);
        check((remix.chargeX>=0)==(game.screen==Screen::Finale && game.age%12==0),
              "Demolition blast out of sync");
        if(count==1)
        {
            for(auto kind:{Particles::Flame,Particles::Brass,Particles::Vapor})
                check(std::any_of(remix.particles.begin(),remix.particles.end(),[&](auto p){
                    return p.life && p.kind==kind;
                }),"Missing player weapon particles");
            testBatch(gpu,game);
        }
        using Cue=Remix::Cue;
        if(count>=1412 && count<=1460)
        {
            testBatch(gpu,game);
            check(std::count_if(gpu.batch.begin(),gpu.batch.end(),[&](const auto& q){
                return (q.start==gpu.art.general.start || q.start==gpu.art.general.start+64) && !q.depth;
            })==1,"General hidden or duplicated during gate fight");
        }
        if(count==1427)
        {
            Game retry=game;
            Remix audio;
            audio.advance(retry);
            check(audio.cue==Cue::General,"First boss cue missing");
            // Die at the gate, then walk back from the checkpoint. Keep the
            // route deterministic by shielding the second attempt from fire.
            retry.trainer=true;
            retry.m[0x503]=2;
            retry.m[0x4e6]=0;
            int starts=0;
            for(int t=0;t<270;++t)
            {
                retry.tick(t<122?118:126,false,true);
                audio.advance(retry);
                if(!t)check(audio.cue==Cue::StopGeneral,"Boss music survived death");
                else if(audio.cue==Cue::General)
                {
                    check(!retry.m[0x503] && !retry.m[0x403] && retry.m[0x500]+1==game.m[0x500],
                          "Boss cue restarted before returning to the gate");
                    ++starts;
                }
                else check(audio.cue==Cue::None,"Unexpected music cue during retry");
            }
            check(starts==1,"Boss cue did not restart exactly once");
        }
        if(count==1411)
        {
            Game crowded=game;
            auto slots=crowded.m.begin()+0x492;
            std::fill_n(slots,11,0x1b);
            auto trigger=crowded.m[0x4e8];
            crowded.mapTriggers(true);
            check(crowded.m[0x4e8]==trigger,"Crowded gate dropped the general");
            slots[10]=0;
            crowded.mapTriggers(true);
            check(slots[10]==0x1a && crowded.m[0x4e8]==trigger+1,"General spawn retry failed");
            crowded.mapTriggers(true);
            check(std::count(slots,slots+11,0x1a)==1,"Duplicate general");
        }
        auto expected=count==1412?Cue::General:count==4240?Cue::Airport:count==5261?Cue::Final:Cue::None;
        check(remix.cue==expected,"Unexpected stage audio cue");
        if(count==2670)check(Remix::jukeboxGain(game)>.2f,"Missing boombox");
        if(count==3000)check(Remix::jukeboxGain(game)==0,"Boombox still playing");
        check((remix.line==Remix::Mission)==(count==1774 || count==3850 || count==6152),
              "Victory line must play once at the start of the exit walk");
        if(count==14)check(remix.line==Remix::Showtime,"Missing opening line");
        if(count==2163)check(remix.line==Remix::Diplomacy,"Missing second area line");
        if(count==1415 || count==5584)check(remix.line==Remix::Rock,"Missing fortress challenge");
        if(count==3493)check(remix.line==Remix::Dance,"Missing second fortress challenge");
        if(count==1631)check(remix.line==Remix::Quiet,"Fortress challenge repeated");
        if(count==160)check(Remix::radioGain(game)>0,"Radio missing on approach");
        if(count==400)check(Remix::radioGain(game)==0,"Radio overlaps prisoner escort");
        if(count==555)check(!game.rescued && remix.line==Remix::Quiet,"First guard triggered rescue");
        if(count==573)check(game.rescued,"Prisoner rescue event missing");
        if(count==584)check(remix.line==Remix::Thanks,"Prisoner voice missing");
        if(count==413)check(remix.line==Remix::HaveABlast,"Missing second throw line");
        if(count==2475)check(remix.line==Remix::Dodge,"Missing third throw line");
        if(count==5582)check(remix.line==Remix::Quiet,"Throw line interrupted by boss");
        if(count==2838)check(remix.line==Remix::Bubblegum,"Grenade quip missing");
        if(count==231)
        {
            // The recorded route passes the radio on the far right.
            check(!gpu.laserSight,"Sight collected from across the map");
            gpu.laserSight=true;
            gpu.bunny=0; // Exercise the rare visual branch on every run.
        }
        if(count==280 || count==317)testBatch(gpu,game);
        if(count==280 || count==317)
        {
            const auto& beams=gpu.beams.strips;
            check(beams.size()==(count==280?2u:1u),"Laser lifetime");
            check(beams[0].style.color[0]>beams[0].style.color[2],"Player laser color");
            if(count==280)check(beams[1].style.color[2]>beams[1].style.color[0],"Bunny laser color");
        }
        if(count==336)check(gpu.bunny==Remix::bunnyTicks,"Bunny did not vanish");
        if(count==137 || count==2818)
        {
            auto& hit=remix.stains[(remix.kills-1)%remix.stains.size()];
            check(hit.age==1 && hit.blast==(count==2818),"Remix hit classification");
            if(count==137)
            {
                check(hit.dx==6 && hit.dy==-4,"Blood spray direction");
                gpu.gore=false;
                gpu.clearBlood();
                gpu.advanceBlood(game,0);
                check(!gpu.kills && !gpu.stains.front().age,"Gore toggle");
                gpu.gore=true;
                gpu.advanceBlood(game,game.m[0x403]*8+game.m[0x402]);
            }
        }
        if(count==668)
        {
            check(remix.mortarShell[5] && !remix.mortarAge,"Missing bridge mortar launch");
            testBatch(gpu,game);
        }
        if(count==690)check(remix.mortarShell[5] && !remix.mortarShell[6],"Mortar and grenade confused");
        if(count==757)check(!remix.mortarShell[5],"Mortar shell survived slot reuse");
        if(count==3000)check(remix.scopeTick>=65 && remix.scopeTick<=75,"Periscope missed bridge crossing");
        if(count==143 || count==174 || count==2825 || count==3000)testBatch(gpu,game);
        if(count==28)check(remix.impact && !remix.boom,"Bullet played grenade sound");
        if(count<382)check((remix.line==Remix::Catch)==(count==344),"Grenade release voice timing");
        if(count>=337 && count<=398)
        {
            auto spoons=std::count_if(remix.particles.begin(),remix.particles.end(),[](auto p){
                return p.kind==Particles::Spoon && p.age<p.life;
            });
            check(spoons==(count>=344 && count<398),"Grenade spoon duplicated or mistimed");
        }
        if(count==382)check(remix.boom && remix.detonations==1,"Missing grenade blast");
        if(count==390 || count==6210)testBatch(gpu,game);
        if(count==396)check(remix.detonations==1,"Duplicate grenade fireball");
        if(count==438)check(!remix.blasts.front().life,"Blast smoke did not clear");
        if(count==396)check(!remix.boom,"Grenade blast retriggered");
        if(count==1403 || count==1408 || count==1427)
        {
            check(gpu.gateTick==(count==1403?0:count==1408?5:16),"Gate animation timing");
            testBatch(gpu,game);
            if(count==1427)
            {
                // Replay both directions and both stride phases at the open gate.
                Game probe=game;
                auto first=probe.m.begin()+0x492;
                auto slot=std::find(first,first+11,0x1a)-first;
                check(slot<11,"Missing general at the gate");
                for(int direction:{1,-1})
                for(int stride:{0,1})
                {
                    probe.x=Byte(slot);
                    probe.m[0x472+slot]=Byte(direction);
                    probe.m[0x40a]=Byte(stride*8);
                    probe.f2924();
                    testBatch(gpu,probe);
                    check(std::any_of(gpu.batch.begin(),gpu.batch.end(),[&](auto q){
                        return q.start==gpu.art.general.start+stride*64 && q.sw==direction*64;
                    }),"Missing or incorrectly mirrored general");
                }
            }
        }
        if (before != game.screen)
        {
            reports += game.screen == Screen::Report;
            finales += game.screen == Screen::Finale;
        }
        if (count%50 == 0 || before != game.screen)
        {
            canvas.draw(game, false);
            check(*std::max_element(canvas.pixels.begin(),canvas.pixels.end()) < 16, "Classic palette");
            if (count%50 == 0) classicFrame();
            remix.draw(game,false);
            testBatch(gpu,game);
            if(count==0)
            {
                // Independent pixel detail within the original texels.
                int distinct=0;
                for(int y=0;y<Remix::field;y+=2)
                for(int x=0;x<Remix::width;x+=2)
                {
                    int i=y*Remix::width+x;
                    distinct+=remix.image[i]!=remix.image[i+1] ||
                              remix.image[i]!=remix.image[i+Remix::width];
                }
                check(distinct>10000, "Remix detail");
            }
            check(*std::max_element(remix.image.begin(),remix.image.end()) > 0x800000, "Remix draw");
        }
    }
    // Exercise the alternate blast responses and the first respawn without
    // changing the demo's gameplay trace.
    {
        Game g;
        g.boot();
        g.newGame();
        Remix voice;
        auto tick=[&]{voice.advanceAmbush(g,g.m[0x403]*8);};
        for(int i=0;i<165;++i)tick();
        for(auto expected:{Remix::Bubblegum,Remix::Assembly,Remix::Delivery})
        {
            g.hits[0]={0,0,true,true};
            tick();
            g.hits.fill({});
            for(int i=0;i<20;++i)tick();
            check(voice.line==expected,"Blast dialogue rotation");
            for(int i=0;i<600;++i)tick();
        }
        for(unsigned roll:{1u,2u})
        {
            voice.resetAmbush();
            for(int i=0;i<165;++i)tick();
            while(Remix::hash(voice.chance,voice.frame)%200!=roll)++voice.frame;
            auto rifleKill=[&] {
                g.hits[0]={0,0,true,false};
                tick();
                g.hits.fill({});
                for(int i=0;i<8;++i)tick();
                return voice.line;
            };
            check(rifleKill()==(roll==1?Remix::Memory640K:Remix::MyMachine),"Rare line missing");
            for(int i=0;i<600;++i)tick();
            check(rifleKill()==Remix::Quiet,"Rare line repeated in same stage");
        }
        g.m[0x503]=1;
        tick();
        g.m[0x503]=0;
        for(int i=0;i<12;++i)tick();
        check(voice.line==Remix::Bleed,"Missing comeback line");
    }
    int replies=0;
    for(int i=0;i<30;++i)
    {
        game.m[0x503]=1;
        for(int tick=0;tick<35;++tick)
        {
            remix.advance(game);
            replies+=remix.line==Remix::Back;
            if(remix.line==Remix::Back)check(tick==14,"Death line repeated");
        }
        game.m[0x503]=0;
        remix.advance(game);
    }
    check(replies>0 && replies<30,"Death line frequency");
    check(classic == 0xd5fe0571, "Original frame pixels changed");
    check(count == 6787 && hash == 0x46073217, "Full playthrough trace mismatch");
    check(reports == 3 && finales == 1 && game.screen == Screen::Play &&
          game.m[0x4f3] == 4 && game.word(0x4f8) == 0x440, "Mission loop");
}

inline void testScores(const std::filesystem::path& path)
{
    using Screen = Game::Screen;
    Game game;
    game.boot(path);
    game.newGame();
    game.m[0x500] = 1;
    game.m[0x503] = 1;
    game.m[0x4e6] = 79;
    game.m[0x4f9] = 1;
    game.tick(127, false);
    check(game.screen == Screen::Name, "Qualifying death");
    // Check Space through the whole gallery, including holds across screen changes.
    {
        Game gallery=game;
        gallery.scoresPath.clear();
        Controls controls;
        auto tick=[&](bool space,bool move=false) {
            auto input=controls.sample([&](mango::Keycode key) {
                if(key==mango::KEYCODE_SPACE)return space;
                return move && (key==mango::KEYCODE_DOWN || key==mango::KEYCODE_RIGHT);
            },gallery.screen);
            check(!input.throwing,"Menu Space threw a grenade");
            gallery.tick(input.stick,input.throwing,true);
        };
        for(int i=0;i<=150;++i)tick(i==2 || i==150,i>=30 && i<110);
        check(gallery.screen==Screen::Scores && gallery.m[0xe087]==0x5b,"Space selects A and END");
        tick(true);
        tick(true);
        check(gallery.screen==Screen::Scores,"Held Space skipped the leaderboard");
        tick(false);
        tick(true);
        tick(true);
        tick(true);
        check(gallery.title(),"Space returns to the title without starting a run");
    }
    // Shoot A, move down and right to END, then shoot it.
    for (int i = 0; i <= 150; ++i)
        game.tick(i == 2 || i == 150 ? 0x6f : i >= 30 && i < 110 ? 0x75 : 0x7f, false);
    check(game.screen == Screen::Scores && game.m[0xe087] == 0x5b, "Gallery entry");
    // Holding fire after shooting END must not dismiss the board.
    game.tick(111,false,true);
    for(int i=0;i<9000;++i)game.tick(127,false,true);
    check(game.screen==Screen::Scores,"Remix scores timed out during music");
    Remix scores;
    scores.draw(game,false);
    // The full space between HIGH and SCORES should remain clean.
    for(int y=18;y<46;++y)
        check(scores.image[y*Remix::width+296]==Remix::ink,"Stray pixels in high-score heading");
    game.tick(111,false,true);
    check(game.title(),"Z did not close Remix scores");
    game.boot(path);
    check(game.m[0xeee] == 0x5b && game.m[0xf36] == 1 && game.m[0xf39] == 0x90, "Score reload");
    game.newGame();
    game.finish();
    check(game.screen == Screen::Scores, "Unranked result");
    for (int i = 0; i < 356; ++i) game.tick(127,false);
    check(game.title(), "Return to title");
}

inline void testAudio()
{
    Game source;
    source.load();
    uint32_t hash = 2166136261u;
    for (int song = 0; song < 3; ++song)
    {
        source.a = song;
        source.f5000();
        for (int i = 0; i < 6000; ++i)
        {
            if (i >= 1000 && i < 1600 && i%50 == 0)
            {
                source.a = Byte((i-1000)/50);
                source.f500f();
            }
            source.f5012();
            for (int p = 0xd400; p <= 0xd418; ++p)
                hash = (hash ^ source.m[p])*16777619u;
        }
    }
    check(hash == 0xa9aa9d8d && !source.depth, "Sound driver trace mismatch");
    source.boot();
    Wavetable synth(source);
    std::array<mango::audio::Frame, 960> block;
    for (int song = 0; song < 3; ++song)
    {
        synth.song = song;
        double power = 0;
        for (int i = 0; i < 250; ++i)
        {
            Wavetable::render(&synth, block);
            for (auto frame : block)
            {
                check(std::abs(frame.left) < 1.f && frame.left == frame.right, "Invalid PCM");
                power += frame.left*frame.left;
            }
        }
        check(power > 1, "Silent wavetable");
    }
    // A streamed replacement must leave the tape effects audible without
    // doubling the melody. Use a fresh driver so no prior filter tail remains.
    Wavetable fx(source);
    fx.song=Wavetable::effectsOnly;
    for(int i=0;i<20;++i)
    {
        Wavetable::render(&fx,block);
        for(auto f:block)check(f.left==0,"Tape music leaked into WAV mode");
    }
    fx.effect=1;
    double energy=0;
    for(int i=0;i<20;++i)
    {
        Wavetable::render(&fx,block);
        for(auto f:block)energy+=f.left*f.left;
    }
    check(energy>0.01,"Missing tape effects in streamed mode");
    for(auto path:{"sfx/casings.wav","sfx/catch.wav","sfx/censor.wav","sfx/siren.wav",
                   "sfx/showtime.wav","sfx/bleed.wav","sfx/diplomacy.wav","sfx/have-a-blast.wav","sfx/dodge.wav","sfx/assembly.wav","sfx/mission.wav",
                   "sfx/640k.wav","sfx/my-machine.wav",
                   "sfx/saddam.mp3","sfx/final-boss.mp3","sfx/jukebox.mp3"})
    {
        mango::audio::Sample sample(assets(),path);
        check(std::any_of(sample.frames().begin(),sample.frames().end(),[](auto f){
            return std::abs(f.left)>.01f;
        }),"Silent Remix scene sample");
    }
    for(auto path:{"sfx/radio.wav","sfx/menu-ambience.mp3"})
    {
        mango::audio::Mixer mixer;
        auto voice=mixer.playMusic(assets(),path,{.loop=true});
        energy=0;
        for(int i=0;i<2000 && voice.active() && energy<.01;++i)
        {
            mixer.render(block);
            for(auto f:block)energy+=f.left*f.left;
            if(i%8==0)std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        check(voice.active() && energy>0,"Silent Remix ambience");
    }
    for(size_t track=0;track<std::size(MusicMix::tracks);++track)
    {
        mango::audio::Mixer mixer;
        MusicMix mix;
        bool report=track==2;
        mix.music=mixer.playMusic(assets(),MusicMix::tracks[track],{.loop=!report});
        mix.streamed=mix.music.active();
        energy=0;
        // The stream worker fills its ring independently of the test clock.
        for(int i=0;i<2000 && mix.music.active() && (report || energy<=1);++i)
        {
            mixer.render(block);
            for(auto f:block)energy+=f.left*f.left;
            if(i%8==0)std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        check(energy>1,"Silent Remix MP3");
        check(mix.music.active()!=report,"Wrong MP3 loop mode");
    }
    {
        mango::audio::Mixer mixer;
        MusicMix mix;
        mix.streamed=true;
        mango::audio::Sample report(assets(),MusicMix::tracks[2]);
        mix.music=mixer.play(report);
        Game game;
        game.boot();
        game.report();
        for(int tick=0;tick<Game::reportTicks-1;++tick)
        {
            game.tick(127,false);
            mixer.render(block);
        }
        check(mix.holdReport(game,true,false),"Stage music cut short");
        check(!mix.holdReport(game,false,false),"Classic report delayed");
        check(!mix.holdReport(game,true,true),"Stage skip ignored");
        for(size_t i=Game::reportTicks-1;i*block.size()<report.frames().size();++i)
        {
            check(mix.holdReport(game,true,false),"Report ended before the last audio block");
            mixer.render(block);
        }
        check(!mix.holdReport(game,true,false),"Completed stage music stalled");
        game.tick(127,false);
        check(game.screen==Game::Screen::Play,"Next area did not start");
    }
    // A ramp makes the exact saved position visible after every interruption.
    {
        using namespace mango::audio;
        using Screen=Game::Screen;
        Mixer mixer;
        MusicMix mix;
        std::vector<Frame> ramp(20000);
        for(size_t i=0;i<ramp.size();++i)ramp[i].left=float(i)/40000;
        Sample theme(ramp),silence(std::vector<Frame>(4000));
        int starts=0,scoreStarts=0;
        auto select=[&](Screen screen) {
            mix.select(screen,false,[&](std::string_view path,bool loop) {
                if(path==MusicMix::tracks[0])++starts;
                if(path==MusicMix::tracks[1])++scoreStarts;
                check(loop==(path!=MusicMix::tracks[2]),"Wrong loop flag");
                return mixer.play(path==MusicMix::tracks[0]?theme:silence,{.loop=loop});
            });
            mix.mode(true,0);
            mixer.render(block);
        };
        auto position=[&](int blocks) {
            float expected=.78f*float(blocks*block.size()-1)/40000;
            check(std::abs(block.back().left-expected)<.00001f,"Theme playback position changed");
        };
        select(Screen::Title);
        position(1);
        select(Screen::Play);
        position(2);
        select(Screen::Report);
        for(int i=0;i<6;++i)mixer.render(block);
        select(Screen::Play);
        position(3);
        select(Screen::Report);
        select(Screen::Play);
        position(4);
        select(Screen::Title);
        select(Screen::Scores);
        select(Screen::Title);
        position(6);
        select(Screen::Play);
        select(Screen::Name);
        select(Screen::Scores);
        check(starts==1 && scoreStarts==2,"Unexpected music restart");
        select(Screen::Title);
        position(1);
        check(starts==2,"Game over did not reset the main theme");
    }
    {
        using namespace mango::audio;
        Mixer mixer;
        FieldRadio radio;
        std::vector<Frame> ramp(7*block.size());
        for(size_t i=0;i<ramp.size();++i)ramp[i].left=.5f*i/ramp.size();
        Sample chatter(std::move(ramp));
        auto start=[&](auto options){return mixer.play(chatter,options);};
        for(int i=0;i<23;++i)
        {
            radio.update(.5f,start);
            mixer.render(block);
            if(i==10)
            {
                radio.voice.pause(true);
                mixer.render(block);
                check(block.back().left==0,"Paused radio still audible");
                radio.voice.pause(false);
            }
            if(i>=14)
            {
                float expected=.5f*chatter.frames()[(i%7)*block.size()+block.size()-1].left;
                check(std::abs(block.back().left-expected)<.001f,"Radio loop lost position");
            }
        }
        radio.update(0,start);
        for(int i=0;i<8;++i)mixer.render(block);
        check(!radio.voice.active() && block.back().left==0,"Radio did not fade out");
    }
    {
        using namespace mango::audio;
        Mixer mixer;
        Effects defaults;
        Effects trial=defaults;
        check(trial.loadBank(true)==9,"Missing trial recordings");
        check(defaults.enemy && defaults.rocket,"Missing enemy or rocket recording");
        for(int id:{0,1,2,4,5,9,11,12})
            check(defaults.cues[id].has_value(),"Missing reviewed Remix cue");
        check(defaults.cues[5]->frames().data()==trial.cues[5]->frames().data() &&
              defaults.cues[9]->frames().data()==trial.cues[9]->frames().data(),
              "Trial bank changed an approved B recording");
        check(defaults.rifle.frames().data()==trial.rifle.frames().data() &&
              defaults.blast.frames().data()==trial.blast.frames().data(),"SFX bank replaced shared samples");
        const auto& rifle=defaults.rifle;
        for(auto name:{"sfx/rescue.wav","sfx/delivery.wav","sfx/bubblegum.wav","sfx/back.wav","sfx/rock.wav","sfx/dance.wav"})
            check(Sample(assets(),name).frames().size()>sampleRate,"Missing voice line");
        Sample announcement(assets(),"sfx/commando.wav");
        double power=0;
        for(auto f:announcement.frames())power+=f.left*f.left;
        check(power>1,"Missing title announcement");
        RifleBursts bursts;
        // The isolated voice must preserve both source channels exactly.
        bursts.fire(mixer,rifle);
        auto pcm=rifle.frames();
        for(size_t offset=0;offset<pcm.size();offset+=block.size())
        {
            mixer.render(block);
            for(size_t i=0;i<block.size() && offset+i<pcm.size();++i)
                check(block[i].left==pcm[offset+i].left && block[i].right==pcm[offset+i].right,
                      "Rifle playback changed the stereo sample");
        }
        check(!bursts.playing.front().active(),"Rifle playback outlasted the sample");
        bursts.fire(mixer,rifle);
        // Fire again 160 ms later. Compare the mix to the two source cursors,
        // including the first recording's reflected sound after the last shot.
        constexpr int delay=8;
        for(int i=0;i<delay;++i)mixer.render(block);
        bursts.fire(mixer,rifle);
        double tail=0;
        for(size_t offset=delay*block.size();offset<pcm.size();offset+=block.size())
        {
            mixer.render(block);
            for(size_t i=0;i<block.size() && offset+i<pcm.size();++i)
            {
                auto first=pcm[offset+i];
                auto second=pcm[offset+i-delay*block.size()];
                // Mango clamps the final stereo sum to the output range.
                check(std::abs(block[i].left-std::clamp(first.left+second.left,-1.f,1.f))<.0001f &&
                      std::abs(block[i].right-std::clamp(first.right+second.right,-1.f,1.f))<.0001f,
                      "Rifle burst cut off");
                if(offset+i>sampleRate*4/10)tail+=first.left*first.left;
            }
        }
        check(tail>.01,"Missing M4 tail");
        bursts.stop(0);
        mixer.render(block);
        check(defaults.automatic && trial.automatic &&
              defaults.automatic->frames().data()==trial.automatic->frames().data(),"Missing shared automatic fire");
        bursts.tick(mixer,defaults,true,false,false);
        check(!bursts.loop.active() && bursts.playing.size()==1,"Single tap selected automatic fire");
        for(int i=1;i<=100;++i)
        {
            mixer.render(block);
            bursts.tick(mixer,defaults,false,i>=10,false);
            if(i>=10)check(bursts.loop.active(),"Automatic fire dropped out");
        }
        // Repeated triggers must not reset the loop cursor, even after a wrap.
        mixer.render(block);
        auto loop=defaults.automatic->frames();
        for(size_t i=0;i<block.size();++i)
            check(std::abs(block[i].left-loop[(90*block.size()+i)%loop.size()].left)<.0001f,
                  "Automatic fire restarted");
        for(int i=0;i<20;++i)
        {
            bursts.tick(mixer,defaults,false,false,false);
            mixer.render(block);
        }
        check(!bursts.loop.active(),"Automatic fire stuck on");
        bursts.tick(mixer,defaults,false,false,true);
        check(bursts.reload.active() && defaults.reload.frames().size()==Magazine::reloadTicks*960,
              "Reload sample timing");
    }
    // Two distinct ramps make a restart or stalled silent voice observable.
    {
        using namespace mango::audio;
        Mixer mixer;
        MusicMix mix;
        std::vector<Frame> ramp(20000);
        for(size_t i=0;i<ramp.size();++i)ramp[i].left=float(i)/40000;
        mix.classicVoice=mixer.play(Sample(ramp));
        for(auto& f:ramp)std::swap(f.left,f.right);
        mix.music=mixer.play(Sample(ramp));
        mix.streamed=true;
        int cursor=0;
        for(bool enhanced:{true,false,true,false})
        {
            mix.mode(enhanced,.055f);
            for(int i=0;i<4;i++){mixer.render(block);cursor+=block.size();}
            float sample=float(cursor-1)/40000;
            check(std::abs(block.back().left-(enhanced?0.f:sample))<.0001f &&
                  std::abs(block.back().right-(enhanced?.78f*sample:0.f))<.0001f,
                  "Music cursor shifted on mode change");
        }
    }
    synth.muted = true;
    Wavetable::render(&synth, block);
    for (auto frame : block) check(frame.left == 0 && frame.right == 0, "Mute");
}

inline void testSliding()
{
    Game g;
    g.start();
    auto& m=g.m;
    m[0x403]=1;
    m[0x4ef]=1;
    m[0x40d]=0;
    m[0x41d]=102;
    m[0x42d]=160;
    // Feet in column 10, row 17. Up-right probes column 11, row 16.
    int map=m[0x405]*256, flags=g.word(0x2a);
    m[flags]=0;
    m[flags+1]=1;
    m[flags+2]=4;
    for(int row=15;row<=18;++row)std::fill_n(&m[map+40*row+8],6,0);
    auto& ahead=m[map+40*16+10];
    auto& right=m[map+40*17+11];
    auto& corner=m[map+40*16+11];
    right=corner=1;
    g.stick=0x76;
    g.f3aaa();
    check(!m[0x46d] && !m[0x404],"Classic slid against a wall");
    g.f3aaa(true);
    check(!m[0x46d] && m[0x404]==255 && m[0x4e0]==2,"Lost scroll or aim on slide");
    ahead=1;
    g.f3aaa(true);
    check(!m[0x46d] && !m[0x404],"Slid through a corner");
    right=0;
    g.f3aaa(true);
    check(m[0x46d]==2 && !m[0x404],"Failed to slide horizontally");
    g.stick=0x7e;
    corner=2;
    m[map+40*16+9]=1;
    g.f3aaa(true);
    check(!m[0x46d] && !m[0x404],"Steered into a hazard");
    corner=0;
    g.f3aaa(true);
    check(m[0x46d]==2 && !m[0x404],"Failed to round an obstacle");
    g.f3d48();
    g.f3aaa(true);
    check(!m[0x46d] && m[0x404]==255,"Failed to resume forward movement");
}

inline void testMagazine()
{
    Game game;
    game.boot();
    game.newGame();
    Magazine mag;
    auto fire=[&](bool down,bool reload=false) {
        mag.tick(game,down?111:127,false,reload);
        bool fired=false;
        for(int i=0;i<3;++i)
            fired|=game.m[0x45e + i]==0x90 && !game.m[0x49d+i];
        check(game.m[0x491]==0,"Rifle blocked grenade slot");
        check(mag.fired==fired,"Ammo and projectile count disagree");
    };
    for(int i=0;i<20;++i)fire(!i);
    check(mag.rounds==27 && !mag.automatic,"Tap did not fire three rounds");
    for(int i=0;i<20;++i)fire(true);
    check(mag.rounds==23 && mag.automatic,"Held fire did not sustain");
    fire(false);
    check(!mag.automatic,"Released trigger still firing");
    fire(false,true);
    check(mag.reloadStart,"Manual reload failed");
    for(int i=1;i<Magazine::reloadTicks;++i)
    {
        fire(true);
        check(!mag.fired && mag.reload && !mag.reloadStart,"Reload interrupted");
    }
    fire(true);
    check(mag.rounds==29 && mag.automatic && !mag.burstStart,"Held trigger restarted a burst");
    mag.rounds=1;
    for(int i=0;i<10;++i)fire(true);
    check(mag.reloadStart && !mag.rounds,"Empty magazine did not reload");
    game.newGame();
    mag={};
    int shots=0;
    for(int t=0;t<180 && !mag.reload;++t)
    {
        fire(true);
        shots+=mag.fired;
    }
    check(shots==30 && mag.reloadStart,"Sustained fire magazine capacity");
    for(int t=1;t<Magazine::reloadTicks;++t)
    {
        fire(true);
        check(!mag.fired && !mag.automatic && !mag.burstStart,"Rifle audible during reload");
    }
    fire(true);
    check(mag.fired && mag.automatic && !mag.burstStart,"Empty reload restarted a burst");
    fire(true,true);
    check(mag.reloadStart,"Held manual reload failed");
    for(int t=1;t<Magazine::reloadTicks;++t)fire(true);
    fire(true);
    check(mag.fired && mag.automatic && !mag.burstStart,"Manual reload restarted a burst");
    fire(true,true);
    for(int t=1;t<Magazine::reloadTicks;++t)fire(false);
    fire(true);
    check(mag.fired && mag.burstStart && !mag.automatic,"Fresh press lost its burst");
}

inline void testControls()
{
    using namespace mango;
    Controls controls;
    auto none=[](Keycode){return false;};
    auto keys=[&](Keycode held){return controls.sample([&](Keycode key){return key==held;});};
    for(auto [primary,alternate]:{std::pair{KEYCODE_UP,KEYCODE_W},{KEYCODE_DOWN,KEYCODE_S},
                                 {KEYCODE_LEFT,KEYCODE_A},{KEYCODE_RIGHT,KEYCODE_D}})
        check(keys(primary).stick==keys(alternate).stick && keys(primary).stick!=127,"Movement aliases");
    controls.mouse(Controls::fire|Controls::reload);
    auto both=controls.sample(none);
    check(both.stick==111 && both.reloading && !both.throwing,"Simultaneous mouse actions");
    check(!controls.sample(none).reloading,"Held RMB repeated reload");
    controls.mouse(Controls::fire);
    auto held=controls.sample(none);
    check(held.stick==111 && !held.throwing,"Independent mouse release");
    controls.mouse(0);
    check(keys(KEYCODE_Z).stick==111 && keys(KEYCODE_SPACE).throwing,"Keyboard actions");
    auto space=[](Keycode key){return key==KEYCODE_SPACE;};
    controls.waitSpace=true;
    check(!controls.sample(space).throwing,"Resuming with Space threw a grenade");
    check(PauseMenu{}.selected==PauseMenu::Resume &&
          PauseMenu::hit(160,96)==PauseMenu::Resume && PauseMenu::hit(160,116)==PauseMenu::MainMenu &&
          PauseMenu::hit(160,105)==PauseMenu::None && PauseMenu::hit(216,116)==PauseMenu::None,
          "Pause menu selection and button bounds");
    check(controls.sample(space,Game::Screen::Title).stick==127,"Intro skip started game");
    controls.sample(none,Game::Screen::Title);
    auto start=controls.sample(space,Game::Screen::Title);
    check(start.stick==111 && !start.throwing,"Space did not start game");
    check(!controls.sample(space).throwing,"Held start threw grenade");
    controls.sample(none);
    check(controls.sample(space).throwing,"Space did not rearm after start");
    controls.mouse(Controls::reload);
    controls.mouse(0);
    check(controls.sample(none).reloading && !controls.sample(none).reloading,"Short reload click");
    for (auto type : {Effects::Rifle, Effects::Blast})
    {
        auto sound=Effects::make(type);
        double energy=0;
        for(auto sample:sound.frames())
        {
            energy+=sample.left*sample.left;
            check(std::abs(sample.left)<1, "Effect clipping");
        }
        check(energy>1, "Silent effect");
    }
}
