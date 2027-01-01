#pragma once
#include "magazine.hpp"
#include <mango/image/surface.hpp>
#include "ambush.hpp"

struct Remix : Ambush
{
    using Ambush::Ambush;
    Magazine mag;
    bool playback=false;
    static constexpr int sightX=86,sightY=radioY+200;
    bool laserSight=false;
    struct Spark { int x,y,dx,dy,age; Color color; bool under; };
    std::array<Spark,128> sparks {};
    struct Foot { int x,y,distance; };
    struct Puff { int x,y,dx,dy,life; bool under; };
    std::array<Foot,16> steps {};
    std::array<Puff,48> dust {};
    unsigned nextPuff=0;
    struct Smoke { int x,y,life; bool under; };
    std::array<Smoke,12> smoke {};
    unsigned nextSmoke=0;
    int next = 0;
    std::array<int,16> previous {}, lastX {}, lastY {};
    std::array<int,3> bulletAge{};
    std::array<bool,16> mortarShell{};
    bool burstPlayed = false;
    bool shot = false, boom = false, impact = false;
    int flash = 0;
    int enemyShot=-1,rocket=-1,chargeX=-1;

    static constexpr std::string_view symbols="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.*<";
    void glyph(int x,int y,char ch,Color color,int scale=1)
    {
        auto index=symbols.find(ch);
        if(index==symbols.npos)return;
        auto t=Textures::crop(art.lettering,int(index)*20,scale==1?0:14,10*scale,14*scale);
        stamp(t,x,y,t.width,t.height,false,256,color);
    }

    void text(int x,int y,std::string_view s,Color c,int scale=1)
    {
        for(char ch:s)
        {
            glyph(2*x,2*y,ch,c,scale);
            x+=6*scale;
        }
    }

    // Decode the original screen codes without moving the shooting targets.
    void screenChar(int x,int y,int code,Color color)
    {
        if(code==0x78)
        {
            text((x+(y==48?6:-9))/2,y/2,"END",gold);
            return;
        }
        char ch=code>=0x5b && code<=0x77 ? "ABCDEFGHIJKLMNOPQRSTUVWXYZ.*<"[code-0x5b] :
                code>=0x21 && code<=0x2a ? '0'+code-0x21 : ' ';
        glyph(x+3,y+1,ch,ch=='*'?0xff6244:color);
    }

    void center(int y,std::string_view s,Color c,int scale=1)
    {
        text((W-int(s.size())*6*scale+scale)/2,y,s,c,scale);
    }

    static int sx(const Game& g,int slot)
    {
        return g.m[0x41d+slot]+(g.m[0x40d+slot]?256:0)-24;
    }
    static int sy(const Game& g,int slot) { return int(g.m[0x42d+slot])-54; }
    static float sourceGain(const Game& g,int stage,int x,int worldY,float range)
    {
        if(g.screen!=Game::Screen::Play || (g.m[0x4f3]&3)!=stage)return 0;
        int y=worldY-2*(g.m[0x403]*8+g.m[0x402]);
        float edge=std::clamp(std::min(y,field+40-y)/80.f,0.f,1.f);
        float dx=2*sx(g,0)+24-x,dy=2*sy(g,0)+36-y;
        return edge/(1.f+(dx*dx+dy*dy)/(range*range));
    }
    static float radioGain(const Game& g)
    {
        return 2.60f*sourceGain(g,0,radioX,radioY,270);
    }
    static float jukeboxGain(const Game& g)
    {
        return .47f*sourceGain(g,1,deckX,deckY,175);
    }

    void reset(bool keepEquipment=false)
    {
        if(!keepEquipment)laserSight=false;
        resetAmbush();
        scopeTick=0;
        mortarAge=32;
        mortarShell.fill(false);
        clearBlood();
        mag={};
        previous.fill(255);
        burstPlayed=false;
        sparks.fill({});
        particles.fill({});
        shrubs.clear();
        inLeaves.fill(false);
        tracer.fill({});
        dust.fill({});
        steps.fill({});
        smoke.fill({});
        blasts.fill({});
        detonations=0;
        flash=gateTick=0;
        insertion=duration;
    }
    void footstep(const Game& g,int slot,int x,int y,int id)
    {
        auto& step=steps[slot];
        int dx=x-step.x,dy=y-step.y;
        int distance=std::max(std::abs(dx),std::abs(dy));
        step.x=x;
        step.y=y;
        auto onFoot=[](int sprite) {
            return facing(sprite)>=0 || (sprite>=0xc0 && sprite<=0xc7) ||
                   sprite==0xcd || sprite==0xd3 || sprite==0xd4 || sprite==0xe4;
        };
        if(!onFoot(id) || !onFoot(previous[slot]) || distance>8 ||
           dyingEnemy(g,slot) || (slot==0 && g.m[0x503]))
        {
            step.distance=0;
            boots[slot]={};
            return;
        }
        step.distance+=distance;
        bool planted=step.distance>=(slot?20:16);
        trackBlood(slot,x,y,dx,dy,g.m[0x43d+slot]!=0,planted);
        if(!planted)return;
        step.distance=0;
        int a=g.m[0x4f3]&3;
        if((a==0 && y>=1424 && y<1504) ||
           (a==1 && ((y>=1040 && y<1248) || (y>=1616 && y<1696))) ||
           (a==3 && y>=2432 && (y-2432)%272<160))return;
        int side=(g.m[0x40a]&8)?-1:1;
        dust[nextPuff++%dust.size()]={x+side*6-dx,y-dy,-dx,-dy,16,g.m[0x43d+slot]!=0};
    }

    void footprints()
    {
        for(auto p:dust)if(p.life)
        {
            int age=16-p.life;
            int x=p.x+p.dx*age/7,y=p.y-scroll*2+p.dy*age/7;
            if(area==3 && unsigned(y)<field && unsigned(x)<width)
            {
                Color c=image[y*width+x];
                if((c&255)>(c>>16))continue;
            }
            below=p.under;
            feet=std::max(1,y);
            for(int i=-1;i<=1;i++)
            {
                int u=x+i*(3+age/3),v=y-age/2+(i?1:-2);
                int r=4+age/4-std::abs(i);
                oval(u,v+1,r+1,r,0x85482b,p.life*5);
                oval(u-1,v-1,r,r,0xffdf9f,p.life*12);
                oval(u-2,v-2,r-1,r-1,0xfff2cc,p.life*12);
                box(u+i*age,v-4-age/4,2,2,0xffeeaf,p.life*15);
            }
        }
        feet=0;
    }

