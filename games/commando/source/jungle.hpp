#pragma once
#include "scenery.hpp"

struct Jungle : Scenery
{
    using Scenery::Scenery;
    static constexpr int hideout=2432;
    int frame=0,scroll=0,area=0;
    int gateTick=0;
    int washX=0,washY=0,wash=0;
    struct Palm { int x,y,lean; unsigned seed; };
    std::vector<Palm> grove;

    void trunk(const Palm& p,bool silhouette=false)
    {
        int x=p.x,y=p.y;
        if(!silhouette)
        {
            oval(x+13,y+56,35,9,0x331633,96);
            for(int s:{-1,1})
            {
                stroke(x,y+47,s*10,8,ink,5);
                stroke(x,y+47,s*10,8,0x8c4533,3);
            }
        }
        for(int h=0;h<55;++h)
        {
            int t=55-h, cx=x+p.lean*t*t/3025, r=4+h/17;
            box(cx-r,y+h,r*2,1,ink);
            if(silhouette)continue;
            int k=(h+cx/5)%7;
            box(cx-r+1,y+h,r*2-2,1,k==0?0x49273a:0x743338);
            box(cx-r+1,y+h,r,1,k?0x805337:0x63302d);
            box(cx-r+1,y+h,2,1,k<2?0x8f4a32:0xc99558);
            if(k==3)box(cx-r+3,y+h,3,1,0xb87e43);
        }
    }

    static int canopyRadius(const Palm& p) { return p.x<72 || p.x>568?75:65; }

    void canopy(const Palm& p,int alpha,bool silhouette=false)
    {
        int sway=silhouette?0:int(2*std::sin(frame*.05f+(p.seed&31)));
        int half=silhouette?65:canopyRadius(p);
        stamp(art.plant(0),p.x+p.lean-half+sway,p.y-half*4/5,half*2,half*106/65,p.seed&1,
              alpha,silhouette?ink:0xffffff);
    }
    void palm(int x,int y,int dir,bool dark)
    {
        Palm p{x*2,y*2,dir*12,hash(x,y)};
        trunk(p,dark);
        canopy(p,256,dark);
    }

    static bool dyingEnemy(const Game& g,int s)
    {
        return s>=5 && (g.m[0x48d+s]==6 || g.m[0x48d+s]==0x1d);
    }

    void foliage(const Game& g)
    {
        for(auto p:grove)
        {
            int opacity=256;
            for(int s=0;s<16;++s)
            {
                int id=g.m[0x45d+s];
                if((id==255 && !dyingEnemy(g,s)) || id==0x90)continue;
                int dx=(g.m[0x41d+s]+(g.m[0x40d+s]?256:0)-12)*2-p.x-p.lean;
                int dy=(g.m[0x42d+s]-44)*2-p.y;
                int radius=canopyRadius(p);
                int distance=std::max(std::abs(dx)-radius*4/5,std::abs(dy)-radius*2/3);
                opacity=std::min(opacity,std::max(72,72+distance*7));
            }
            canopy(p,opacity);
        }
    }

    void foxhole(int x,int y)
    {
        // The pit belongs to the terrain, even when its gunner is gone.
        constexpr int r=28;
        unsigned n=hash(x,y+scroll*2);
        oval(x+3,y+1,34,14,0x331d20,114);
        oval(x,y,31,13,0x503225);
        oval(x,y-2,30,12,0xb47c40);
        oval(x,y-1,24,10,0x5d3525);
        oval(x,y+2,22,8,0x21161c);
        for(int i=-5;i<=5;++i)
        {
            unsigned k=hash(n,i+5);
            int u=x+i*5,v=y-12+i*i/4+int(k%3);
            box(u-2,v,5,3,0x865133);
            box(u-2,v,3+k%3,1,0xe5af66);
            box(u,v+3,2,1+k%4,0x392020);
        }
        y+=34;
        rock(x,y+4,r,29,n);
        fern(x-r+4,y+6,10,n);
        fern(x+r-3,y+8,8,n+9);
    }

    void brush(int x,int y,unsigned seed)
    {
        fern(x,y,8+seed%9,seed);
    }

    // Keep the original map coordinates. Use full-resolution textures for
    // every surface, including the openings and parapets of the final fort.
    Color wall(int x,int y) const
    {
        // Vary the joint positions on each side of the central opening.
        return art.texel(art.masonry,x+(x>=328?64:0),y);
    }

