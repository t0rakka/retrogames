#pragma once
#include "explosions.hpp"

// Cosmetic events use their own seed and never consume game randomness.
struct Ambush : Explosions
{
    using Explosions::Explosions;
    unsigned chance=1;
    int bunny=-1;
    static constexpr int bunnyTicks=105;
    enum Line { Quiet, Thanks, Bubblegum, Delivery, Back, Rock, Dance, Catch, Censor,
                Showtime, Bleed, Diplomacy, HaveABlast, Dodge, Assembly, Mission, Memory640K, MyMachine, LineCount };
    static bool throwLine(Line l) { return l==Catch || l==HaveABlast || l==Dodge; }
    enum class Cue { None, General, StopGeneral, Airport, Final };
    Cue cue=Cue::None;
    bool airportEntered=false, generalSeen=false, finalApproach=false;
    bool grenadeReleased=false, rareSpoken=false;
    int censorCooldown=0;
    Line line=Quiet, pendingLine=Quiet;
    int delay=0, cooldown=0;
    bool bossStarted=false, wasDead=false, entered=false, victory=false, comeback=false;
    unsigned throwIndex=0, blastIndex=0;

    void resetAmbush()
    {
        bunny=-1;
        rareSpoken=false;
        entered=victory=comeback=false;
        bossStarted=wasDead=grenadeReleased=false;
        airportEntered=generalSeen=finalApproach=false;
        cue=Cue::None;
        censorCooldown=0;
        line=pendingLine=Quiet;
        delay=cooldown=0;
    }