    void advance(const Game& g,bool enhanced=true)
    {
        ++frame;
        shot=boom=impact=false;
        // The WAV contains the entire burst. Rearm only on trigger release,
        // using the same active-low fire bit for live play and demo input.
        if(g.stick & 16)burstPlayed=false;
        enemyShot=rocket=chargeX=-1;
        if(flash) --flash;
        if(g.screen!=Game::Screen::Play && g.screen!=Game::Screen::Finale)
        {
            reset(g.screen==Game::Screen::Report);
            return;
        }
        int world=g.m[0x403]*8+g.m[0x402];
        // Test the footprint, independent of the animated case height.
        if(enhanced && !laserSight && !arriving() && !g.m[0x4f3] && !g.m[0x503] &&
           std::abs(2*sx(g,0)+24-sightX)<=36 && std::abs(2*(sy(g,0)+world)+38-sightY)<=24)
            laserSight=true;
        for(auto& p:particles)if(p.age<p.life)++p.age;
        if((g.m[0x4f3]&3)==1 && scopeY-2*world>=24 && scopeY-2*world<field+58)
            scopeTick=(scopeTick+1)%270;
        else scopeTick=0;
        advanceAmbush(g,world);
        advanceBlood(g,world);
        if(mortarAge<32)++mortarAge;
        for(auto& b:blasts)if(b.life)--b.life;
        bool opened=world<112 && (g.m[0x4f3]&3)!=3 && g.m[g.m[0x405]*256+20]==0;
        gateTick=opened?std::min(16,gateTick+1):0;
        for(auto& p:smoke)if(p.life)--p.life;
        for(auto& p:dust)if(p.life)--p.life;
        for(auto& p:sparks)
        {
            if(!p.age)continue;
            --p.age;
            p.x+=p.dx; p.y+=p.dy; ++p.dy;
        }
        for(int s=0;s<16;++s)
        {
            int id=g.m[0x45d+s],x=sx(g,s)+12,y=sy(g,s)+10;
            footstep(g,s,x*2,2*(y+world)+18,id);
            // State 0x0e is also used for thrown grenades. Identify the
            // bridge round at launch, then follow its actual projectile slot.
            if(s>=5)
            {
                if(g.m[0x48d+s]!=0x0e)mortarShell[s]=false;
                else if(!mortarShell[s] && !(g.m[0x4f3]&3) && g.m[0x4b7+s-5]<=1 &&
                        atMortar(2*x,2*(y+world)))
                {
                    mortarShell[s]=true;
                    mortarAge=0;
                }
            }
            bool fired=id==0x90 && previous[s]!=id;
            bool blast=id==0x94 && previous[s]!=id;
            bool grenade=id>=0xad && id<=0xaf && (previous[s]<0xad || previous[s]>0xaf);
            // Finale slots blink every few ticks. Sequence the eleven charges
            // on a separate clock to keep the demolition legible.
            bool charge=g.screen==Game::Screen::Finale && g.age%4==0 && s==5+(g.age/4*7)%11;
            if(grenade || charge)
            {
                detonate(2*x,2*(y+world),g.m[0x43d+s]!=0);
                if(grenade) { boom=true; flash=4; }
                // Accent every third charge, including the last at tick 252.
                if(charge && g.age%12==0)chargeX=x;
            }
            if(fired && s>=1 && s<=3 && !(g.stick & 16) && !burstPlayed)
                shot=burstPlayed=true;
            if(s>=1 && s<=3)
            {
                auto& shift=tracer[s-1];
                int age=g.m[0x49c+s];
                if(fired)
                {
                    auto tip=muzzle(2*sx(g,0)+24,2*(sy(g,0)+world)+20,facing(g.m[0x45d]),g.m[0x43d]!=0);
                    shift={tip.x-2*x,tip.y-2*(y+world)};
                }
                else if(id==0x90 && age<=12)
                {
                    // Converge on the tape trajectory before maximum range.
                    shift.x=shift.x*(12-age)/(13-age);
                    shift.y=shift.y*(12-age)/(13-age);
                }
                else shift={};
                // f3935 also retires a round at age 15 without hitting terrain.
                bool hit=previous[s]==0x90 && id==0x94 && bulletAge[s-1]<14;
                if(id==0x90 || hit)strike(s-1,2*x+shift.x,2*(y+world)+shift.y,hit,fired,g.m[0x43d+s]!=0);
                if(hit && !inLeaves[s-1])
                {
                    for(int i=0;i<8;++i)
                    {
                        unsigned n=hash(frame+i,s);
                        sparks[next++%sparks.size()]={x*8,(y+world)*8,int(n%41)-20,
                            -4-int((n>>9)%22),5+i%4,i%2?0xffbc48u:0xfffcd3u,g.m[0x43d+s]!=0};
                    }
                }
                bulletAge[s-1]=age;
            }
            if(fired && s>=5)enemyShot=x;
            if(id>=0xe9 && id<=0xeb && (previous[s]<0xe9 || previous[s]>0xeb))rocket=x;
            // The player bullet animation cycles back through 0x94. Only
            // the first frame cues audio. Chips and sparks replace the fireball.
            if(id==0x94 && s>=1 && s<=3)
            {
                impact|=previous[s]==0x90;
                blast=false;
            }
            if(blast)
            {
                flash=3;
                // Impacts revisit their opening sprite on the way out.
                int last=previous[s];
                impact|=last<0x94 || last>0x97;
            }
            if(blast)smoke[nextSmoke++%smoke.size()]={2*x,2*(y+world),30,g.m[0x43d+s]!=0};
            if((fired && s>=5) || blast)
            {
                for(int i=0;i<(blast?22:5);++i)
                {
                    unsigned n=hash(frame+i,s);
                    int v=blast?24:11;
                    sparks[next++%sparks.size()]={x*8,(y+world)*8,int(n%(2*v))-v,
                        int((n>>9)%(2*v))-v-4,blast?10+int(n%13):4, i%3?0xff932du:0xfff58cu,g.m[0x43d+s]!=0};
                }
            }
            previous[s]=id;
            if(id==0x90)
            {
                if(fired)lastX[s]=x,lastY[s]=y;
                else lastX[s]=x-int(int8_t(g.m[0x46d+s])),lastY[s]=y-int(int8_t(g.m[0x47d+s]));
            }
        }
    }

    static Role uniform(int slot)
    {
        if(!slot)return Scout;
        return Role(1+(slot+1)%3);
    }