    static constexpr int finalFortHeight=208;
    Color fortress(int x,int y) const
    {
        int bottom=area==3?finalFortHeight:112;
        Color brick=wall(x,y);
        if(area==3)
        {
            // The final compound has an upper gallery, two firing ports
            // and a permanent tunnel. Recess each opening into the facade.
            int d=std::abs(x-328);
            if(y>=80 && y<96)
                return mix(art.texel(art.concrete,x,y),ink,y>=92?160:28);
            bool tunnel=d<80 && y>=96;
            bool gun=std::abs(d-216)<42 && y>=124 && y<161;
            bool gallery=d<171 && y<42;
            if(tunnel || gun || gallery)
            {
                int edge=tunnel?std::min(80-d,y-96):gun?
                    std::min({42-std::abs(d-216),y-124,160-y}):std::min(171-d,42-y);
                if(edge<5)return mix(art.texel(art.steel,x,y),ink,48);
                if(tunnel)
                {
                    if(d>56+(y-96)/5)return mix(brick,ink,172);
                    return mix(0x16141a,art.texel(art.sand,x,y),std::max(0,(y-143)*3));
                }
                if(gun && y>154)return art.texel(art.concrete,x,y);
                return mix(0x17151a,art.texel(art.door,x,y),45);
            }
            if((d>=80 && d<96 && y>=96) || (d>=171 && d<188 && y<80))
                return mix(art.texel(art.concrete,x,y),ink,d%16<3?140:26);
            if(y>=96 && y<103)brick=mix(brick,ink,100);
        }
        if(y>=bottom-8)return mix(art.texel(art.concrete,x,y),ink,32+(y-bottom+8)*22);
        return brick;
    }

    Color road(int x,int y) const
    {
        return mix(art.texel(art.asphalt,x,y),0x41404a,88);
    }

    // The two diagonal roads meet at the airfield. Edge tiles encode
    // either a 2:1 diagonal or a 1:1 cut across the junction.
    bool airfield(int x,int y,int tile,Color& c) const
    {
        int u=x%16,v=y%16,d=16;
        switch(tile)
        {
            case 0x0f:d=v*2-u;break;
            case 0x10:d=v*2-u-16;break;
            case 0x12:d=u-v*2;break;
            case 0x14:d=u+16-v*2;break;
            case 0x19:d=u+v-16;break;
            case 0x0a:d=15-u-v;break;
            case 0x21:case 0x22:case 0x24:case 0x68:case 0xbb:break;
            default:return false;
        }
        if(d<0)return false;
        c=road(x,y);
        if(d<4)c=mix(c,0x211c23,135);
        int k=(x-2*y+8192)%168;
        if(k<8 || (k>=37 && k<45))c=mix(c,ink,20);
        if(tile==0x21 || tile==0x22 || tile==0x24)
        {
            int t=v-(u+(tile==0x21?0:16))/2+(tile==0x24?16:0);
            if(t>=3 && t<10 && hash(x/2,y/2)%17)
                c=mix(c,0xffcb70,185+hash(x,y)%60);
        }
        return true;
    }

    // Two independent contours in world pixels. Rocks and wet sand share
    // these coordinates, while the water moves beneath them.
    static int shore(int x,bool south)
    {
        static const auto contours=[] {
            std::array<std::array<int,width>,2> banks;
            for(int side=0;side<2;++side)
            for(int i=0;i<width;++i)
            {
                int seed=side?391:137;
                float bend=Textures::noise(i,seed,48)*16 + Textures::noise(i,seed,12)*7
                          +Textures::noise(i,seed,3)*3;
                banks[side][i]=(side?1205:1080)+int(bend)-13;
            }
            return banks;
        }();
        return contours[south][x];
    }

    // A slowly drifting sky seen through the moving water. Compress the
    // reflection vertically and break up the cloud edges along ripple lines.
    static int reflectedCloud(int x,int y)
    {
        static const auto sky=[] {
            std::array<uint8_t,768*160> map{};
            for(int j=0;j<160;++j)
            for(int i=0;i<768;++i)
            {
                float n=Textures::noise(i,j*2,96)*.56f+Textures::noise(i,j*2,48)*.27f
                       +Textures::noise(i,j*2,24)*.12f+Textures::noise(i,j*2,12)*.05f;
                map[j*768+i]=uint8_t(std::clamp(int((n-.42f)*430),0,106));
            }
            return map;
        }();
        return sky[std::clamp(y,0,159)*768+x%768];
    }

