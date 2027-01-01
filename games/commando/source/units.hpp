#pragma once
#include "cast.hpp"

struct Units : Cast
{
    using Cast::Cast;
    // Match the eight animation banks used by the movement code.
    static int facing(int id)
    {
        constexpr int animation[8][4]={
            {0x98,0x99,0x9a,0x99},{0xa6,0xa7,0xa8,0xe1},
            {0xd9,0xda,0xdb,0xdc},{0x9e,0x9f,0xdf,0xa0},
            {0x9b,0x9c,0x9d,0x9c},{0xa1,0xa2,0xe0,0xa3},
            {0xd5,0xd6,0xd7,0xd8},{0xa9,0xaa,0xab,0xe2}
        };
        for(int i=0;i<8;++i)
            for(int n:animation[i])if(id==n)return i;
        return -1;
    }

    void bike(int x,int y,int d)
    {
        oval(x,y+15,43,5,0x281531,113);
        stamp(Textures::crop(art.vehicles,8,24,112,88),x-44,y-48+frame/3%2,88,68,d<0);
        halo(x+31*d,y-20,10,0xffbb47,68);
        for(int i=0;i<6;++i)
        {
            int t=(frame*2+i*7)%41;
            oval(x-d*(35+t),y+11-t/5,2+t/7,1+t/9,0xfbc88a,100-t*2);
        }
    }

    void truck(int x,int y)
    {
        oval(x,y+15,47,5,0x211326,132);
        stamp(Textures::crop(art.vehicles,3,158,123,76),x-49,y-40+frame/4%2,98,61);
        for(int i=0;i<5;++i)
        {
            int t=(frame*2+i*8)%40;
            oval(x+43+t,y+13-t/6,4+t/5,3+t/8,0xbba690,65-t);
        }
    }

    void jeep(int x,int y)
    {
        oval(x+2,y+15,25,9,ink,96);
        stamp(Textures::crop(art.vehicles,157,7,70,116),x-22,y-33+frame/4%2,44,58);
        for(int side:{-1,1})
        {
            halo(x+side*12,y-29,9,0xffcc66,60);
            int t=frame%14;
            oval(x+side*14,y+23+t,3+t/3,3+t/4,0xecc88a,85-6*t);
        }
    }

    // The tape uses distinct sprite pairs for right and left (f2924).
    static int generalStride(int id)
    {
        if(id==0xb9 || id==0xba)return id-0xb9;
        if(id==0xef || id==0xf0)return id-0xef;
        return -1;
    }

    void general(int x,int y,int stride,bool left)
    {
        oval(x+2,y+18,18,4,0x231e21,100);
        stamp(Textures::crop(art.general,stride*64,0,64,64),x-32,y-36,64,64,left);
    }

    void crate(int x,int y)
    {
        oval(x+3,y+13,22,6,ink,96);
        stamp(art.crate,x-20,y-21,40,38);
        box(x-6,y-3,13,13,ink);
        box(x-3,y+1,7,7,0xcced5c);
        box(x-1,y-1,4,2,white);
        box(x+3,y-1,2,4,white);
        box(x-3,y+3,7,1,0x6f9748);
        pixel(x,y+1,white);
        halo(x,y-10,15,gold,32+int(21*std::sin(frame*.14)));
    }

    bool inFortressWindow(int y) const
    {
        return area==3 && y+2*scroll<finalFortHeight;
    }

    void gunnerSprite(int x,int y,int sink=0)
    {
        // Crop at the fixed trench lip or fortress sill as the gunner sinks.
        int height=22-sink;
        if(height>0)
            stamp(Textures::crop(art.troops,13*64+18,64+8,28,height),x-14,y-19+sink,28,height);
    }

    void windowGunner(int x,int y,int sink=0)
    {
        int sill=(y+2*scroll<96?37:155)-2*scroll;
        gunnerSprite(x,sill-3,sink);
        if(!sink)
        {
            stroke(x+4,sill-2,0,9,ink,6);
            stroke(x+3,sill-2,0,8,0x9ca6a0,2);
            box(x,sill+6,8,4,ink);
        }
    }

    void gunner(int x,int y,bool buried)
    {
        if(inFortressWindow(y))return windowGunner(x,y);
        int h=y+(buried?2:0);
        oval(x,h+7,17,4,0x301b28,120);
        if(!buried)
        {
            oval(x,h+1,14,9,ink);
            oval(x,h+1,12,7,0x625e43);
            box(x-10,h-4,20,4,0xb48644);
        }
        gunnerSprite(x,h);
        if(!buried)
        {
            stroke(x+4,h+1,0,13,ink,6);
            stroke(x+3,h+1,0,11,0x9ca6a0,2);
            box(x,h+12,8,4,ink);
        }
        else box(x-12,h+3,25,3,0x442236);
    }
    void launcher(int x,int y,int id,Role role)
    {
        int d=id==0xe6?1:-1;
        fighter(x,y,id==0xe8?4:d>0?3:5,(id&1)?1:-1,role);
        // Rest the launcher on the shoulder, below the glasses.
        stroke(x-d*13,y-5,d*27,6,ink,10);
        stroke(x-d*13,y-5,d*27,6,0x69714d,6);
        stroke(x-d*13,y-7,d*27,6,0xaeba69,2);
        box(x+d*16-4,y-4,9,10,ink);
        box(x+d*16-3,y-3,7,2,gold);
        box(x+d*16-2,y,5,4,0x4c3538);
    }
};