    void falling(int x,int y,int age,Role role,bool pit)
    {
        int dir=role==Scout?4:3;
        if(pit)
        {
            oval(x,y+15,23,6,0x21142b);
            int saved=limit;
            limit=std::min(limit,y+16);
            fighter(x,y+std::min(44,age*2),dir,0,role,Surrender);
            limit=saved;
        }
        else
        {
            if(age<4)fighter(x,y-age,dir,0,role,Flinch);
            else if(age<8)fighter(x,y-4,dir,0,role,Stagger);
            else if(age<13)fighter(x,y-(13-age),dir,0,role,Tumble);
            else fighter(x,y,dir,0,role,Down);
        }
        for(int i=0;i<8;++i)
        {
            int side=(i&1)?1:-1;
            int t=age-i%4;
            if(t<0 || t>=19)continue;
            int u=x+side*(8+t+i%3*3),v=y+14-(t*(19-t))/9;
            oval(u,v,1+t/4,1+t/6,0xffcb82,195-9*t);
            box(u,v-1,2,2,0xffefd7,220-10*t);
        }
    }

    void shellIcon(int x,int y,Color shell,bool spoon=true)
    {
        oval(x,y,7,8,ink);
        oval(x,y,6,7,mix(shell,ink,133));
        oval(x-1,y-1,5,6,shell);
        oval(x-2,y-2,3,4,mix(shell,white,70));
        for(int d:{-2,2})
        {
            box(x-5,y+d,11,1,ink,190);
            box(x+d,y-5,1,11,ink,180);
        }
        box(x-2,y-9,6,3,ink);
        box(x-1,y-9,6,2,0xaab8ab);
        box(x,y-9,4,1,white);
        if(spoon)stroke(x+5,y-9,2,5,0xcac1aa,1);
        box(x-4,y-4,2,2,white);
    }

    void grenade(int x,int y,int id,bool hostile)
    {
        int phase=(id>=0xd0?id-0xd0:id-0x91);
        y+=phase==0?-12:phase==1?-6:1;
        Color shell=hostile?0xfc3e20:0x9aca45;
        halo(x,y,14,shell,76);
        shellIcon(x,y,shell,hostile || !grenadeReleased);
        if(frame%6<3)box(x+4,y-10,3,3,gold);
    }

    // Keep the walking legs. Turn the upper body side-on so the magazine
    // well, support hand and falling magazine stay visible in every direction.
    void changeMagazine(int x,int y,int dir,int step)
    {
        int t=Magazine::reloadTicks-mag.reload;
        bool flip=dir>4;
        int d=flip?-1:1,cell=7+step;
        int dip=std::min({t/2,3,mag.reload/2});
        int top=y-36+dip;
        heroShadow(x,y+18,cell,flip);
        auto part=[&](int row,int h,int py,int height) {
            stamp(Textures::crop(art.troops,cell*64,row,64,h),x-32,py,64,height,flip);
        };
        part(35,19,top+35,19-dip);
        part(3,26,top+3,26);
        // Omit the fixed magazine and forward grip below the receiver.
        stamp(Textures::crop(art.troops,cell*64,29,38,6),x-(flip?6:32),top+29,38,6,flip);
        int well=x+d*7,base=top+30;
        auto clip=[&](int u,int v,int dx,int dy,int opacity) {
            stroke(u,v,dx,dy,ink,6,opacity);
            stroke(u,v,dx,dy,0x434751,4,opacity);
            stroke(u-d,v,dx,dy,0xa6afa6,1,opacity);
            stroke(u+dx-2,v+dy,4,0,ink,2,opacity);
        };
        if(t<7)clip(well,base,d,6,256);
        else if(t<31)
        {
            int a=t-7;
            int fall=std::min(22,a*a/5);
            clip(well+d*a,base+fall,d*std::min(a/2,6),std::max(0,6-a/2),
                 std::min(256,(31-t)*32));
        }
        int reach=std::clamp(34-t,0,13);
        int u=well+d*reach/2,v=base+reach;
        if(t>=21)clip(u,v,d,6,256);
        int handX=t<7?well+d*(7-t):u;
        int handY=t<21?base+std::clamp(t-6,0,10):v+2;
        if(t>=36 && t<46)
        {
            handX=well-d*(5-std::abs(t-41));
            handY=base-3;
        }
        int elbowX=x-4*d,elbowY=base+5+(handY-base)/2;
        for(int w:{7,5,3})
        {
            Color skin=w==7?ink:w==5?0xa64a2b:0xf79955;
            stroke(x-7*d,base,3*d,elbowY-base,skin,w);
            stroke(elbowX,elbowY,handX-elbowX,handY-elbowY,skin,w);
        }
        stroke(elbowX,elbowY-2,(handX-elbowX)/2,(handY-elbowY)/2,0xffcb76,1);
        box(handX-d*4-1,handY-2,3,5,0x382633);
        box(handX-3,handY-2,7,6,ink);
        box(handX-2,handY-1,5,4,0xc96a36);
        box(handX-2,handY-1,4,2,0xffce81);
    }