    bool riverPixel(int x,int wy,Color& c) const
    {
        if(x>=112 && x<272)
        {
            int u=x-112;
            c=art.texel(art.wood,u,(wy-1040)*189/208);
            if(u<13 || u>=147)c=mix(c,ink,120);
            return true;
        }

        bool south=wy>=1143;
        int depth=(wy-shore(x,south))*(south?-1:1);
        if(depth < -18)return false;
        int grit=hash(x,wy)%63;
        if(depth<0)
        {
            Color sand=art.texel(art.sand,x,wy);
            Color earth=art.texel(art.soil,x,wy);
            c=mix(sand,earth,(depth+18)*10+grit-38);
            c=mix(c,0x33231f,140+depth*14+grit);
            return true;
        }

        // Crossfade the repeating water texture, then break the foam line
        // into short moving highlights over the shallows.
        int u=x+frame/3,v=wy-1040;
        int seam=std::min(190-u%190,u%190);
        Color a=art.texel(art.water,u,v);
        Color b=art.texel(art.water,u+95+frame/7,208-v);
        c=mix(a,b,std::max(32,256-6*seam));
        int rippleX=int(hash(0,wy/2)%17)-8+int((a>>8)&255)/12;
        rippleX+=int(hash(wy,x/48)%7)-3;
        int rippleY=int((b>>8)&255)/12-6;
        int cloud=reflectedCloud(x+768+frame/12+rippleX,1220-wy+rippleY);
        int reflection=std::min(28,depth);
        c=mix(c,0x699ec6,reflection);
        c=mix(c,0xffedcd,cloud*reflection/32);
        if(depth<18)
        {
            int glint=int(Textures::noise(u,south?68:22,6)*100);
            c=mix(c,0x71ac8a,133-depth*8+grit/2);
            if(depth<2)c=mix(c,0x202c25,110+grit);
            int ripple=depth-2-glint/28;
            if(ripple>=0 && ripple<2 && glint+grit>70)
                c=mix(c,0xe0efc9,glint+grit-ripple*54);
        }
        int distance=std::min(std::abs(x-112),std::abs(x-272));
        if(distance<18)c=mix(c,ink,132-distance*7);
        return true;
    }

    // The lookout starts its sweep when the crossing comes into view. The
    // river current carries it left, well clear of the swimmer and the deck.
    static constexpr int scopeY=1148;
    int scopeTick=0;

    void periscope()
    {
        int t=scopeTick;
        if(!t || t>=147)return;
        int x=542-t*3/4,y=scopeY-2*scroll;
        if(y<0 || y>=field+58)return;
        int lift=std::clamp(std::min(t-12,118-t),0,21);
        int head=y-lift+5+int(std::round(std::sin(t*.19f)));

        // Broken elliptical rings expand from the point the mast passed.
        for(int i=0;i<6;++i)
        {
            int age=t-4-i*21;
            if(age<0 || age>=38)continue;
            int radius=3+age/2;
            for(int j=0;j<52;++j)
            {
                if(hash(i,j)%5<2)continue;
                float angle=j*.12083f;
                int u=x+age/2+int(radius*std::cos(angle));
                int v=y+int(radius*.32f*std::sin(angle));
                box(u-1,v,3,1,0x07363e,(38-age)*5);
                box(u-1,v-1,2,1,0xc5fff2,(38-age)*6);
            }
        }
        if(lift)
        {
            oval(x+1,y,9,2,0x083038,162);
            for(int k=2;k<lift/2;k+=2)
            {
                int dx=int(hash(t/3,k)%3)-1;
                box(x-3+dx,y+k,6,1,0x101c27,125-k*8);
                box(x-2+dx,y+k,2,1,0xe2ae57,130-k*10);
            }
            // Clip the rising and diving pipe at the waterline.
            int saved=limit;
            limit=std::min(limit,y+1);
            constexpr Color pipe[]={ink,0x97aba3,0xe2e4bb,0x747f7c,0x394751,ink};
            for(int j=0;j<6;++j)box(x-3+j,head,1,lift,pipe[j]);
            for(int band:{6,12})
            {
                box(x-3,head+band,6,4,ink);
                box(x-2,head+band+1,4,2,0xa2581e);
                box(x-2,head+band+1,3,2,0xffb327);
                box(x-2,head+band+1,1,2,0xffec83);
            }
            // Turn from a side profile through a circular face-on lens.
            float yaw=std::clamp((t-40)/24.f,0.f,1.f);
            float turn=std::cos(yaw*3.141593f);
            int dx=int(8*turn),left=x+std::min(0,dx);
            oval(x,head,3,3,ink);
            oval(x,head,2,2,0x657377);
            for(int j=0;j<6;++j)box(left,head-3+j,std::abs(dx)+1,1,pipe[j]);
            int lens=x+dx,r=3+int(2*std::sin(yaw*3.141593f));
            oval(lens,head,r+1,6,ink);
            oval(lens,head-1,r,5,0xc4bc93);
            oval(lens,head,r,4,0x586365);
            oval(lens,head,r-1,4,ink);
            oval(lens,head,r-2,3,0x8c1f27);
            oval(lens,head+1,r-3,1,0xf34a1d);
            box(lens-1,head-2,1,1,0xfffaba);
            int glint=std::max(0,7-std::abs(t-70));
            if(glint)
            {
                glow(lens,head,0,0,10,0xff4010,glint*24);
                box(lens-glint,head,2*glint,1,white);
                box(lens,head-glint/2,1,glint,white);
            }
            limit=saved;
            for(int i=0;i<11;++i)
            {
                unsigned n=hash(i,t/4);
                box(x-6+int(n%18),y+int(n>>8&1),1+(n>>11&1),1,
                    i%3?0x8cdecf:0xf5ffe2,185);
            }
        }
        for(int i=0;i<16;++i)
        {
            int age=t-(i>7?106:1)-i%8*3;
            if(age<0 || age>=18)continue;
            unsigned n=hash(i,55);
            int u=x+int(n%16)-6+age/2,v=y+int(n>>8&7)-3;
            int r=1+int(n%2);
            oval(u,v,r,r,0x93f1dc,(18-age)*14);
            oval(u,v,r-1,r-1,0x094859,(18-age)*13);
            pixel(u-1,v-1,white,(18-age)*14);
        }
    }

