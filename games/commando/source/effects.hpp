#pragma once
#include <mango/audio/audio.hpp>
#include <array>
#include <cmath>
#include <optional>
#include "assets.hpp"
#include <cstdio>

// Short, non-musical layers underneath the tape effects in Remix.
struct Effects
{
    enum Type { Rifle, Blast, Impact };
    static mango::audio::Sample make(Type type)
    {
        constexpr int rate=mango::audio::sampleRate;
        float length=type==Impact?0.085f:type==Rifle?0.12f:0.62f;
        std::vector<mango::audio::Frame> pcm(size_t(length*rate));
        unsigned seed=35;
        float low=0,phase=0;
        for(size_t i=0;i<pcm.size();++i)
        {
            float t=float(i)/pcm.size(),env=(1-t)*(1-t);
            seed=1664525u*seed+1013904223u;
            float noise=float(seed>>16)/32768.f-1;
            float cutoff=type==Rifle?0.24f:type==Blast?0.07f:0.04f;
            low+=(noise-low)*cutoff;
            float hz=type==Rifle?65+210*env:38+56*env;
            phase+=6.2831853f*hz/rate;
            float body=std::sin(phase);
            float v=type==Rifle ? 0.12f*body+low*0.42f+noise*0.075f :
                    type==Blast ? 0.24f*body+low*0.9f+noise*.16f*std::exp(-t*32) :
                    .055f*noise+.14f*low;
            v*=env*std::min(1.f,float(i)/24);
            pcm[i]={v,v};
        }
        return mango::audio::Sample(std::move(pcm));
    }
    static mango::audio::Sample rotorWash()
    {
        constexpr int rate=mango::audio::sampleRate;
        std::vector<mango::audio::Frame> pcm(rate*126/50);
        unsigned seed=35;
        float air=0;
        for(size_t i=0;i<pcm.size();++i)
        {
            float t=float(i)/rate;
            seed=1664525u*seed+1013904223u;
            air+=.066f*(float(seed>>16)/32768.f-1-air);
            float pulse=.5f+.5f*std::sin(6.283185f*15.6f*t);
            float gain=std::clamp(std::min(t,2.52f-t)*1.5f,0.f,1.f);
            float v=gain*(.12f+.55f*pulse*pulse)*(air+.15f*std::sin(6.283185f*62.4f*t));
            float pan=std::clamp(1.26f-t,-.65f,.65f);
            pcm[i]={v*(1-pan),v*(1+pan)};
        }
        return mango::audio::Sample(std::move(pcm));
    }
    using Clip=std::optional<mango::audio::Sample>;
    using Sample=mango::audio::Sample;
    Sample impact=make(Impact), rifle=make(Rifle), blast=make(Blast);
    Sample rotor=rotorWash();
    Sample reload{assets(),"sfx/reload.wav"};
    Clip automatic, enemy, rocket;
    std::array<Clip,13> cues{};

    // Load the Remix masters first. The trial bank overrides selected cues.
    int loadBank(bool trial)
    {
        int count=0;
        auto load=[&](auto& target,const char* name) {
            auto path=std::string(trial?"sfx/trial/":"sfx/")+name+".wav";
            if(!assets().isFile(path))return;
            try
            {
                Sample clip(assets(),path);
                if(clip.frames().empty())return;
                target=std::move(clip);
                ++count;
            }
            catch(const std::exception& e){ std::fprintf(stderr,"%s: %s\n",path.c_str(),e.what()); }
        };
        if(!trial)
        {
            load(impact,"impact");
            load(rifle,"rifle");
            load(automatic,"auto");
            load(blast,"blast");
            load(cues[5],"armor");
            load(cues[9],"finale");
        }
        load(rotor,"rotor");
        load(enemy,"enemy");
        load(rocket,"rocket");
        load(cues[0],"pickup");
        load(cues[1],"throw");
        load(cues[2],"direct-hit");
        load(cues[4],"death");
        load(cues[11],"select");
        load(cues[12],"extra-life");
        return count;
    }

    // Give the transient headroom and bring up the body of quiet blasts.
    // Always apply this once, after the bank has selected its final sample.
    void prepareBlast()
    {
        auto src=blast.frames();
        std::vector<mango::audio::Frame> pcm(src.begin(),src.end());
        for(auto& f:pcm)
        {
            f.left=.82f*std::tanh(3.f*f.left);
            f.right=.82f*std::tanh(3.f*f.right);
        }
        blast=Sample(std::move(pcm));
    }

    Effects() { loadBank(false); }
};

// Each tap owns its echo. Holding the trigger crossfades into one loop.
struct RifleBursts
{
    std::vector<mango::audio::Voice> playing;

    float gain=1;
    void duck(bool speaking)
    {
        float target=speaking?.17f:1.f;
        if(gain==target)return;
        gain=target;
        float fade=speaking?.035f:.18f;
        for(auto& voice:playing)voice.setVolume(gain,fade);
        loop.setVolume(gain,fade);
    }

    void fire(mango::audio::Mixer& mixer,const mango::audio::Sample& sample)
    {
        std::erase_if(playing,[](const auto& voice){return !voice.active();});
        auto voice=mixer.play(sample,{.volume=gain});
        if(voice.active())playing.push_back(voice);
    }

    mango::audio::Voice loop;
    mango::audio::Voice reload;
    void tick(mango::audio::Mixer& mixer,const Effects& bank,bool burst,bool automatic,bool loading)
    {
        if(loading)
        {
            stop(.03f);
            reload=mixer.play(bank.reload);
            return;
        }
        if(!automatic && loop.active())
        {
            loop.stop(.035f);
            loop={};
        }
        if(burst)fire(mixer,bank.rifle);
        if(automatic && bank.automatic && !loop.active())
        {
            stop(.02f);
            loop=mixer.play(*bank.automatic,{.volume=gain,.loop=true,.fadeIn=.010f});
        }
    }

    void stop(float fade)
    {
        reload.stop(fade);
        loop.stop(fade);
        loop={};
        for(auto& voice:playing)voice.stop(fade);
        playing.clear();
    }
};

// Keep one continuous broadcast while the set is in view. Changes in
// distance or dialogue level only move the gain, never the playback cursor.
struct FieldRadio
{
    mango::audio::Voice voice;

    void stop()
    {
        voice.stop(.12f);
        voice={};
    }

    void update(float gain,auto start)
    {
        if(gain<=0)
        {
            if(voice.active())stop();
            return;
        }
        if(!voice.active())
            voice=start(mango::audio::Playback{.volume=gain,.pan=-.45f,.loop=true,.fadeIn=.15f});
        else voice.setVolume(gain,.08f);
    }
};
