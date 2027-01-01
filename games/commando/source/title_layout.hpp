#pragma once
#include "remix.hpp"
#include "../../../engine/text.hpp"

namespace display
{
    // The prompt, button rows and volume digits share one transparent texture.
    inline engine::TextSource titleSource()
    {
        return {2*Remix::width,2*(Remix::pauseRow+Remix::quitH+4*Remix::controlsH),assets(),"fonts/Roboto-BlackItalic.ttf"};
    }

    inline constexpr auto drawTitleLabels=[](auto& text)
    {
        using Color=mango::math::float32x4;
        const Color white{1,.96f,.86f,1},gold{1,.72f,.24f,1};
        text.size(40);
        constexpr std::string_view prompt="PRESS SPACE OR FIRE TO START";
        float x=(1280-text.width(prompt))*.5f;
        text.draw(x+3,57,prompt,Color{0,0,0,.92f});
        x=text.draw(x,54,"PRESS ",white);
        x=text.draw(x,54,"SPACE",gold);
        x=text.draw(x,54," OR ",white);
        x=text.draw(x,54,"FIRE",gold);
        text.draw(x,54," TO START",white);

        constexpr int buttonSize=21;
        text.size(buttonSize);
        auto label=[&](float left,int row,std::string_view word,int hot=0,int baselineOffset=22)
        {
            float baseline=2*row+baselineOffset;
            text.draw(left+2,baseline+2,word,Color{0,0,0,.95f});
            if(hot)left=text.draw(left,baseline,word.substr(0,hot),gold);
            if(hot<int(word.size()))text.draw(left,baseline,word.substr(hot),white);
        };
        auto button=[&](auto b,int row)
        {
            label(2*b.x+b.w-text.width(b.label)*.5f,row,b.label,b.choice==Remix::Choice::Help?2:1,b.h==Remix::controlsH?22:30);
        };
        for(auto b:Remix::titleButtons)button(b,Remix::labelsRow);
        label(Remix::slider.x+Remix::trackLeft-text.width(Remix::slider.label)*.5f,
              Remix::labelsRow,Remix::slider.label);

        // Each digit has its own source row so dragging needs no text re-render.
        for(int i=0;i<10;++i)
            label(3,Remix::digitsRow+i*Remix::controlsH,std::string_view("0123456789").substr(i,1),1);

        text.size(28);
        label(Remix::width-text.width("PAUSED")*.5f,Remix::pauseRow,"PAUSED",0,30);
        text.size(buttonSize);
        int row=Remix::pauseRow+Remix::quitH;
        for(auto item:PauseMenu::rows)
        {
            float left=Remix::width-text.width(item.label)*.5f;
            label(left,row,item.label);
            label(left,row+Remix::controlsH,item.label,int(item.label.size()));
            row+=2*Remix::controlsH;
        }

        text.size(28);
        constexpr std::string_view question="QUIT COMMANDO";
        label(Remix::width-text.width(question)*.5f,Remix::quitRow,question,0,30);
        for(auto b:Remix::quitButtons)button(b,Remix::quitRow+Remix::quitH);

        button(Remix::helpButtons[0],Remix::helpRow+Remix::helpButtons[0].y);
        Remix::helpLabels([&](int left,int top,std::string_view word,Remix::Color tint,int scale) {
            text.size(scale==2?44:28);
            float baseline=2*(Remix::helpRow+top)+(scale==2?42:24);
            Color color{float((tint>>16)&255)/255,float((tint>>8)&255)/255,float(tint&255)/255,1};
            text.draw(2*left+2,baseline+2,word,Color{0,0,0,.95f});
            text.draw(2*left,baseline,word,tint==Remix::white?white:color);
        });
    };
}