    void surfaces(const Game& game)
    {
        int offset=game.m[0x405]*256;
        for(int y=0;y<field;++y)
        {
            int wy=scroll*2+y,row=wy/16;
            bool fort=wy<(area==3?finalFortHeight:112);
            bool river=area==1 && row>=65 && row<=77;
            bool runway=area==3 && row>=64 && row<=142;
            int t=wy-(area==0?89:101)*16;
            bool crossing=area!=3 && t>=0 && t<144;
            if(!fort && !river && !runway && !crossing)continue;
            for(int x=0;x<width;++x)
            {
                Color c;
                int opacity=255;
                if(fort)c=fortress(x,wy);
                else if(runway)
                {
                    int tile=game.m[offset+row*40+x/16];
                    // The parked aircraft occupies tiles in the asphalt itself.
                    if(row>=118 && row<=125 && x>=560)c=road(x,wy);
                    else if(!airfield(x,wy,tile,c))continue;
                }
                else if(river)
                {
                    if(!riverPixel(x,wy,c))continue;
                    if(x>=112 && x<272)opacity=Textures::deckOpacity(x,wy,std::min(wy-1040,1247-wy));
                }
                else if(t<80)
                {
                    // Both road decks span the tunnel. Sprite priority clips
                    // traffic underneath, including its shadow and particles.
                    cover[y*width+x]={deck,255};
                    c=road(x,wy);
                    if(t<6 || t>=74)c=art.texel(art.concrete,x,t);
                    else if(t<9 || t>=71)c=ink;
                    else if(t>=38 && t<43 && x%72<41 && hash(x,t)%18)
                        c=mix(c,0xffdb8b,208);
                }
                else
                {
                    int d=std::abs(x-(area==1?312:320)),h=t-80;
                    cover[y*width+x]={deck,255};
                    if(d>=42 || d>22+h)c=wall(x,h+80);
                    else if(d>=38 || d>18+h)c=ink;
                    else
                    {
                        cover[y*width+x]={deck,uint8_t(std::max(0,122-h*2))};
                        c=mix(art.texel(art.sand,x,wy),0x210f23,217-h*3);
                    }
                    if(h<5)c=mix(c,ink,105);
                }
                auto& dst=image[y*width+x];
                dst=gpu ? c|(Color(opacity)<<24) : opacity==255?c:mix(dst,c,opacity);
            }
        }
    }

    void gate()
    {
        int y=-2*scroll;
        if(y+120<=0)return;
        // The map clears all eleven columns together. Keep the stone jambs
        // fixed and slide both steel leaves into pockets behind them.
        box(236,y,184,114,0x211c23);
        for(int j=0;j<112;j++)
        {
            int w=46+j*3/8;
            box(328-w,y+j,2*w,1,mix(0x211d25,0x997047,j*2));
        }
        for(int side:{-1,1})
        {
            int shift=gateTick*(32-gateTick)*88/256;
            auto panel=[&](int u,int v,int w,int h,Color c) {
                u+=shift;
                w=std::min(w,88-u);
                if(w>0)box(328+(side<0?-u-w:u),y+v,w,h,c);
            };
            panel(0,0,88,111,ink);
            if(shift<88)
            {
                int span=88-shift;
                stamp(Textures::crop(art.door,0,0,span,112),
                      side<0?240:328+shift,y,span,111,side<0);
            }
            for(int v:{12,78})
            {
                panel(0,v,88,17,0x261f20);
                panel(0,v,88,2,0xbcaa71);
                for(int u=0;u<88;u+=16)
                for(int j=0;j<10;j++)panel(u+j/2,v+3+j,8,1,0xd18d35);
            }
            panel(1,0,6,109,0x938562);
            panel(3,0,4,109,0x483e35);
            for(int v=5;v<109;v+=16)panel(2,v,3,3,0xe1c48b);
            int x=side<0?224:416;
            box(x,y,16,115,0x372d29);
            stamp(Textures::crop(art.concrete,side<0?10:63,0,14,115),x+1,y,14,115);
            box(x+1,y,2,114,0xffde9e,100);
            box(x-2,y+7,20,10,ink);
            box(x+1,y+9,14,5,gateTick?0xffba39:0xd83d23);
        }
    }