    void encounter(const Game& g,int s,int x,int y,int id)
    {
        int state=g.m[0x48d+s];
        int age=s>=5?g.m[0x4b7+s-5]:g.m[0x4e6];
        Role role=uniform(s);
        int dir=facing(id);
        if(!s && g.m[0x503])falling(x,y,age,Scout,g.m[0x503]==2);
        // The tape shares the death state between trenches, windows and
        // field pits. Only the latter should draw a hole under the gunner.
        else if(s>=5 && state==0x1d && inFortressWindow(y))
            windowGunner(x,y,age*2);
        else if(s>=5 && state==0x1d && area==1)
            gunnerSprite(x,y+2,age*2);
        else if(dyingEnemy(g,s))
            falling(x,y,age,role,state==0x1d);
        else if(!s && g.m[0x491]==2 && g.m[0x4a0]<16)
        {
            int t=g.m[0x4a0];
            fighter(x,y,1,0,Scout,t<4?Windup:t<7?Pitch:t<11?Release:Follow);
        }
        else if(dir>=0)
        {
            int step=((g.m[0x40a]>>2)&3);
            int move=(g.m[0x46d+s]||g.m[0x47d+s]||(!s && g.m[0x404]))?1:0;
            int stride=move*(step==0?-1:step==2?1:0);
            if(!s && mag.reload)changeMagazine(x,y,dir,stride);
            else fighter(x,y,dir,stride,role);
        }
        else if(id==0xa4 || id==0xa5 || id==0xde)
            fighter(x,y,1,0,role,id==0xa4?Windup:id==0xa5?Pitch:Follow);
        else if(area==0 && s>=5 && state==0x0d && atMortar(x,y+2*scroll))
        {
            int phase=age%64;
            if(phase>=53)
            {
                // Reach over the rim and lower the round tail first.
                int reach=std::min(7,phase-53);
                fighter(x+5,y,5,0,role,Pitch);
                int u=x-10-reach*2,v=y-36+reach;
                stroke(x-4,y-23,u-x+4,v-y+27,ink,6);
                stroke(x-4,y-23,u-x+4,v-y+27,0xc37840,4);
                stroke(u-1,v-3,4,11,ink,6);
                stroke(u-1,v-3,4,11,0x84834c,3);
                box(u-2,v-5,3,3,gold);
                box(u+1,v+2,5,4,0xf5ae63);
            }
            else fighter(x+5,y,5,0,role,phase>=46?Windup:id==0xcd?Ready:Follow);
        }
        else if(id>=0xcd && id<=0xcf)
        {
            int t=age&31;
            Pose pose=id==0xcd?Run:id==0xcf?(t<6?Pitch:t<10?Release:Follow):t>=15?Follow:Windup;
            fighter(x,y,5,0,role,pose);
        }
        else if(id==0xe3 || id==0xe4 || id==0x15)
            fighter(x,y,id==0x15?6:5,0,role,id==0xe4?Run:Ready);
        else if(id==0xc0 || id==0xc1 || id==0xc6 || id==0xc7 || id==0xd3 || id==0xd4)
            fighter(x,y,id>=0xd3?2:id>=0xc6?6:4,(id&1)?1:-1,role);
        else if(id>=0xc2 && id<=0xc5)
            fighter(x,y,4,(id&1)?1:-1,Prisoner,id>=0xc4?Surrender:Bound);
        else if(mortarShell[s] && id>=0xd0 && id<=0xd2)
        {
            // Start at the muzzle, converging on the tape arc as the shell rises.
            int offset=std::max(0,22-age);
            x-=offset;
            y-=offset;
            int dy=std::clamp((age-39)/4,-8,8);
            glow(x,y,0,0,17,0xff4b12,105);
            stroke(x,y,7,-dy,ink,5);
            stroke(x+7-dy/3,y-dy-3,dy*2/3,6,ink,3);
            stroke(x+7-dy/3,y-dy-3,dy*2/3,6,0xc6b38d);
            stroke(x,y,7,-dy,0xa19c77,2);
            oval(x-2,y+dy/3,6,6,ink);
            oval(x-2,y+dy/3,4,4,0xe73913);
            box(x-5,y+dy/3-2,4,2,0xffdf75);
        }
        else if((id>=0x91 && id<=0x93)||(id>=0xd0 && id<=0xd2))
            grenade(x,y,id,s>=5);
        else if(id==0xfc || id==0xfd)
        {
            int d=id==0xfc?1:-1;
            stroke(x,y,d*15,-8,ink,7);
            stroke(x,y-1,d*15,-8,0xc0d54e,3);
            box(x-4,y-3,10,9,ink);
            box(x-2,y-2,6,5,0xd97530);
        }
        else if(id==0xf4 || id==0xf5)
        {
            int d=id==0xf4?-1:1;
            for(int j=0;j<20;++j)box(x-(d<0?j:0),y-16+j,1+j,2,0xffe994,120);
        }
    }

    void bonus(int x,int y,int id,int age)
    {
        x=std::clamp(x-23,3,width-49);
        y=std::clamp(y-36-std::min(age,25),3,field-18);
        for(int pass=0;pass<2;++pass)
        for(int k=0;k<4;++k)
        {
            char d=k?'0':id==0xbc?'2':'1';
            if(pass)glyph(x+k*12,y,d,0xffe26b);
            else for(int dx:{-1,1})for(int dy:{-1,1})
                glyph(x+k*12+dx,y+dy,d,0x291822);
        }
    }

    void layer(const Game& g,int slot,int y)
    {
        feet=std::max(1,y+18);
        below=g.m[0x43d+slot]!=0;
    }

    void sightCase()
    {
        int base=sightY-2*scroll;
        if(laserSight || base<0 || base>field+80)return;
        // A short hop with a pause on landing and a contracting shadow.
        int t=std::min(frame%36,22);
        int lift=t*(22-t)/8;
        int x=sightX,y=base-18-lift;
        oval(x,base,32-lift/2,6,ink,170-lift*5);
        box(x-35,y-16,70,34,ink);
        box(x-33,y-14,66,29,0x535f64);
        box(x-33,y-14,66,3,0xb4c7bc);
        box(x-33,y+10,66,5,0x303743);
        box(x-31,y-9,62,18,0x240e20);
        for(int side:{-1,1})
        {
            box(x+side*25-3,y-15,6,6,gold);
            box(x+side*25-3,y+10,6,6,0xc47924);
        }
        int left=x-29;
        for(char ch:std::string_view("LASER"))
        {
            glyph(left,y-7,ch,0xffc7aa);
            left+=12;
        }
        // Lit red reticle above the latch.
        int v=y-29;
        halo(x,v,20,0xff142b,150+lift*6);
        for(int side:{-1,1})
        {
            box(x+side*8-3,v-1,7,3,0xff4141);
            box(x-1,v+side*8-3,3,7,0xff4141);
        }
        oval(x,v,3,3,white);
    }

    void drawSight(const Game& g)
    {
        int x=2*sx(g,0)+24,y=2*sy(g,0)+20;
        // f39e1 uses 16 aim angles, including intermediate turns between
        // the eight poses. f3935 retires each shot after 15 ticks.
        int aim=g.m[0x4e1]&15;
        int dir=facing(g.m[0x45d]);
        auto tip=barrelTip(x,y,dir<0 ? ((aim+1)/2)%8 : dir);
        auto reach=[&](int origin,int velocity) {
            return 2*(int8_t(g.m[origin+aim])+15*int8_t(g.m[velocity+aim]));
        };
        beam({tip.x,tip.y},{x+reach(0x3617,0x35f7),y+reach(0x3627,0x3607)},laserStyle(.32f));
    }