    void advanceAmbush(const Game& g,int world)
    {
        line=Quiet;
        if(g.screen!=Game::Screen::Play) { resetAmbush(); return; }
        cue=Cue::None;
        int stage=g.m[0x4f3]&3;
        bool dead=g.m[0x503]!=0;
        if(stage==0 && dead)
        {
            // The general can remain on screen throughout the death animation.
            if(generalSeen)cue=Cue::StopGeneral;
            generalSeen=false;
            bossStarted=false;
        }
        else if(stage==3 && !airportEntered)
        {
            airportEntered=true;
            cue=Cue::Airport;
        }
        else if(stage==3 && !finalApproach && 2*world<=650)
        {
            // About 6.5 seconds before the last wave at full scrolling speed.
            finalApproach=true;
            cue=Cue::Final;
        }
        else if(stage==0 && !generalSeen)
        {
            for(int s=5;s<16;++s)
            {
                int id=g.m[0x45d+s];
                if(generalStride(id)<0)continue;
                generalSeen=true;
                cue=Cue::General;
                break;
            }
        }
        if(censorCooldown)--censorCooldown;
        if(!g.m[0x4f3] && bunny<0 && hideout-2*world>=60)
        {
            chance=hash(chance,frame);
            bunny=chance%4==0?0:bunnyTicks;
        }
        else if(bunny>=0 && bunny<bunnyTicks)++bunny;

        if(cooldown)--cooldown;
        // The fourth projectile slot also holds rifle rounds. Trigger once
        // on the release pose, even when scrolling repeats its first tick.
        bool released=g.m[0x491]==2 && g.m[0x4a0]>=7;
        bool throwing=released && !grenadeReleased;
        grenadeReleased=released;
        if(throwing && !dead)
        {
            // Match the raised hand at the end of the windup, independently
            // of whether another line of dialogue takes priority.
            int x=2*(g.m[0x41d]+(g.m[0x40d]?256:0))-24;
            int y=2*(g.m[0x42d]+world)-88;
            emit(Spoon,x+12,y-27,9+int(hash(frame,x)%4),-19,54,g.m[0x43d]!=0);
        }
        bool died=dead && !wasDead;
        bool revived=wasDead && !dead;
        wasDead=dead;
        // The tape sets this flag when control passes to the walk through the gate.
        if(g.m[0x4f7])
        {
            if(!victory)line=Mission;
            victory=true;
            delay=0;
            pendingLine=Quiet;
            return;
        }
        if(!entered)
        {
            entered=true;
            // Leave room for the rotor to fade after insertion.
            if(stage==0 || stage==1)
            {
                pendingLine=stage==0?Showtime:Diplomacy;
                delay=15;
            }
        }
        // The end encounter starts when the first reinforcement is spent.
        if(!bossStarted && !g.m[0x403] && g.m[0x4ef]<20 && !dead)
        {
            bossStarted=true;
            pendingLine=Quiet;
            delay=0;
            line=(g.m[0x4f3]&3)==1?Dance:Rock;
            cooldown=600;
            return;
        }
        if(died)
        {
            pendingLine=hash(chance,frame)%3==0?Back:Quiet;
            delay=pendingLine==Back?15:0;
        }
        else if(g.rescued)
        {
            pendingLine=Thanks;
            delay=12;
        }
        else if(revived && !comeback)
        {
            pendingLine=Bleed;
            delay=12;
        }
        else if(!cooldown && (pendingLine==Quiet || pendingLine==Censor) && !g.m[0x503] &&
                std::any_of(g.hits.begin(),g.hits.end(),[](auto hit){return hit.lethal && hit.blast;}))
        {
            constexpr Line kills[]={Bubblegum,Assembly,Delivery};
            pendingLine=kills[blastIndex%3];
            delay=21;
        }
        else if(!dead && !bossStarted && !cooldown && !censorCooldown && pendingLine==Quiet &&
                std::any_of(g.hits.begin(),g.hits.end(),[](auto hit){return hit.lethal && !hit.blast;}))
        {
            // Keep the original censor rolls. Each joke gets one slot in 200.
            unsigned roll=hash(chance,frame)%200;
            if(roll%10==0)pendingLine=Censor;
            else if(!rareSpoken && (roll==1 || roll==2))
                pendingLine=roll==1?Memory640K:MyMachine;
            if(pendingLine!=Quiet)delay=9;
        }
        if(delay && !--delay)
        {
            if(pendingLine==Back || pendingLine==Thanks || !dead)
            {
                line=pendingLine;
                if(line==Memory640K || line==MyMachine)rareSpoken=true;
                if(line==Censor)censorCooldown=450;
                else if(line==Showtime || line==Diplomacy || line==Bleed)
                {
                    if(line==Bleed)comeback=true;
                    cooldown=std::max(cooldown,150);
                }
                else cooldown=600;
                if(line==Bubblegum || line==Delivery || line==Assembly)++blastIndex;
            }
            pendingLine=Quiet;
        }
        // Reserve the gap before the first reinforcement for the boss challenge.
        if(throwing && !dead && line==Quiet && pendingLine==Quiet && (g.m[0x403] || bossStarted))
        {
            constexpr Line throws[]={Catch,HaveABlast,Dodge};
            line=throws[throwIndex++%3];
        }
    }

    static constexpr int radioX=34,radioY=2664;

    static constexpr int deckX=144,deckY=1800;

    void soundWaves(int x,int y,int halfWidth,int period)
    {
        // Three expanding arcs, softened at the outer edge and tips.
        for(int i=0;i<3;++i)
        {
            int age=(frame+i*period)%(3*period);
            float t=float(age)/(3*period);
            int radius=10+int(24*t),h=radius*3/5;
            int opacity=int(248*std::min(1.f,t*7)*(1-t*t*t));
            for(int j=-h;j<=h;++j)
            {
                int offset=halfWidth-6+int(std::sqrt(float(radius*radius-j*j)));
                int alpha=opacity*std::min(3,h+1-std::abs(j))/3;
                for(int side:{-1,1})
                {
                    int u=x+side*offset;
                    box(u-1,y+j+1,3,1,0x442718,alpha/2);
                    box(u-1,y+j,2,1,0xffefb5,alpha);
                }
            }
        }
    }