    // Three ravines in the airfield map. Steel panels mark the crossings.
    void ravine(int row,int left,int depth)
    {
        int y=row*16-scroll*2, h=depth*16;
        if(y>limit+80 || y+h<-50)return;
        box(0,y,width,h,ink);
        for(int x=0;x<width;x+=26)
        {
            unsigned n=hash(x,row);
            int lip=y+43+int(n%23);
            rock(x,lip+22,18+n%6,65,n);
            rock(x+7,lip,22,57,n+1);
            for(int j=y;j<lip+35;++j)
                box(x-14,j,26,1,0x151022,(j-y)*2);
        }
        for(int x=0;x<width;x+=26)
        {
            unsigned n=hash(x,row);
            int lip=y+int(n%15);
            if(n%3)fern(x,lip+8,14+n%10,n);
            rock(x+7,y+h+1,19,21+n%18,n+9);
            if(n%4==0)fern(x+9,y+h+6,12+n%10,n+2);
        }
        // The crossing covers the rock edges and carries traffic on top.
        for(int j=std::max(0,y);j<std::min(field,y+h);j++)
            std::fill_n(cover.begin()+j*width+left,208,Cover{});
        box(left,y,208,h,ink);
        stamp(art.steel,left+8,y,192,h);
        for(int i:{left,left+198})
        for(int j=0;j<h;j++)
            box(i,y+j,10,1,(j%20<10)?0xffb52c:ink);
        stamp(art.driftTop,left,y-8,208,32);
        stamp(art.driftBottom,left,y+h-24,208,32);
    }

    // Area 1 tiles c8..cb form the emplacement. The operator can leave it.
    static constexpr int mortarX=35*16, mortarY=101*16;
    static bool atMortar(int x,int wy)
    {
        return x>=mortarX && x<mortarX+48 && wy>=mortarY-8 && wy<mortarY+32;
    }
    int mortarAge=32;
    void mortar(int x,int y)
    {
        if(y<-34 || y>field+80)return;
        int t=mortarAge;
        oval(x+14,y+27,29,6,0x211521,112);
        scenery=y+30;
        // Base plate, folding legs and elevation screw.
        oval(x+23,y+27,14,5,ink);
        oval(x+23,y+25,12,3,0x646249);
        box(x+15,y+24,15,2,0xa09b70);
        for(int d:{-1,1})
        {
            int dx=d*14;
            stroke(x+12,y+5,dx,22,ink,5);
            stroke(x+12,y+5,dx,22,0x797f64,2);
            stroke(x+12,y+5,dx/2,11,0xc0b984);
            box(x+8+dx,y+26,9,3,ink);
        }
        stroke(x+3,y+19,16,-2,ink,3);
        stroke(x+3,y+18,16,-2,0x938449);
        int kick=std::max(0,4-t);
        int u=x+6+kick/2,v=y-19+kick;
        for(int i=0;i<44-kick;++i)
        {
            int k=u+i*2/5;
            box(k-6,v+i,12,1,ink);
            box(k-4,v+i,8,1,0x333e42);
            box(k-3,v+i,4,1,0x738277);
            box(k-3,v+i,1,1,0xc8ccb0);
            if(i==8 || i==9)box(k-4,v+i,8,1,0xd78c29);
        }
        oval(u,v,8,5,ink);
        oval(u,v-1,7,3,0xa4a58c);
        oval(u,v-2,5,2,0x141421);
        box(x+5,y+4,18,8,ink);
        box(x+6,y+5,15,4,0x717651);
        oval(x+17,y+8,4,4,ink);
        oval(x+17,y+7,2,2,0xc49b55);
        scenery=0;
        if(t>=32)return;
        for(int j=0;j<7;++j)
        {
            int age=t-j;
            if(age<0)break;
            int size=9+age;
            int a=std::min(124,(32-t)*7);
            int px=u-age/2+int(hash(j,8)%15)-7;
            int py=v-5-age*(3+j%3)/3;
            stamp(art.soot,px-size/2,py-size/2,size,size,j&1,a);
            oval(px-2,py-size/5,size/3,size/4,0xf5dfbd,a/2);
        }
        if(t<6)
        {
            glow(u,v,-6,-12,42,0xff7d19,210-t*35);
            stroke(u,v,-9,-18,0xff7411,12-t*2);
            stroke(u,v,-5,-12,0xfff591,7-t);
            oval(u,v,8-t,6-t,0xfffee2);
        }
    }