    void actors(const Game& g)
    {
        fieldRadio();
        boombox();
        if(!g.m[0x4f3])sightCase();
        blood(true);
        bootMarks();
        footprints();
        for(auto p:smoke)if(p.life)
        {
            int age=30-p.life;
            below=p.under;
            feet=std::max(1,p.y-scroll*2+9);
            for(int i=0;i<8;i++)
            {
                int dx=int(hash(i,p.x)%27)-13;
                int u=p.x+dx*(age+10)/16;
                int v=p.y-scroll*2-age*(i%4+2)/4;
                int r=5+age/3+i%3;
                oval(u,v,r,r,0x382730,p.life*6);
                oval(u-1,v-3,r-2,r-2,i%2?0x78615c:0x54454b,p.life*6);
                oval(u-3,v-5,r/2,r/2,0xd7ac89,p.life*4);
            }
        }
        feet=0;

        for(const auto& b:blasts)if(b.life)explosion(b);
        for(int s=15;s>=0;--s)
        {
            int id=g.m[0x45d+s],x=2*sx(g,s)+24,y=2*sy(g,s)+20;
            // The death timer runs even on alternate frames with a blank sprite.
            bool dying=dyingEnemy(g,s);
            if((id==255 && !dying) || id==0x90 || x < -90 || x > width+90 || y < -40 || y > field+45)continue;
            layer(g,s,y);
            if(id==0xbc || id==0xbd)continue;
            if(s>=1 && s<=3 && id>=0x94 && id<=0x97)continue;
            if(dying) { encounter(g,s,x,y,id); continue; }
            if(id>=0xb0 && id<=0xb7)
            {
                if(!(id&1))bike(x+24,y,id==0xb6?1:-1);
            }
            else if(id==0xf1 || id==0xf2)
            {
                if(id==0xf1)truck(x+24,y);
            }
            else if(id==0xbb)crate(x,y);
            else if(id>=0xe5 && id<=0xe8)launcher(x,y,id,uniform(s));
            else if(id>=0xe9 && id<=0xeb)
            {
                int dx=(id==0xe9?0:id==0xea?-1:1);
                stroke(x-7*dx,y-9,14*dx,18,ink,6);
                stroke(x-7*dx,y-9,14*dx,18,0xffcb6d,3);
                halo(x-7*dx,y-10,13,0xff6017,172);
                oval(x-7*dx,y-10,3,3,white);
            }
            else if(id==0xc8 || id==0xc9 || id==0xca || id==0xec || id==0xed)
                gunner(x,y,id>=0xec);
            else if(id==0xf3)jeep(x,y);
            else if(generalStride(id)>=0)continue;
            else encounter(g,s,x,y,id);
            if(id>=0x94 && id<=0x97)
            {
                int size=7+(id-0x94)*2;
                for(int j=0;j<9;++j)
                {
                    float t=j*2.39996f+frame*.1f;
                    int u=x+int(size*std::cos(t)),v=y+int(size*std::sin(t));
                    int r=size/2+3+int(hash(j,id)%5);
                    oval(u,v,r,r,0x812232,202);
                    oval(u,v-2,r-2,r-2,0xf74913,235);
                    oval(u,v-2,r-4,r-4,0xffbd30);
                }
                for(int j=0;j<28;j++)
                {
                    unsigned k=hash(j,frame/3);
                    int u=x+int(k%(size*3))-size*3/2;
                    int v=y+int((k>>12)%(size*3))-size*2;
                    box(u,v,3+k%5,3+(k>>8)%7,k%2?0xff7621:0xffdd45);
                }
                oval(x,y,size,size,0xffa623);
                oval(x,y-2,size-3,size-3,0xfffdb1);
                halo(x,y,2*size,0xffc42d,76);
            }
        }
        blood(false);
        for(auto p:sparks)if(p.age)
        {
            below=p.under;
            int y=p.y/4-2*scroll;
            feet=std::max(1,y);
            stroke(p.x/4,y,-p.dx/6,-p.dy/6,p.age<4?0xdb582b:p.color,p.age>8?2:1);
        }
        feet=0;
        foliage(g);
        if(laserSight && !g.m[0x503] && g.screen==Game::Screen::Play)drawSight(g);
        if(!g.m[0x503])drawBunny(2*sx(g,0)+24,2*sy(g,0)+13);
        drawParticles();
        // The general often occupies slot 15, behind every reinforcement.
        // Draw him above the crowd and foliage, but below incoming fire.
        for(int s=5;s<16;++s)
        {
            int stride=generalStride(g.m[0x45d+s]);
            if(stride>=0)
                general(2*sx(g,s)+24,2*sy(g,s)+20,stride,int8_t(g.m[0x46d+s])<0);
        }
        // Keep actionable information in front of both canopy and particles.
        for(int s=15;s>=0;--s)
        {
            int id=g.m[0x45d+s],x=2*sx(g,s)+24,y=2*sy(g,s)+20;
            if(id==0x90)
            {
                layer(g,s,y);
                bool danger=s>=5;
                Color color=danger?0xff321c:0xffcc30;
                int dx=2*lastX[s]-x,dy=2*lastY[s]-y;
                if(s>=1 && s<=3)
                {
                    if(!bulletAge[s-1]) { feet=0; continue; }
                    x+=tracer[s-1].x;
                    y+=tracer[s-1].y;
                    dx+=tracer[s-1].x/12;
                    dy+=tracer[s-1].y/12;
                }
                if(std::abs(dx)+std::abs(dy)<40)
                {
                    stroke(x,y,dx,dy,color,4,92);
                    stroke(x,y,dx,dy,color,2);
                    if(!danger)stroke(x,y,dx*2/3,dy*2/3,0xffffca,2);
                }
                halo(x,y,danger?19:10,color,danger?134:95);
                oval(x,y,danger?6:4,danger?6:4,ink);
                oval(x,y,danger?5:3,danger?5:3,color);
                oval(x,y,2,2,white);
                feet=0;
            }
            if(s==0 && !g.m[0x503])
            {
                int h=y-39+((frame/8)%3);
                stroke(x-6,h,6,5,ink,5);stroke(x,h+5,6,-5,ink,5);
                stroke(x-6,h,6,5,aqua,2);stroke(x,h+5,6,-5,aqua,2);
            }
        }
        if(flash)box(0,0,width,field,0xffb546,flash*13);
        for(int s=5;s<16;s++)
        {
            int id=g.m[0x45d+s];
            if(id==0xbc || id==0xbd)
                bonus(2*sx(g,s)+24,2*sy(g,s)+20,id,g.m[0x4b7+s-5]);
        }
    }
    void panel(const Game& g)
    {
        const auto& m=g.m;
        rect(0,F,W,24,ink);
        box(0,field,width,1,0xffc64a);
        box(0,field+1,width,1,0xc9793d);
        for(int j=0;j<44;++j)
            box(0,field+4+j,width,1,mix(0x28213c,ink,j*6));
        rect(0,F+1,W,1,0x52293b);
        auto number=[&](int x,int y,int v,int digits,Color color) {
            for(int i=0;i<digits;++i,v>>=4)
            {
                char ch='0'+(v&15);
                text(x+6*(digits-i-1),y,{&ch,1},color);
            }
        };
        int stage=area==3?3:area+1;
        text(5,172,"AREA",gold); number(35,172,stage,1,white);
        text(5,182,"SCORE",0xac93ad);number(40,182,g.word(0x4f8),4,white);text(64,182,"00",white);
        text(85,182,"HI",0xac93ad); number(103,182,(m[0xf36]<<8)|m[0xf37],4,white);text(127,182,"00",white);
        stamp(Textures::crop(art.troops,13*64+11,8,33,22),103,342,27,18);
        number(69,172,m[0x500],2,white);
        shellIcon(188,352,0xb7d454);
        number(103,172,m[0x4ff],2,white);
        if(!playback)
        {
            Color ammo=mag.reload?gold:mag.rounds<=6?0xff6945:white;
            if(mag.reload)text(205,172,"LOADING",ammo);
            else
            {
                text(205,172,mag.automatic?"AUTO":"AMMO",gold);
                number(237,172,mag.rounds/10*16+mag.rounds%10,2,ammo);
            }
            int bars=mag.reload?(Magazine::reloadTicks-mag.reload)*30/Magazine::reloadTicks:mag.rounds;
            for(int i=0;i<30;++i)
            {
                int x=410+i*7+(i/5)*2;
                box(x,367,5,9,i<bars?(mag.reload?aqua:mag.rounds<=6?0xff6945:gold):0x493850);
                if(i<bars)box(x,366,5,2,white);
            }
        }
    }

