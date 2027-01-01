#pragma once
#include "raster.hpp"

// World-anchored details. Keep shading in clusters of a few pixels, with
// the strongest contrast around silhouettes and the light coming from above.
struct Scenery : Raster
{
    using Raster::Raster;
    void rock(int x,int y,int w,int h,unsigned seed)
    {
        oval(x+w/4,y,w+4,h/4,0x23182c,108);
        scenery=y;
        stamp(seed%3?art.plant(2):art.boulders,x-w*5/4,y-h*6/5,5*w/2,h*7/5,seed&1);
        scenery=0;
    }

    struct Shrub { int x,y,r; };
    std::vector<Shrub> shrubs;
    void fern(int x,int y,int size,unsigned seed,int plant=-1)
    {
        shrubs.push_back({x,y-size/2,size});
        oval(x+3,y,size,4,0x1b201c,105);
        scenery=y;
        stamp(art.plant(plant<0?(seed%5?1:3):plant),x-size,y-size*3/2,2*size,size*7/4,seed&1);
        scenery=0;
    }

    void prop(Textures::Tile tile,int x,int y,int w,int h,bool flip=false)
    {
        if(y<-16 || y-h>=limit)return;
        oval(x+w/12,y-1,w/2,std::max(3,h/10),0x241d21,105);
        scenery=y;
        stamp(tile,x-w/2,y-h,w,h,flip);
        scenery=0;
    }

    void drum(int x,int y) { prop(art.barrel,x,y,27,39); }
    void supply(int x,int y) { prop(art.crate,x,y,45,45); }

    void bluff(int left,int bottom,int count,unsigned seed)
    {
        if(bottom<-20 || bottom>field+135)return;
        // The rock plates already contain foliage. Keep their faces exposed.
        for(int i=0;i<count;i+=2)
        {
            unsigned n=hash(seed,i);
            int x=left+28+i*28;
            int y=bottom+int(n%9)-((!i || i==count-2)?7:0);
            prop(i%4?art.crag:art.cliff,x,y,76,71+n%18,n&1);
        }
        prop(art.rubble,left+count*14,bottom+4,54,24,seed&1);
    }

    void bunker(int x,int y)
    {
        if(y<-20 || y>field+156)return;
        prop(art.pillbox,x,y,103,91,x>320);
        fern(x+(x>320?34:-34),y+3,17,88);
    }

    void banks(int area,int top)
    {
        // Stagger the two verges. Give each patch one main silhouette with
        // open ground between patches, keeping side entrances readable.
        for(int side:{0,1})
        for(int j=std::max(0,(top-112)/96);j*96<top+field+100;++j)
        {
            unsigned n=hash(j+1,side+area*7);
            int wy=j*96+side*44+int(n%29);
            if(wy<200)continue;
            if(area==0)
            {
                if((wy>=1408 && wy<=1660) ||
                   (side && ((wy>=2320 && wy<=2700) || wy>=2820)) ||
                   (!side && ((wy>=2090 && wy<=2290) || (wy>=2600 && wy<=2740))))continue;
            }
            if(area==1)
            {
                if(wy<545 || (side && wy<775) || (!side && wy>=885 && wy<=1110) ||
                   (wy>=1050 && wy<=1280) || (!side && wy>=1350 && wy<=1616) ||
                   (wy>=1616 && wy<=1830))continue;
            }
            if(area==3 && (wy<310 || wy>=975 || (!side && wy>=675)))continue;

            auto at=[&](int u){return side?639-u:u;};
            int y=wy-top;
            int leaf=4+int((n>>16)%4);
            if((n>>7)&1)fern(at(4),y-49,19+n%8,n,leaf^1);
            switch((n>>9)%8)
            {
                case 0: case 1:
                    fern(at(12),y-13,38,n+19,leaf);
                    if(n&1)supply(at(23),y);
                    else drum(at(23),y);
                    fern(at(37),y+3,11,n+7);
                    break;
                case 2: case 3:
                    fern(at(11),y-12,32+n%9,n+19,leaf);
                    rock(at(10),y,21+n%7,26+n%9,n);
                    break;
                default:
                    fern(at(13),y,43+n%11,n+13,(n&2)?leaf:-1);
                    fern(at(24),y+21,18+n%6,n+14,(n&2)?-1:leaf);
                    break;
            }
        }
    }
};