    void boombox()
    {
        int ground=deckY-2*scroll;
        if(area!=1 || ground<-8 || ground>field+72)return;
        // Vary the takeoff and height on each beat without using gameplay RNG.
        unsigned beat=hash(frame/26,deckY);
        int duration=13+int(beat%8);
        float t=std::clamp(float(frame%26-int((beat>>4)%5))/duration,0.f,1.f);
        float arc=4*t*(1-t);
        int lift=int(std::round(arc*(6+(beat>>8)%10)));
        int tilt=int(std::round(arc*(2+(beat>>16)%4)))*(beat&0x80000000u?1:-1);
        int x=deckX+tilt/2,y=ground-17-lift;
        int level=std::clamp(2-int(t*3)+int(hash(frame/4,11)%2),0,2);
        auto tile=art.boombox;
        int pose=level*(2*boomboxArt::maxTilt+1)+tilt+boomboxArt::maxTilt;
        tile.start+=pose*tile.pitch*tile.height;
        oval(deckX+3,ground,37-lift/3,6,0x23192c,135-lift*4);
        soundWaves(x,y,36,9);
        stamp(tile,x-tile.width/2,y-boomboxArt::center,tile.width,tile.height);
    }

    void fieldRadio()
    {
        int x=radioX,y=radioY-2*scroll;
        if(area || y<-16 || y>field+84)return;
        int left=x-art.station.width/4,top=y-37;
        oval(x,y,31,5,0x211727,140);
        soundWaves(x,top+24,30,14);
        stamp(art.station,left,top,art.station.width/2,art.station.height/2);
        auto whip=[&](int offset,int lean,int length) {
            int base=left+offset,root=top+11;
            stroke(base,root,lean,-length,0x090a0b,2);
            stroke(base,root,lean,-length,0x424448);
            box(base+lean-1,root-length-1,2,2,0x101114);
            box(base-1,root-4,3,6,0x101114);
        };
        whip(37,-6,55);
        whip(42,8,47);
        if(frame%31<18)
        {
            halo(left+6,top+14,4,0xff3d16,190);
            box(left+5,top+13,2,2,0xff6037);
            pixel(left+6,top+14,white);
        }
    }