    void sunset()
    {
        for(int y=0;y<H;++y)
        {
            Color c=y<100?mix(0x37184a,0xff653b,y*256/100):mix(0xff653b,0xffd365,(y-100)*5);
            rect(0,y,W,1,c);
            if(y>=53 && y<146 && (y<115 || y%5<3))
            {
                int w=int(std::sqrt(47*47-(y-99)*(y-99)));
                rect(160-w,y,2*w,1,mix(white,gold,(y-53)*2));
            }
        }
        for(int k=0;k<36;++k)
        {
            int x=int((hash(k,1)+frame/6)%410)-75,y=hash(k,2)%116;
            rect(x,y,10+hash(k,4)%63,1+hash(k,3)%2,0xdf594e);
        }
        for(int layer=0;layer<3;++layer)
        for(int x=0;x<W;++x)
        {
            int y=123+layer*16+int(11*std::sin(x*.054+layer)+6*std::sin(x*.125))-int(hash(x,layer)%5);
            rect(x,y,1,H-y,layer==0?0x9c3546:layer==1?0x52213e:ink);
        }
        for(int side:{-1,1})
        for(int i=0;i<4;++i)
            palm(160+side*(104+16*i),112+int(hash(i,side)%27),side,true);
        // A distant patrol passes above the report panel.
        int x=694-(frame%820),y=64+int(4*std::sin(frame*.06));
        stamp(art.huey,x-32,y,98,33,false,256,ink);
        int length=frame%2?52:24;
        box(x-1-length,y+1,length*2,2,ink);
        stroke(x+56,y+(frame%2?9:-1),10,frame%2?-10:10,ink,2);
        if(frame%40<7)box(x+63,y,2,2,0xff3722);
    }

    // Center-crop the 16:9 painting to fill the whole canvas.
    static constexpr int paintingWidth=682;
    void titlePainting()
    {
        constexpr int border=(paintingWidth-width)/2;
        if(gpu)
        {
            queue(-border,0,paintingWidth,height,{-3,paintingWidth,height,paintingWidth},0xffffff,256);
            return;
        }
        static const auto painting=[] {
            std::vector<uint32_t> pixels;
            Textures::painted(pixels,"title.jpg",paintingWidth,height,true);
            return pixels;
        }();
        for(int y=0;y<height;++y)
            std::copy_n(painting.begin()+y*paintingWidth+border,width,image.begin()+y*width);
    }

    static constexpr std::string_view version="V" GAME_VERSION;
    bool vectorTitle=false;
    enum class Choice { NoneSelected, Yes, No, Help, Highscore, Volume };
    Choice hover=Choice::NoneSelected, pressed=Choice::NoneSelected;
    struct Button
    {
        Choice choice;
        int x,y,w,h;
        std::string_view label;
    };
    static constexpr int controlsH=15,controlsY=height-6-controlsH,promptY=(height-40)/2;
    // Logical rows in the double-resolution title texture.
    static constexpr int quitH=20,labelsRow=40,quitRow=labelsRow+controlsH,digitsRow=quitRow+2*quitH;
    static constexpr int helpRow=digitsRow+10*controlsH;
    static constexpr int pauseRow=helpRow+height;
    static constexpr int pauseWidth=136,pauseX=(width-pauseWidth)/2;
    static constexpr int pauseY=height/2-40,pauseStep=24;
    static constexpr int digitWidth=10;
    static PauseMenu::Item pauseHit(double x,double y)
    {
        if(x>=pauseX && x<pauseX+pauseWidth)
            for(int i=0;i<2;++i)
            {
                int top=pauseY+(i+1)*pauseStep;
                if(y>=top && y<top+quitH)return PauseMenu::rows[i].item;
            }
        return PauseMenu::None;
    }
    static constexpr Button titleButtons[]={
        {Choice::Help,151,controlsY,72,controlsH,"F1  HELP"},
        {Choice::Highscore,229,controlsY,84,controlsH,"HIGHSCORE"}
    };
    static constexpr Button slider{Choice::Volume,319,controlsY,171,controlsH,"VOLUME"};
    static constexpr int trackLeft=slider.x+63,trackWidth=75;
    int volume=60;
    bool muted=false;

    static int volumeAt(double x)
    {
        return std::clamp(int(std::round((x-trackLeft)*100/trackWidth)),0,100);
    }

    static constexpr Button helpButtons[]={
        {Choice::Help,480,21,136,quitH,"F1  MAIN MENU"}
    };
    static constexpr Button quitButtons[]={
        {Choice::Yes,257,194,58,quitH,"YES"}, {Choice::No,325,194,58,quitH,"NO"}
    };

    static Choice buttonHit(const auto& buttons,double x,double y)
    {
        for(auto b:buttons)
            if(x>=b.x && x<b.x+b.w && y>=b.y && y<b.y+b.h)return b.choice;
        return Choice::NoneSelected;
    }

    void buttonFrame(const Button& b)
    {
        bool over=hover==b.choice;
        box(b.x,b.y,b.w,b.h,over?gold:0x677682);
        box(b.x+1,b.y+1,b.w-2,b.h-2,over?(pressed==b.choice?0x495663:0x314251):0x172531);
    }