    static constexpr int wreckY=1568;

    void burningWreck(int pad)
    {
        if(pad<-12 || pad>=field+288)return;
        // The pad and skid marks stay behind the shell. One snapped blade
        // lies in the dirt and the other hangs from the bent rotor mast.
        oval(63,pad-4,63,14,0x26181a,139);
        oval(57,pad-3,46,9,0x17121a,160);
        stroke(15,pad+6,32,-4,ink,4);
        stroke(15,pad+5,32,-4,0x6a4834,2);
        for(int i=0;i<32;++i)
        {
            unsigned n=hash(i,29);
            int x=5+n%121,y=pad+int(n>>8&15)-7;
            box(x,y,2+(n>>16&3),2,0x2e1b19,189);
            box(x,y,2,1,0xae6a39,155);
        }
        prop(art.wreck,69,pad,119,73);
        scenery=pad;
        stroke(57,pad-70,-35,7,ink,4);
        stroke(57,pad-71,-35,7,0x955032,2);
        stroke(22,pad-64,-16,11,ink,3);
        stroke(22,pad-65,-16,11,0xac6839);
        stroke(56,pad-70,16,-7,ink,3);
        stroke(123,pad-59,5,9,ink,3);
        scenery=0;

        // A continuous column drifts downwind, spreading and thinning as it
        // rises. Derive ages from the clock so it is already burning on arrival.
        for(int i=17;i>=0;--i)
        {
            int age=frame%6+i*6;
            unsigned n=hash(frame/6+18-i,85);
            float curl=std::sin(age*.081f+(n%13)*.47f);
            int x=77+age*age/146+int(curl*(5+age*.10f));
            int y=pad-76-age*3/2;
            int size=27+age/2+int(n>>8&15);
            int alpha=std::min({233,age*28,(108-age)*6});
            stamp(art.soot,x-size/2,y-size/2,size,size,n&1,alpha);
        }
        auto fire=[&](int x,int y,int w,int h,int phase) {
            auto tile=art.flame;
            int t=(frame+phase)%Textures::flameFrames;
            tile.start+=t*tile.width*tile.height;
            glow(x,y-5,0,-h/3,w+12,0xff6010,110+int(35*std::sin(t*.392699f)));
            stamp(tile,x-w/2,y-h,w,h,phase&1);
        };
        int surge=int(7*std::sin(frame*.26f)+5*std::sin(frame*.105f));
        fire(81,pad-50,31,53-surge/2,17);
        fire(70,pad-52,41,67+surge,0);
        fire(54,pad-21,22,32,31);
        for(int i=0;i<18;++i)
        {
            int t=(frame+i*11)%49;
            unsigned n=hash(i,(frame+i*11)/49);
            int x=58+int(n%28)+t*t/85+int(5*std::sin(t*.23f+i));
            int y=pad-55-t*(2+int(n>>8&1));
            box(x,y,1+(n&1),2+(n>>9&1),t<20?0xffef79:0xff7816,std::min(255,(49-t)*16));
        }
    }

    // Dark Ninja is scenery. The stage clock keeps him moving even when
    // the player stops scrolling, without taking an enemy slot or RNG draw.
    void darkNinja()
    {
        constexpr int x=44;
        int y=2214-2*scroll;
        if(y<-12 || y>=field+78)return;
        fern(x-19,y-5,36,22,1);
        fern(x+11,y-5,27,17,3);

        // Keep the 93-frame peek, with five times the old 27-frame hiding time.
        constexpr int cycle=93+5*27;
        int phase=frame%cycle;
        int rise=std::clamp(47-std::abs(phase-cycle/2),0,12);
        int head=y-20-3*rise;
        int guardX=x+15,guardY=y-14-2*rise;
        if(rise)
        {
            // Knotted headband, hood and narrow eye slit.
            int flutter=int(2*std::sin(frame*.19f));
            stroke(x-7,head+6,-13,-4+flutter,0x510f26,4);
            stroke(x-7,head+5,-13,-4+flutter,0xd03135,2);
            stroke(x-8,head+7,-10,5-flutter,0x8e1c2a,3);
            static constexpr std::string_view hood[]={
                "...####...","..#hssb#..",".#ssbbb##.",".#bbbbb##.",
                "#rrrrrrrr#","#bb######.",".##ae#ey##",".#bsbbbbb#",
                "..#bbbb##.","..##bb##.."
            };
            for(int j=0;j<10 && head+2*j<y-20;++j)
            for(int i=0;i<10;++i)
            {
                char c=hood[j][i];
                if(c=='.')continue;
                Color tint=c=='h'?0x777e95:c=='s'?0x424967:c=='b'?0x191c32:
                           c=='r'?0xc32838:c=='a'?0xab6340:c=='e'?0xffdf83:
                           c=='y'?0xffaf42:0x090914;
                box(x-10+i*2,head+j*2,2,2,tint);
            }
            if(head+19<y-20)
            {
                int h=y-20-(head+19);
                box(x-11,head+19,22,h,0x0b0b17);
                box(x-8,head+19,13,h,0x23273d);
                stroke(x-6,head+19,7,std::min(h,10),0x565971,2);
                stroke(x+7,head+19,-10,std::min(h,14),0x101327,3);
                oval(x-10,head+23,6,5,0x111225);
                stroke(x-13,head+21,6,-1,0x505675,2);
                stroke(x-11,head+25,20,3,0x0a0a15,8);
                stroke(x-11,head+24,18,3,0x343a57,4);
            }
        }

        // Curved steel edge stays above the leaves even at full crouch.
        for(int i=0;i<40;++i)
        {
            int u=guardX+(i*130+i*i)/300,v=guardY-i;
            box(u-2,v,5,1,0x121624);
            box(u-1,v,2,1,0x8298ae);
            pixel(u+1,v,0xe2faff);
        }
        stroke(guardX+21,guardY-39,3,-3,0xe2faff);
        if(rise>=5)
        {
            stroke(guardX,guardY,-7,14,0x0b0c1a,5);
            stroke(guardX-5,guardY-2,10,4,0x33211b,4);
            stroke(guardX-5,guardY-3,10,4,0xf3bd59,2);
            oval(guardX-3,guardY+6,5,4,0x181a2c);
            box(guardX-5,guardY+3,5,2,0x59607c);
        }
        fern(x-7,y+3,24,31,3);
        fern(x+17,y+2,20,28,1);
    }