    void drawBunny(int px,int py)
    {
        if(bunny<0 || bunny>=bunnyTicks)return;
        // Ears first, then the carrot sight, then a top-down cloaking wave.
        int t=bunny,x=586,y=hideout-2*scroll;
        feet=std::max(1,y-4); // Between the banana leaves and the flowering bush.
        int rise=std::min(t,15);
        int top=y-56+(15-rise)*(15-rise)/6;
        // Native screen pixels. Offset each ear from its root and cloak
        // all the overlapping pieces on the same scanline.
        auto paint=[&](int left,int row,std::string_view art,int ear=0)
        {
            int col=0;
            for(char ch:art)
            {
                if(ch=='/') { ++row; col=0; continue; }
                if(top+row>=y-10)continue;
                int u=left+col++;
                Color c;
                switch(ch)
                {
                    case '#':c=ink;break;
                    case 'W':c=0xfffef3;break;
                    case 'w':c=0xf2e5d7;break;
                    case 's':c=0xc4b1bf;break;
                    case 'd':c=0x89758f;break;
                    case 'p':c=0xff9b9e;break;
                    case 'P':c=0xdb5074;break;
                    case 'r':c=0x913552;break;
                    case 'b':c=0x54339b;break;
                    case 'v':c=0x9775f7;break;
                    case 'l':c=0xd6c6ff;break;
                    case 'y':c=0xffda4e;break;
                    case 'o':c=0xff9017;break;
                    case 'a':c=0xd64b12;break;
                    case 'g':c=0x53902b;break;
                    case 'G':c=0xc2e648;break;
                    default:continue;
                }
                int fade=std::clamp(256-(t-73-row/4)*14,0,256);
                int twitch=std::max(0,4-std::abs((t+ear*2)%32-5));
                int shift=fade<256?int(hash(row/2,t/2)%7)-3:0;
                u+=ear*twitch*std::max(0,17-row)/16;
                pixel(x+u+shift,top+row,fade>150 && fade<220?aqua:c,fade);
            }
        };
        paint(8,0,
            "..####/..#WWww#/#WWWWws#/#WwPPwws#/#WwPppws#/"
            "#WwPppPws#/#WwPppPws#/.#WwPppPws#/.#WwPppPws#/"
            "..#WwPppPws#/..#WwPppPws#/...#WwPppPws#/"
            "...#WwPPpPws#/....#WwPPpws#/....#WwrPPws#/"
            ".....#WwrPws#/.....#Wwwwss#/......#wwss#", -1);
        paint(25,1,
            ".......####/......#WWww#/.....#WWWwws#/....#WWppPws#/"
            "...#WWppPPws#/...#WppPPwsd#/..#WwppPPws#/"
            "..#WwppPwsd#/.#WwppPPws#/.#WwppPwsd#/"
            "#WwppPPws#/#WwpPPwsd#/#WwPPwws#/#WwPrwsd#/"
            "#Wwwwss#/#wwwssd#/#wwssd#",1);
        paint(8,13,
            "..........##..##/.........#WW##ww#/"
            "......###WWWwwwwww###/.....#WWWWWWWWWWwwwww#/"
            "....#WWWWWWWWWWWWwwwws#/...#WWWWWWWWWWWWWWwwwss#/"
            "...#WWWWWWWWWWWWWWwwwss#/"
            "..#WWW##WWWWWWWWW##wwwss#/"
            "..#WWWW###wwwww###wwwwss#/"
            "..#WWW####wwwww####wwwss#/"
            "..#WW#W###wwwww#W###wwws#/"
            "..#WW#####wwwww#####wwwss#/"
            ".#WWW#b###wwwww#b###wwwsss#/"
            "#WWwws###swwwwws###swwwwss#/"
            ".#WwppwwwWWWWWWWwwwppwwwsd#/"
            "#WWwwwwWWWWWWWWWWWwwwwwssd#/"
            ".#WwwWdWWWWWWWWWWWdwwwssd#/"
            "..#wwwWwwdww#wwdwwWwwssd#/"
            "...#swwwww##w##wwwwwssd#/"
            "....#sswwww#W#wwwwssd##/"
            ".....##dssw#W#wssssd#/.......##ddsssddd##/"
            ".........########");
        paint(18,27+int(t%10<4),"rppPr/.rPr/..#");
        paint(12,34,
            "..###........###/.#lvv##....##vvl#/"
            ".#vvlvb#yy#bvlvv#/#vvbbvb#yo#bvbbvb#/"
            "#vbvvb######bvbb#/.#bb##......##bb#");
        paint(8,39,
            "....##wwwwWWWWWWwwww###/...#WWwwwwWWWWWWwwwwsss#/"
            "..#WWwwwwWWWWWWWWwwwsssd#/..#WwwwwwWWWWWWWWwwwsssd#/"
            ".#WWwwwwwWWWWWWWWwwwssss#/.#wwwwwwwWWWWWWWwwwwsssd#/"
            ".#swwwwwwwWWWWWWwwwwsssd#/.#sswwwwwwwwwwwwwwwsssd#/"
            "..#dssswwwwwwwwwwwsssd#/...##dssssssssssssdd##");
        // Carrot, leaves, sight and two paws.
        paint(0,38,
            ".......########......######.....##/"
            "......#P#swwdd#.....#yyyooo#..##GG#/"
            "......#r#dddds######yyoaoooo##GGgg#/"
            ".......##ss##yyyyyyyyoooooooagggg###/"
            "....####yyyyyyyyyyyaoooooooaag#GGGGg#/"
            "..##yyyyyyyyoooaooooooooooaaagggggg#/"
            ".#yoooooooooooooooooaooooaaa#g##gg#/"
            "..##aaaaaaaooooooooooaaaaaa##gGg#/"
            "....#######aaaaaaaaaaaa####..#gg#/"
            "...........############.......##");
        feet=0;
        if(t<14 || t>=78)return;
        int u=x+7,v=top+39;
        int alpha=std::min({(t-14)*14,210,(78-t)*24});
        int sweep=std::max(0,39-t);
        int dx=px-u+sweep*2,dy=py-v-sweep*4;
        beam({u,v},{u+dx,v+dy},{
            .color={.45f,2.7f,10}, .radius=1,
            .rim={.015f,.22f,1.8f}, .glow=18,
            .spot={1.2f,4,16}, .intensity=alpha/210.f,
            .halo={.28f,.65f,1}
        });
    }
};