    void titleControls()
    {
        int phase=frame%60;
        int alpha=std::clamp(std::abs(phase-30)*32-160,0,256);
        if(alpha)
        {
            for(int i=0;i<18;++i)
                box(144+i,promptY+2+i,352-2*i,36-2*i,0x06080e,alpha/24);
            if(gpu && vectorTitle)
                textStrip(0,promptY,width,40,0,alpha);
            else if(alpha>=128)
                center((promptY+12)/2,"PRESS SPACE OR FIRE TO START",white);
        }
        auto compactLabel=[&](int cx,std::string_view word,int hot) {
            int x=cx-int(word.size())*4;
            for(char ch:word)
            {
                auto index=symbols.find(ch);
                if(index!=symbols.npos)
                {
                    auto tile=Textures::crop(art.lettering,int(index)*20,0,10,14);
                    stamp(tile,x,controlsY+2,7,10,false,256,hot>0?gold:white);
                }
                --hot;
                x+=8;
            }
        };
        for(auto b:titleButtons)
        {
            buttonFrame(b);
            if(!gpu || !vectorTitle)compactLabel(b.x+b.w/2,b.label,b.choice==Choice::Help?2:1);
        }
        buttonFrame(slider);
        if(gpu && vectorTitle)textStrip(0,controlsY,width,controlsH,labelsRow);
        else compactLabel((slider.x+trackLeft)/2,slider.label,0);
        int level=muted ? 0 : volume;
        int y=slider.y+slider.h/2,fill=level*trackWidth/100;
        box(trackLeft,y-1,trackWidth,3,0x657785);
        if(fill)box(trackLeft,y-1,fill,3,gold);
        box(trackLeft+fill-2,y-4,5,9,pressed==Choice::Volume?gold:white);
        auto number=std::to_string(level);
        if(gpu && vectorTitle)
        {
            int x=slider.x+slider.w-5-7*int(number.size());
            for(char digit:number)
            {
                textStrip(x,controlsY,digitWidth,controlsH,digitsRow+(digit-'0')*controlsH);
                x+=7;
            }
        }
        else compactLabel(slider.x+slider.w-4-4*int(number.size()),number,3);
    }

    void drawQuit()
    {
        clearBatch();
        feet=scenery=0;
        limit=height;
        titlePainting();
        box(0,0,width,height,ink,142);
        box(227,165,186,53,gold);
        box(228,166,184,51,0x07121b);
        for(auto b:quitButtons)buttonFrame(b);
        if(gpu && vectorTitle)
        {
            textStrip(0,quitButtons[0].y-quitH,width,2*quitH,quitRow);
            return;
        }
        auto label=[&](int cx,int cy,std::string_view word,Color initial) {
            int x=cx-(int(word.size())*10-2)/2;
            for(size_t i=0;i<word.size();++i)
            {
                auto index=symbols.find(word[i]);
                if(index==symbols.npos)continue;
                auto tile=Textures::crop(art.lettering,int(index)*20,0,10,14);
                stamp(tile,x+10*i,cy-5,8,11,false,256,i?white:initial);
            }
        };
        label(width/2,183,"QUIT COMMANDO",white);
        for(auto b:quitButtons)
        {
            bool down=hover==b.choice && pressed==b.choice;
            label(b.x+b.w/2,b.y+b.h/2+(down?1:0),b.label,gold);
        }
    }

    static constexpr Color moveTint=0xffc04b, reloadTint=0x65efda, grenadeTint=0x9ee66b, fireTint=0xff7655;
    // The same anchor points and colors drive the font and bitmap paths.
    static void helpLabels(auto draw)
    {
        draw(24,18,"CONTROLS",white,2);
        draw(28,78,"MOVE",moveTint,1);
        draw(188,78,"RELOAD",reloadTint,1);
        draw(148,264,"GRENADE",grenadeTint,1);
        draw(518,78,"LMB",fireTint,1);
        draw(518,98,"FIRE",white,1);
        draw(518,158,"RMB",reloadTint,1);
        draw(518,178,"RELOAD",white,1);
        draw(542,354,version,0x889da4,1);
    }

    void drawHelp()
    {
        clearBatch();
        feet=scenery=0;
        limit=height;
        titlePainting();
        box(0,0,width,height,0x07121b,227);
        box(0,0,width,3,gold);
        auto& back=helpButtons[0];
        buttonFrame(back);
        box(24,60,592,1,0x6a6d57);

        // Help image coordinates in logical pixels, independent of display scale.
        constexpr int keyboardX=16, keyboardY=113, mouseX=408, mouseY=85;
        stamp(art.keyboard,keyboardX,keyboardY,art.keyboard.width,art.keyboard.height);
        stamp(art.mouse,mouseX,mouseY,art.mouse.width,art.mouse.height);
        auto leader=[&](int x,int y,int endX,int endY,Color tint) {
            int left=std::min(x,endX),top=std::min(y,endY);
            box(left-1,endY-1,std::abs(endX-x)+4,4,ink);
            box(x-1,top-1,4,std::abs(endY-y)+4,ink);
            box(left,endY,std::abs(endX-x)+2,2,tint);
            box(x,top,2,std::abs(endY-y)+2,tint);
            oval(x,y,4,4,ink);
            oval(x,y,2,2,tint);
        };
        leader(keyboardX+78,keyboardY+30,49,99,moveTint);
        leader(keyboardX+126,keyboardY+30,220,99,reloadTint);
        leader(keyboardX+172,keyboardY+121,keyboardX+172,256,grenadeTint);
        leader(mouseX+23,mouseY+42,510,84,fireTint);
        leader(mouseX+74,mouseY+42,510,165,reloadTint);
        box(24,293,592,1,0x48534b);
        if(gpu && vectorTitle)
            textStrip(0,0,width,height,helpRow);
        else
        {
            helpLabels([&](int x,int y,std::string_view word,Color tint,int scale) {
                text(x/2,y/2,word,tint,scale);
            });
            int x=back.x+(back.w-int(back.label.size())*10)/2;
            for(size_t i=0;i<back.label.size();++i)
                glyph(x+10*i,back.y+3,back.label[i],i<2?gold:white);
        }
    }

    void menus(const Game& g)
    {
        using Screen=Game::Screen;
        if(g.title())
        {
            titlePainting();
            titleControls();
            return;
        }

        box(0,0,width,height,ink);
        rect(0,0,W,2,gold);
        if(g.screen==Screen::Scores)
        {
            center(9,"HIGH SCORES",gold,2);
            for(int j=0;j<8;++j)
            {
                int y=30+j*17;
                rect(46,y,228,15,j?0x252039:0x5b2b32);
                for(int k=0;k<21;++k)
                    screenChar(128+16*k+(k>=15?48:k>=5?18:0),2*y+7,
                               g.m[0xe000+(3+j*2)*40+10+k],j==0?gold:k<4?aqua:white);
            }
            center(175,"PRESS FIRE OR SPACE TO RETURN TO MENU",aqua);
        }
        else if(g.screen==Screen::Name)
        {
            center(5,"ENTER YOUR NAME",gold);
            for(int row:{3,6,8,10})
            for(int col=0;col<40;++col)
                screenChar(col*16,row*16,g.m[0xe000+row*40+col],row==3?aqua:white);
            fighter(2*sx(g,0)+24,2*sy(g,0)+20,0,0,Scout);
            int cx=2*sx(g,5)+24,cy=2*sy(g,5)+20;
            for(int side:{-1,1})
            {
                stroke(cx+side*13,cy,side*7,0,0xff5136,3);
                stroke(cx,cy+side*13,0,side*7,0xff5136,3);
            }
            if(g.m[0x45e]!=255)oval(2*sx(g,1)+24,2*sy(g,1)+20,3,4,gold);
            center(176,"ARROWS AIM   FIRE OR SPACE SELECT   ENTER SAVE",gold);
        }
        else
        {
            sunset();
            rect(25,60,270,62,ink);
            rect(25,60,270,2,gold);
            for(int row:{10,12})
            for(int col=0;col<40;++col)
                screenChar(col*16,row*16,g.m[0xe000+row*40+col],row==10?gold:white);
        }
    }