    void ground(const Game& game)
    {
        const auto& m=game.m;
        int offset=m[0x405]*256;
        area=m[0x4f3]&3;
        scroll=m[0x403]*8+m[0x402];
        grove.clear();
        shrubs.clear();
        std::fill(cover.begin(),cover.end(),Cover{});
        bool jungle=area!=1;
        const auto sand=art.sand;
        for(int y=-(scroll*2%sand.height);y<field;y+=sand.height)
        for(int x=0;x<width;x+=sand.width)
            stamp(sand,x,y,sand.width,sand.height);
        if(gpu)
        {
            std::fill_n(image.begin(),width*field,0);
            queue(0,0,width,field,{-2,width,field,width},0xffffff,256);
        }

        surfaces(game);
        // The playable maps end at row 195. The following bytes belong to
        // other data and must never spawn scenery at the mission entrance.
        for(int row=std::max(0,scroll/8-7);row<=std::min(195,(scroll+F+60)/8);++row)
        for(int col=0;col<40;++col)
        {
            int tile=m[uint16_t(offset+row*40+col)];
            int x=col*16,y=row*16-scroll*2;
            unsigned n=hash(col,row);
            if(jungle && (tile==0x07 || tile==0xaa))
            {
                // f172f probes eight pixels left and ten below the drawn feet.
                // The two root cells sit four rows below the canopy marker.
                int base=offset+(row+4)*40+col;
                auto blocked=[&](int i){return (m[game.word(0x2a)+m[i]]&1)!=0;};
                int root=x+8+8*(int(blocked(base))-int(blocked(base-1)));
                grove.push_back({root,y+7,tile==0xaa?-12:12,n});
            }
            if(area==0 && tile==0xc8)mortar(x,y);
            if(area==0 && tile==0x4b && row>10)foxhole(x+24,y);
            // The left edge can cut through a sandbag run before its start cap.
            if(jungle && row>10 && (tile==0x56 || (col==0 && tile>=0x57 && tile<=0x5a)))
            {
                int end=col+1;
                while(end<40 && m[offset+row*40+end]!=0x5b)++end;
                int w=16*(std::min(end,39)-col+1);
                prop(art.bags,x+w/2,y+48,w+4,52);
            }

            if(area==1 && row>110 && tile==8)
            {
                int end=col+1;
                while(end<40 && m[offset+row*40+end]!=15)++end;
                int w=16*(std::min(end,39)-col+1);
                oval(x+w/2,y+6,w/2+4,12,0x261e1d);
                stamp(art.soil,x,y-16,w,22);
                box(x+4,y+2,w-8,11,0x1d1415,225);
                stamp(Textures::crop(art.soil,0,0,190,28),x+3,y+13,w-6,7);
            }
            if(tile!=0x30 || (area!=3 && row<=8 && col>=13 && col<=27))continue;
            x+=n%13;y+=n%15;
            if(n%57==0 && !(area==0 && atMortar(x,y+2*scroll)))brush(x,y,n);
        }
        if(area==3)
        {
            prop(art.tower,586,1184-scroll*2,106,168);
            prop(art.barricade,39,2120-scroll*2,78,63);
            prop(art.barricade,601,2345-scroll*2,78,63,true);
            int runwayY=1888-scroll*2;
            stamp(art.plane,528,runwayY+7,119,120,false,130,0x19141a);
            scenery=runwayY+128;
            stamp(art.plane,523,runwayY,119,120);
            scenery=0;
            ravine(152,16,9);
            ravine(169,240,10);
            ravine(186,336,10);
        }
        if(area==0)
        {
            fern(13,2646-scroll*2,35,17);
            int bush=hideout-2*scroll;
            if(bush>=-24 && bush<field+88)
            {
                fern(616,bush-8,43,12);
                fern(609,bush+16,29,15);
            }
            // Rows 124–129 widen from twelve to fifteen cells below the crest.
            prop(art.mound,304,2066-scroll*2,240,100);
            bluff(182,2076-scroll*2,8,7);
            prop(art.mound,54,2196-scroll*2,214,119,true);
            bluff(-12,2210-scroll*2,6,23);
            bluff(505,2600-scroll*2,6,80);
            bluff(549,2926-scroll*2,4,48);
        }
        if(area==1)
        {
            periscope();
            // The footbridges here are crossed on top. Only the raised rails
            // can occlude a runner near the edge.
            for(int x:{118,265})
            for(int j=0;j<4;j++)
            {
                int y=1040+j*52-scroll*2;
                scenery=y+15;
                box(x-4,y-15,9,23,0x271817);
                box(x-2,y-14,4,20,0xa45b2d);
                box(x-3,y-15,7,3,0xffcb76);
                box(x-4,y-9,9,4,0xd19349);
                scenery=0;
            }
            // Rock formations occupy five map columns on either side of the exit.
            int top=2*scroll;
            prop(art.crag,37,206-top,91,101);
            prop(art.boulders,37,269-top,89,80);
            prop(art.cliff,35,345-top,97,92);
            prop(art.rubble,31,390-top,86,48);
            prop(art.boulders,601,202-top,92,82,true);
            prop(art.cliff,601,281-top,94,91,true);
            prop(art.crag,604,363-top,91,101,true);
            prop(art.boulders,604,435-top,96,85,true);
            prop(art.hangar,62,1470-top,134,94);
            burningWreck(wreckY-top);
            if(top<1250 && top+field>1020)
            for(bool south:{false,true})
            for(int x=6;x<width;)
            {
                unsigned n=hash(x,south?79:78);
                int y=shore(x,south)-top;
                int radius=7+int(n%13);
                if(x+radius*5/4<112 || x-radius*5/4>=272)
                {
                    if(n%4)rock(x,y+(south?12:2),radius,9+n%12,n);
                    if(n%3)fern(x+4,y+(south?24:-3),10+n%11,n+13);
                    if(n%5)rock(x-5,y+(south?6:4),4+n%4,5+n%5,n+7);
                }
                x+=16+int((n>>8)%21);
            }
            bunker(49,493-scroll*2);
            bunker(591,702-scroll*2);
            bunker(49,1034-scroll*2);
        }
        int base=(area==3?finalFortHeight:112)-2*scroll;
        if(base>=-16)
        {
            // Keep ruin pillars beside the gate and clear of firing ports.
            if(area==3)
            {
                prop(art.ruins,196,base+6,91,59,true);
                prop(art.barricade,594,base+6,76,61);
            }
            else
            {
                int x=area==1?498:143;
                prop(art.ruins,x,base+6,121,79,area==1);
                prop(art.rubble,width-x,base+5,84,38);
            }
            if(area!=3)gate();
        }
        banks(area,scroll*2);
        // Campaign map indices are 0, 1, 3.
        if(area==3)darkNinja();
        for(auto& p:grove)
        {
            if(wash)
            {
                int dx=p.x+p.lean-washX,dy=p.y-washY;
                float strength=wash*.01f*std::max(0.f,1.f-std::hypot(float(dx),float(dy))/310);
                p.lean+=int(strength*((dx<0?-14:14)+10*std::sin(frame*.74f+(p.seed&31))));
                p.y+=int(strength*5*std::cos(frame*.53f+(p.seed&31)));
            }
            shrubs.push_back({p.x+p.lean,p.y,canopyRadius(p)-21});
            fern(p.x-8,p.y+56,18,p.seed);
            fern(p.x+12,p.y+60,14,p.seed+77);
            for(int j=-18;j<19;++j)
            for(int i=-49;i<=49;++i)
                if(i*i+7*j*j<2250 && hash(i/4,j/3)%5)
                    pixel(p.x+29+i,p.y+45+j,0x331133,55);
            scenery=p.y+56;
            trunk(p);
            scenery=0;
        }
    }
};