    // The insertion is on a presentation clock. The game and replay remain
    // parked on the first input until the aircraft has cleared the field.
    static constexpr int duration=126;
    int insertion=duration;
    bool arriving() const { return insertion<duration; }

    void positionAircraft(const Game& g)
    {
        int x=2*sx(g,0)+24, y=2*sy(g,0)+20;
        int approach=std::max(0,44-insertion), exit=std::max(0,insertion-82);
        washX=x+approach*approach/4-exit*exit/4;
        washY=y-44-(approach*approach+exit*exit)/16;
        wash=std::clamp(std::min(insertion,duration-insertion)*5,0,100);
    }

    void landing(const Game& g)
    {
        int t=insertion,x=washX,y=washY-65+int(2*std::sin(t*.19f));
        int px=2*sx(g,0)+24, py=2*sy(g,0)+20;
        // The cabin door is the anchor for the jumper. The mast is slightly
        // forward of it. Project the boom, skids and rotor below the dust.
        int hub=x-4;
        float rotation=t*.98f;
        int bladeX=int(157*std::cos(rotation)),bladeY=int(22*std::sin(rotation));
        stamp(art.huey,x-82,washY+1,294,36,false,83,0x251827);
        stroke(hub+14-bladeX,washY+18-bladeY,2*bladeX,2*bladeY,ink,3,44);
        for(int i=0;i<50;i++)
        {
            int age=(t+i*7)%29;
            float a=i*2.4f;
            int u=x+int((52+age*7)*std::cos(a)), v=washY+int((30+age*3)*std::sin(a));
            oval(u,v,6+age/2,2+age/4,0xffdfa1,(29-age)*wash/40);
            if(i%3==0)stroke(u,v,int(6*std::cos(a)),2,0x716336,2,(29-age)*wash/16);
        }
        foliage(g);
        rotorLeaves(t);
        stamp(art.huey,x-96,y-57,294,98);
        // The tail rotor spins in the vertical plane at the top of the fin.
        int tx=x+184,ty=y-44;
        for(int i=2;i>=0;--i)
        {
            float angle=t*1.73f-i*.39f;
            int dx=int(18*std::cos(angle)),dy=int(18*std::sin(angle));
            stroke(tx-dx,ty-dy,2*dx,2*dy,ink,3,i?70:255);
            if(!i)for(int s:{-1,1})stroke(tx+s*dx,ty+s*dy,-s*dx/4,-s*dy/4,white,2);
        }
        oval(tx,ty,3,3,0x9b9471);
        // Foreshortened blades turn in a plane above the cabin.
        for(int pass=3;pass>=0;--pass)
        {
            float a=rotation-pass*.21f;
            int u=int(157*std::cos(a)),v=int(16*std::sin(a));
            stroke(hub-u,y-53-v,2*u,2*v,ink,pass?3:4,pass?40:256);
            if(!pass)
            {
                stroke(hub-u,y-54-v,2*u,2*v,0x9b9e83,1);
                for(int s:{-1,1})stroke(hub+s*u,y-53+s*v,-s*u/10,-s*v/10,gold,3);
            }
        }
        oval(hub,y-53,7,4,0x30332b);
        box(hub-4,y-56,7,2,0xd5cf95);
        if(t%16<4)
        {
            halo(x+190,y-54,10,0xff3816,175);
            box(x+189,y-55,2,2,0xffedb5);
        }
        if(t<48)return;
        // Accelerate from the open door, then absorb the landing on bent legs.
        int fall=std::min(t-48,22);
        // Anchor the boots just inside the door sill, including hover bob.
        int height=(py+18-y-17)*(484-fall*fall)/484;
        int crouch=std::max(0,6-std::abs(t-73)*2);
        int h=48-crouch-std::max(0,9-fall);
        int cell=height?15:1;
        heroShadow(px,py+18,cell,false,height);
        stamp(Textures::crop(art.troops,cell*64,6,64,48),px-32,py+18-h-height,64,h);
        if(t>=70 && t<87)
            for(int side:{-1,1})
            {
                int k=t-70;
                oval(px+side*(6+2*k),py+16-k/2,6+k,3+k/3,0xffdfae,170-10*k);
            }
    }

    void draw(const Game& g,bool paused,PauseMenu menu={})
    {
        clearBatch();
        limit=field;
        wash=0;
        if(arriving())positionAircraft(g);
        if(!g.title() && !g.textMode())ground(g);
        if(g.screen==Game::Screen::Play || g.screen==Game::Screen::Finale)
        {
            if(arriving())landing(g);
            else actors(g);
            limit=height;
            panel(g);
        }
        else
        {
            limit=height;
            menus(g);
        }
        if(paused)
        {
            box(0,0,width,height,ink,132);
            box(pauseX-10,pauseY-4,pauseWidth+20,82,gold);
            box(pauseX-9,pauseY-3,pauseWidth+18,80,0x07121b);
            if(gpu && vectorTitle)textStrip(0,pauseY,width,quitH,pauseRow);
            else center((pauseY+4)/2,"PAUSED",white);
            int i=0;
            for(auto row:menu.rows)
            {
                bool active=row.item==menu.selected;
                int top=pauseY+(i+1)*pauseStep;
                box(pauseX,top,pauseWidth,quitH,active?gold:0x677682);
                box(pauseX+1,top+1,pauseWidth-2,quitH-2,
                    active?(menu.pressed==row.item?0x495663:0x314251):0x172531);
                if(gpu && vectorTitle)
                    textStrip(0,top+2,width,controlsH,pauseRow+quitH+(2*i+active)*controlsH);
                else center((top+4)/2,row.label,active?gold:white);
                ++i;
            }
        }
    }
};
