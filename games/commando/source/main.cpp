#ifndef __EMSCRIPTEN__
#define MANGO_IMPLEMENT_MAIN
#endif
#include <mango/mango.hpp>
#include <mango/audio/audio.hpp>
#include "renderer.hpp"
#include <engine/pointer.hpp>
#include "controls.hpp"
#include "intro.hpp"
#include "effects.hpp"
#include "wavetable.hpp"
#include <cstdlib>
#include <chrono>
#ifndef __EMSCRIPTEN__
#include "tests.hpp"
#include "export.hpp"
#endif
using namespace mango;

namespace
{
    Game bootGame(bool smoke, bool trainer)
    {
        Game game;
#ifdef __EMSCRIPTEN__
        game.boot();
#else
        const char* home = std::getenv("HOME");
#ifdef _WIN32
        if (!home) home = std::getenv("USERPROFILE");
#endif
        if (home && !smoke) game.boot(std::filesystem::path(home) / ".commando-scores");
        else game.boot();
#endif
        game.trainer=trainer;
        return game;
    }

    struct Options
    {
        bool smoke=false,demo=false,classic=false,sfx=false,skipIntro=false,crt=true,trainer=false,debug=false;
        bool capture=true;
        bool godMode() const { return trainer || debug; }
    };

    class Commando : public engine::PointerWindow<display::Renderer>
    {
        Game game;
        Canvas canvas;
        Remix remix{textures};
        Controls controls;
        struct Banks
        {
            audio::Sample announcement{assets(),"sfx/commando.wav"};
            std::array<Effects::Clip,Remix::LineCount> lines{};
            audio::Sample casings{assets(),"sfx/casings.wav"};
            audio::Sample siren{assets(),"sfx/siren.wav"};
            audio::Sample general{assets(),"sfx/saddam.mp3"};
            audio::Sample finalBoss{assets(),"sfx/final-boss.mp3"};
            audio::Sample jukebox{assets(),"sfx/jukebox.mp3"};
            Effects original;
            Effects samples=original;
            int count=samples.loadBank(true);
            Banks()
            {
                auto load=[&](Remix::Line line,const char* path) {
                    lines[line].emplace(assets(),path);
                };
                load(Remix::Thanks,"sfx/rescue.wav");
                load(Remix::Bubblegum,"sfx/bubblegum.wav");
                load(Remix::Delivery,"sfx/delivery.wav");
                load(Remix::Back,"sfx/back.wav");
                load(Remix::Rock,"sfx/rock.wav");
                load(Remix::Dance,"sfx/dance.wav");
                load(Remix::Catch,"sfx/catch.wav");
                load(Remix::Censor,"sfx/censor.wav");
                load(Remix::Showtime,"sfx/showtime.wav");
                load(Remix::Bleed,"sfx/bleed.wav");
                load(Remix::Diplomacy,"sfx/diplomacy.wav");
                load(Remix::HaveABlast,"sfx/have-a-blast.wav");
                load(Remix::Dodge,"sfx/dodge.wav");
                load(Remix::Assembly,"sfx/assembly.wav");
                load(Remix::Mission,"sfx/mission.wav");
                load(Remix::Memory640K,"sfx/640k.wav");
                load(Remix::MyMachine,"sfx/my-machine.wav");
                original.prepareBlast();
                samples.prepareBlast();
            }
        };
#ifndef __EMSCRIPTEN__
        std::future<std::unique_ptr<Banks>> loadingSounds=std::async(std::launch::async,[]{
            return std::make_unique<Banks>();
        });
#endif
        std::unique_ptr<Banks> sounds;
        int sampleCount=0;
        bool useSamples;
        const Effects& effects() const { return useSamples?sounds->samples:sounds->original; }
        Wavetable synth, tapeEffects;
        audio::Device output {64};
        MusicMix mix;
        audio::Voice rotor, explosion, speech;
        FieldRadio radio, deck;
        audio::Voice ambience, encounter, siren, casings;
        int casingTicks=0;
        bool finalCue=false, encounterPlaying=false;
        RifleBursts bursts;
        bool speaking=false, victorySpeech=false;
        void updateLevels(bool active)
        {
            bool boss=encounter.active();
            if(speaking==active && encounterPlaying==boss)return;
            encounterPlaying=boss;
            speaking=active;
            bursts.duck(active);
            if(boss)encounter.setVolume((finalCue?.52f:.95f)*(active?.5f:1.f),.06f);
            float gain=boss?(finalCue?.078f:.20f):(active?.36f:.78f);
            if(enhanced && mix.streamed)mix.music.setVolume(gain,active || boss?.04f:.2f);
        }
        void stopScene(bool keepVictory=false)
        {
            radio.stop();
            deck.stop();
            siren.stop(.08f);
            encounter.stop(.08f);
            encounter={};
            casings.stop(.03f);
            casingTicks=0;
            if(!keepVictory || !victorySpeech)stopSpeech();
        }

        void playScene()
        {
            switch(remix.cue)
            {
                case Remix::Cue::StopGeneral:
                    encounter.stop(.08f);
                    encounter={};
                    break;
                case Remix::Cue::Airport:
                    siren=output.play(sounds->siren,{.volume=.55f});
                    break;
                case Remix::Cue::General:
                case Remix::Cue::Final:
                    finalCue=remix.cue==Remix::Cue::Final;
                    encounter=output.play(finalCue?sounds->finalBoss:sounds->general,{.volume=0.f});
                    break;
                default: break;
            }
            if(remix.line!=Remix::Quiet && !synth.muted &&
               (!speech.active() || (!Remix::throwLine(remix.line) &&
                                     remix.line!=Remix::Memory640K && remix.line!=Remix::MyMachine)))
            {
                speech.stop(.025f);
                victorySpeech=remix.line==Remix::Mission;
                speech=output.play(*sounds->lines[remix.line],{.volume=remix.line==Remix::Censor?.23f:1.f});
            }
            updateLevels(speech.active());
            float gain=speaking?.3f:1.f;
            radio.update(Remix::radioGain(game)*gain,[&](auto options){
                return output.playMusic(assets(),"sfx/radio.wav",options);
            });
            deck.update(Remix::jukeboxGain(game)*gain,[&](auto options){
                return output.play(sounds->jukebox,options);
            });
            // One clatter per group. The first loud strike in casings.wav
            // is 300 ms into the recording, 15 ticks at normal speed.
            constexpr int groupTicks=28,leadTicks=15;
            if(casingTicks && --casingTicks==groupTicks-(Remix::brassLanding-leadTicks) && !synth.muted)
                casings=output.play(sounds->casings,{.volume=.85f});
            if(!casingTicks && (replay?remix.shot:remix.mag.fired))casingTicks=groupTicks;
        }

        void stopSpeech()
        {
            victorySpeech=false;
            speech.stop(.025f);
            updateLevels(false);
        }
        bool reloadRequest=false;
        bool titleVisible=false, help=false, confirmQuit=false;
        using Choice=Remix::Choice;
        double elapsed = 0;
        bool enhanced = false, paused = false, audible;
        bool showIntro, exitIntro=false, loaded=false;
        unsigned introTick=0;
        bool debug, capture;
        bool activePointer=false;
        PauseMenu pauseMenu;
        int remaining;
        std::optional<std::istringstream> replay;

    public:
        Commando(Context& context,Options options)
            : PointerWindow(context),
              game(bootGame(options.smoke || options.demo,options.godMode())),
              useSamples(options.sfx), synth(game), tapeEffects(game), enhanced(!options.classic),
#ifdef __EMSCRIPTEN__
              audible(false),
#else
              audible(!options.smoke && output.open()),
#endif
              showIntro(!options.skipIntro && !options.classic && !options.demo),
              debug(options.debug), capture(options.capture), remaining(options.smoke ? 12 : -1)
        {
            remix.chance=unsigned(std::chrono::steady_clock::now().time_since_epoch().count());
            crt=options.crt;
            if (options.demo)
            {
                replay.emplace(demoInput());
                game.tick(127,false);
                game.tick(111,false);
            }
            remix.gpu=true;
            startPlayback();
            title();
        }

        void applyVolume()
        {
            synth.muted=remix.muted;
            output.setVolume(remix.muted ? 0.f : remix.volume/100.f);
        }

        void startPlayback()
        {
            if (audible)
            {
                applyVolume();
                tapeEffects.song=Wavetable::effectsOnly;
                mix.classicVoice=output.play(Wavetable::render,&synth,{.volume=0});
                mix.effectsVoice=output.play(Wavetable::render,&tapeEffects,{.volume=0});
                if(showIntro)mix.mode(false,0);
                else selectMusic();
            }
        }

        void beginInsertion()
        {
            bursts.stop(.02f);
            stopScene();
            rotor.stop();
            if(!enhanced || game.m[0x4f3]!=0)return;
            remix.insertion=0;
            if(audible)rotor=output.play(effects().rotor);
        }

        void endInsertion()
        {
            remix.insertion=Remix::duration;
            rotor.stop(enhanced?.04f:0.f);
            title();
        }

        void selectMusic()
        {
            if(!audible)return;
            if(game.screen!=Game::Screen::Scores)synth.song=game.track;
            bool separateScores=game.screen==Game::Screen::Scores && assets().isFile("music/scores.mp3");
            mix.select(game.screen,separateScores,[&](const char* path,bool loop) {
                try
                {
                    if(assets().isFile(path))
                        return output.playMusic(assets(),path,{.volume=0,.loop=loop});
                }
                catch(const std::exception& e){ std::fprintf(stderr,"%s\n",e.what()); }
                return audio::Voice{};
            });
            mix.mode(enhanced,.008f);
        }

        void title()
        {
            std::string name = enhanced ? "Commando 2026  •  Remix" : "Commando  •  C64";
            if (debug) name += "  |  GOD MODE";
            else if (game.trainer) name += "  |  Trainer";
            if (showIntro) name += "  |  Space to skip intro";
            else if (paused) name += "  |  Paused";
            else if (remix.arriving()) name += "  |  Enter skip drop";
            else if (replay.has_value()) name += "  |  Demo   R to play";
            else if (confirmQuit) name += "  |  Quit Commando?";
            else if (help) name += "  |  Controls   F1 Main Menu";
            else if (game.title()) name += "  |  Space / Z / LMB start   F1 help   H high scores   Tab style";
            else if (game.screen == Game::Screen::Name) name += "  |  Arrows aim   Space / Z / LMB select   Enter save";
            else if (game.screen == Game::Screen::Scores) name += "  |  High scores   Space / Z / LMB to return to menu";
            else name += enhanced ? "  |  WASD / arrows   Z / LMB fire   R / X / RMB reload   Space grenade   Tab original" :
                                    "  |  WASD / arrows   Z / LMB fire   Space grenade   Tab remix";
            if(enhanced && sampleCount)
                name += useSamples ? "  |  SFX Trial   T switch" : "  |  SFX Remix   T switch";
            if (synth.muted) name += "  |  Muted";
            if(enhanced)name += remix.gore?"  |  G Gore on":"  |  G Gore off";
            if(debug)name += crt ? "  |  F2 CRT on" : "  |  F2 CRT off";
            updatePointer();
            if(!confirmQuit && !help && !titleButtonsActive())remix.hover=remix.pressed=Choice::NoneSelected;
            setTitle(name);
        }

        bool titleButtonsActive() const
        {
            return enhanced && !showIntro && !help && !confirmQuit && game.title();
        }

        void updatePointer(bool resume=false)
        {
            bool active=!showIntro && !replay && !paused && game.screen==Game::Screen::Play;
            if(!resume && activePointer==active)return;
            activePointer=active;
            if(active && capture)requestPointerLock();
            else releasePointerLock();
        }

        void onPointerLockChanged(PointerLockState state,PointerLockReason reason) override
        {
            bool denied=reason==PointerLockReason::Denied || reason==PointerLockReason::Unsupported;
            if(denied)capture=false;
#ifdef __EMSCRIPTEN__
            if(state!=PointerLockState::Pending)
                EM_ASM({ Module.pointerStatus(!!$0,!!$1); },isPointerLocked(),denied);
#endif
            if(reason==PointerLockReason::Escaped || reason==PointerLockReason::Lost)
                onPointerBlur();
        }

        void onPointerBlur() override
        {
            elapsed=0;
            controls={};
            reloadRequest=false;
            remix.hover=remix.pressed=Choice::NoneSelected;
            pauseMenu.pressed=PauseMenu::None;
            if(activePointer)setPaused(true);
        }

        void setPaused(bool value)
        {
            if(paused==value)return;
            paused=value;
            pauseMenu={};
            elapsed=0;
            controls={};
            controls.waitSpace=true;
            reloadRequest=false;
            synth.paused = tapeEffects.paused = paused;
            mix.music.pause(paused);
            rotor.pause(paused);
            radio.voice.pause(paused);
            deck.voice.pause(paused);
            encounter.pause(paused);
            siren.pause(paused);
            casings.pause(paused);
            if (paused) stopLayers();
            resetPhosphor();
            title();
        }

        void activatePauseItem(PauseMenu::Item item)
        {
            if(item==PauseMenu::Resume)setPaused(false);
            else if(item==PauseMenu::MainMenu)
            {
                returnToMenu();
                controls.waitSpace=true;
            }
        }

        void onPointer(double x,double y,unsigned buttons,unsigned changed) override
        {
            if(!paused && !confirmQuit && !help && !titleButtonsActive())
            {
                controls.mouse(buttons);
                return;
            }
            auto size=pointerExtent();
            auto vp=engine::fit(size.x,size.y,Remix::width,Remix::height);
            if(vp.width<=0 || vp.height<=0)return;
            auto& menu=confirmQuit ? Remix::quitButtons : Remix::titleButtons;
            double mx=(x-vp.x)*Remix::width/vp.width,my=(y-vp.y)*Remix::height/vp.height;
            if(paused)
            {
                auto item=enhanced ? Remix::pauseHit(mx,my) : PauseMenu::hit(mx*.5,my*.5);
                if(item!=PauseMenu::None)pauseMenu.selected=item;
                if(changed & Controls::fire)
                {
                    if(buttons & Controls::fire)pauseMenu.pressed=item;
                    else
                    {
                        auto pressed=pauseMenu.pressed;
                        pauseMenu.pressed=PauseMenu::None;
                        if(pressed==item)activatePauseItem(item);
                    }
                }
                return;
            }
            remix.hover=help ? Remix::buttonHit(Remix::helpButtons,mx,my) : Remix::buttonHit(menu,mx,my);
            bool down=buttons & Controls::fire;
            if(!confirmQuit && !help)
            {
                auto& b=Remix::slider;
                if(mx>=b.x && mx<b.x+b.w && my>=b.y && my<b.y+b.h)
                {
                    if(mx>=Remix::trackLeft-6 && mx<=Remix::trackLeft+Remix::trackWidth+6)
                        remix.hover=Choice::Volume;
                    else if(remix.pressed==Choice::NoneSelected && !(controls.held & Controls::fire))
                        return; // The label and value are not start buttons.
                }
                if(remix.pressed==Choice::Volume ||
                   (remix.pressed==Choice::NoneSelected && remix.hover==Choice::Volume &&
                    down && !(controls.held & Controls::fire)))
                {
                    remix.pressed=down ? Choice::Volume : Choice::NoneSelected;
                    remix.volume=Remix::volumeAt(mx);
                    bool wasMuted=remix.muted;
                    remix.muted=false;
                    applyVolume();
                    if(wasMuted)title();
                    return;
                }
            }
            if(remix.pressed!=Choice::NoneSelected)
            {
                if(down)return;
                auto selected=remix.pressed;
                remix.pressed=Choice::NoneSelected;
                if(selected!=remix.hover)return;
                if(confirmQuit)answerQuit(selected==Choice::Yes);
                else onKeyPress(selected==Choice::Help ? KEYCODE_F1 : KEYCODE_H,0);
                return;
            }
            if(down && !(controls.held & Controls::fire) && remix.hover!=Choice::NoneSelected)
            {
                remix.pressed=remix.hover;
                return;
            }
            if(confirmQuit || help)controls.held=buttons;
            else controls.mouse(buttons);
        }

        void answerQuit(bool yes)
        {
            confirmQuit=false;
            remix.hover=remix.pressed=Choice::NoneSelected;
            controls={};
            game.released=false;
            resetPhosphor();
            title();
            if(!yes)return;
#ifdef __EMSCRIPTEN__
            EM_ASM({ Module.exitGame(); });
#else
            requestQuit();
#endif
        }

        void returnToMenu()
        {
            if(replay)
            {
                replay.reset();
                game=bootGame(false,game.trainer);
            }
            else game.attract();
            paused=synth.paused=tapeEffects.paused=false;
            mix.music.pause(false);
            rotor.stop();
            explosion.stop();
            bursts.stop(.02f);
            stopScene();
            stopLayers();
            controls={};
            reloadRequest=false;
            remix.playback=false;
            remix.reset();
            elapsed=0;
            selectMusic();
            resetPhosphor();
            title();
        }

        void onKeyPress(Keycode key, u32 mask) override
        {
            if (key == KEYCODE_F || key == KEYCODE_F11)
            {
                toggleFullscreen();
                return;
            }
            if(paused)
            {
                switch(key)
                {
                    case KEYCODE_ESC: case KEYCODE_P: setPaused(false); break;
                    case KEYCODE_W: case KEYCODE_UP:
                    case KEYCODE_S: case KEYCODE_DOWN:
                        pauseMenu.selected=pauseMenu.selected==PauseMenu::Resume ?
                            PauseMenu::MainMenu : PauseMenu::Resume;
                        break;
                    case KEYCODE_RETURN: case KEYCODE_ENTER: case KEYCODE_SPACE:
                        activatePauseItem(pauseMenu.selected);
                        break;
                    default: break;
                }
                return;
            }
            if(confirmQuit)
            {
                if(key==KEYCODE_Y)answerQuit(true);
                else if(key==KEYCODE_N || key==KEYCODE_ESC)answerQuit(false);
                return;
            }
            if(showIntro && key!=KEYCODE_ESC && key!=KEYCODE_M && key!=KEYCODE_F2)
            {
                if(!exitIntro && key==KEYCODE_SPACE)
                {
                    exitIntro=true;
                    selectMusic();
                }
                return;
            }
            if((game.title() && key==KEYCODE_F1) || (help && key==KEYCODE_ESC))
            {
                help=!help;
                remix.hover=remix.pressed=Choice::NoneSelected;
                controls={};
                game.released=false;
                resetPhosphor();
                title();
                return;
            }
            if(help)return;
            // Keep plain R for demo takeover. Live play requires Shift+R to restart.
            if(key==KEYCODE_R && !replay && !(mask&KEYMASK_SHIFT) &&
               !isKeyPressed(KEYCODE_LEFT_SHIFT) && !isKeyPressed(KEYCODE_RIGHT_SHIFT))
                key=KEYCODE_X;
            switch (key)
            {
                case KEYCODE_G:
                    if(enhanced)
                    {
                        remix.gore=!remix.gore;
                        remix.clearBlood();
                        resetPhosphor();
                    }
                    break;
                case KEYCODE_F2:
                    if(!debug)return;
                    crt=!crt;
                    break;
                case KEYCODE_ESC:
                    if(showIntro)
                    {
                        exitIntro=true;
                        selectMusic();
                    }
                    else if(game.screen==Game::Screen::Play && !replay)
                    {
                        setPaused(true);
                        return;
                    }
                    else if(!game.title())
                    {
                        returnToMenu();
                        return;
                    }
                    else
                    {
                        confirmQuit=true;
                        remix.hover=remix.pressed=Choice::NoneSelected;
                        resetPhosphor();
                    }
                    break;
                case KEYCODE_X:
                    if(enhanced && !paused && !replay && game.screen==Game::Screen::Play)
                        reloadRequest=true;
                    break;
                case KEYCODE_TAB:
                    remix.mag.release();
                    reloadRequest=false;
                    enhanced = !enhanced;
                    if (!enhanced) { if(remix.arriving())endInsertion(); stopScene(); stopLayers(); }
                    mix.mode(enhanced,.055f);
                    break;
                case KEYCODE_P:
                    if(game.screen==Game::Screen::Play)setPaused(true);
                    return;
                case KEYCODE_R:
                    if (replay.has_value())
                    {
                        replay.reset();
                        game = bootGame(false,game.trainer);
                    }
                    game.newGame();
                    reloadRequest=false;
                    remix.playback=false;
                    remix.reset();
                    paused = false;
                    synth.paused = tapeEffects.paused = false;
                    beginInsertion();
                    selectMusic();
                    break;
                case KEYCODE_T:
                    if(enhanced && sampleCount)
                    {
                        stopLayers();
                        useSamples=!useSamples;
                    }
                    break;
                case KEYCODE_M:
                    remix.muted=!remix.muted;
                    if(remix.muted) { bursts.stop(0); stopSpeech(); }
                    applyVolume();
                    break;
                case KEYCODE_H: if (game.title()) { game.scores(); selectMusic(); } break;
                case KEYCODE_RETURN:
                case KEYCODE_ENTER:
                    if(!paused && remix.arriving())endInsertion();
                    else if (game.screen == Game::Screen::Name) { game.submit(); selectMusic(); }
                    break;
                default: return;
            }
            title();
        }

        std::array<audio::Voice, 12> layers;
        unsigned layer = 0;
        void stopLayers()
        {
            bursts.stop(enhanced?.01f:0.f);
            stopSpeech();
            explosion.stop(enhanced?.01f:0.f);
            for (auto& v : layers) v.stop(enhanced?.01f:0.f);
        }
        void playLayer(const audio::Sample& sample, float pan=0, float gain=1)
        {
            if (!audible || !enhanced || synth.muted) return;
            auto& v=layers[layer++ % layers.size()];
            v.stop();
            v=output.play(sample, {.volume=gain*(speaking?.42f:1.f),.pan=pan});
        }

        void finishLoading()
        {
            sampleCount=sounds->count;
            useSamples=useSamples && sampleCount;
            remix.vectorTitle=hasTextLayer();
            loaded=true;
            if(replay)beginInsertion();
            title();
        }

#ifdef __EMSCRIPTEN__
        void prepareSounds() override
        {
            sounds=std::make_unique<Banks>();
            finishLoading();
        }

        void activateAudio() override
        {
            if(output.open() && !audible)
            {
                audible=true;
                startPlayback();
            }
            applyVolume();
        }

        void resume(bool enableCapture)
        {
            display::Renderer::resume();
            capture=enableCapture;
            updatePointer(true);
        }

        bool keepCanvasOnBlur() const override { return paused; }

        void suspendInput() override
        {
            output.suspend();
        }

        void report() override
        {
            auto stats=output.browserStats();
            EM_ASM({ Module.report($0,$1,$2,$3,$4,$5,$6,$7); },
                int(game.screen), game.age, enhanced, stats.frames, stats.underruns,
                stats.queueMs, stats.baseLatencyMs, int(stats.state));
        }
#endif

        void onFrame(const FrameInfo& info) override
        {
#ifndef __EMSCRIPTEN__
            if(!loaded)
            {
                bool graphicsReady=processAssets(!showIntro);
                if(!sounds && (!showIntro || loadingSounds.wait_for(std::chrono::seconds(0))==std::future_status::ready))
                    sounds=loadingSounds.get();
                if(graphicsReady && sounds)finishLoading();
            }
#endif
            // Exercise both styles and multiple maps in a deterministic GPU smoke run.
            if(debug && (remaining==4 || remaining==2) && !replay)onKeyPress(KEYCODE_F2,0);
            if(remaining==7 && showIntro && !exitIntro)onKeyPress(KEYCODE_SPACE,0);
            if(!replay && (remaining==5 || remaining==3))onKeyPress(KEYCODE_ESC,0);
            if(exitIntro && loaded)
            {
                exitIntro=false;
                showIntro=false;
                controls.waitSpace=true;
                resetPhosphor();
                elapsed=0;
                title();
            }
            if(remaining>0 && showIntro)elapsed=.02;
            else if(remaining>0 && replay.has_value())
            {
                if(remaining==10 || remaining==9)onKeyPress(KEYCODE_TAB,0);
                resetPhosphor(); // Smoke checkpoints jump hundreds of ticks.
                constexpr int checkpoints[]={56,281,752,1409,1428,1480,2200,2260,2670,3487,4490,4890};
                int i=12-remaining;
                int ticks=checkpoints[i]-(i?checkpoints[i-1]:0);
                if(i==1 && remix.arriving())ticks+=Remix::duration;
                elapsed=ticks*.02+.001;
            }
            else elapsed += std::min(double(info.dt), 0.1);
            while (elapsed >= 0.02)
            {
                sampleInput();
                auto [stick,grenade,reloading]=controls.sample([&](Keycode key){ return isKeyPressed(key); },game.screen);
                elapsed -= 0.02;
                if(showIntro){++introTick;continue;}
                if (paused || help || confirmQuit) continue;
                if(remix.arriving())
                {
                    ++remix.frame;
                    if(++remix.insertion==Remix::duration)endInsertion();
                    continue;
                }
                if(mix.holdReport(game,enhanced,!replay && !(stick&16)))
                {
                    ++remix.frame;
                    continue;
                }
                auto screen = game.screen;
                const auto& bank=effects();
                if (replay.has_value())
                {
                    int input = replay->get();
                    if (input == EOF)
                    {
                        replay.reset();
                        game = bootGame(false,game.trainer);
                    }
                    else game.tick(input & 127, input & 128);
                }
                else if(enhanced)
                    remix.mag.tick(game,stick,grenade,reloadRequest || reloading);
                else game.tick(stick,grenade);
                reloadRequest=false;
                remix.playback=replay.has_value();
                bool started=screen==Game::Screen::Title && game.screen==Game::Screen::Play;
                if(started)remix.reset();
                remix.advance(game,enhanced);
                if(started)beginInsertion();
                if(game.screen!=screen)
                {
                    stopScene(screen==Game::Screen::Play &&
                              (game.screen==Game::Screen::Report || game.screen==Game::Screen::Finale));
                    bursts.stop(.035f);
                }
                if(enhanced && audible && !synth.muted && game.screen==Game::Screen::Play)
                {
                    const auto& mag=remix.mag;
                    bursts.tick(output,bank,replay?remix.shot:mag.burstStart,
                                !replay && mag.automatic,!replay && mag.reloadStart);
                }
                if (remix.boom && audible && enhanced && !synth.muted)
                {
                    explosion.stop();
                    explosion=output.play(bank.blast,{.volume=speaking?.55f:1.f});
                }
                else if(remix.impact) playLayer(bank.impact);
                // Use overlapping voices so later charges leave the rumble intact.
                if(remix.chargeX>=0)
                    playLayer(bank.blast,(remix.chargeX-160)/220.f,game.age==252?.85f:.58f);
                if (remix.enemyShot>=0 && bank.enemy)
                    playLayer(*bank.enemy,(remix.enemyShot-160)/220.f);
                if (remix.rocket>=0 && bank.rocket)
                    playLayer(*bank.rocket,(remix.rocket-160)/220.f);
                if (screen != game.screen)
                {
                    resetPhosphor();
                    if (game.screen != Game::Screen::Finale)
                        selectMusic();
                    title();
                }
                if(enhanced && audible && game.screen==Game::Screen::Play)playScene();
                else if(victorySpeech)
                {
                    // The gate walk can end well before the last word. Duck the
                    // newly selected report stream until the existing voice drains.
                    if(screen!=game.screen && mix.streamed)mix.music.setVolume(.36f,.04f);
                    if(!speech.active())stopSpeech();
                }
                if (game.cue >= 0)
                {
                    if(enhanced && size_t(game.cue)<bank.cues.size() && bank.cues[game.cue])
                        playLayer(*bank.cues[game.cue]);
                    else if(enhanced && mix.streamed)tapeEffects.effect=game.cue;
                    else synth.effect = game.cue;
                    game.cue = -1;
                }
            }
            // Trigger once on the first visible menu frame, including a direct
            // launch. The intro can still be loading when Space is pressed.
            bool menu=!showIntro && game.title();
            if(menu && !titleVisible)playLayer(sounds->announcement);
            if(menu && enhanced && audible)
            {
                if(!ambience.active())
                    ambience=output.playMusic(assets(),"sfx/menu-ambience.mp3",{.volume=.65f,.loop=true,.fadeIn=.55f});
            }
            else if(ambience.active())
            {
                ambience.stop(.18f);
                ambience={};
            }
            titleVisible=menu;
            if(showIntro)intro::draw(remix,introTick,exitIntro);
            else if(confirmQuit)remix.drawQuit();
            else if(help)remix.drawHelp();
            else if(enhanced)
            {
                if(remaining==11 && replay)remix.bunny=49; // Smoke-test FP16 laser.
                remix.draw(game,paused,pauseMenu);
            }
            else canvas.draw(game,paused,pauseMenu);
            present(remix,canvas,enhanced || help || confirmQuit,float(info.dt));
            if (remaining > 0 && !exitIntro && --remaining == 0) requestQuit();
        }
    };

#ifdef __EMSCRIPTEN__
    std::weak_ptr<Commando> session;
}

extern "C" EMSCRIPTEN_KEEPALIVE int launch(void* data, unsigned size, bool demo, bool classic, bool skip, bool debug)
try
{
    mountArchive(data,size);
    session=engine::run<Commando>(Options{.demo=demo,.classic=classic,.skipIntro=skip,.debug=debug});
    return 1;
}
catch (const std::exception& e)
{
    engine::webgpu::failure(e.what());
    return 0;
}

extern "C" EMSCRIPTEN_KEEPALIVE void play()
{
    if(auto game=session.lock())game->resume(EM_ASM_INT({ return Module.captureEnabled(); }));
}
#else
    int test()
    {
        testIntro();
        testCampaign(Options{.debug=true}.godMode());
        testSliding();
        testMagazine();
        testControls();
        testAudio();
        auto id = std::chrono::steady_clock::now().time_since_epoch().count();
        auto dir = std::filesystem::temp_directory_path() / ("commando-" + std::to_string(id));
        check(std::filesystem::create_directory(dir), "Test directory unavailable");
        testScores(dir / "scores");
        std::filesystem::remove(dir / "scores");
        std::filesystem::remove(dir);
        return 0;
    }
}

int mangoMain(const mango::CommandLine& commands)
try
{
    Options options;
    bool check=false,wave=false,tracks=false;
    commands.flag("--free-cursor", "Play without pointer lock", [&]{ options.capture=false; });
    commands.flag("--trainer", "Prevent player damage", [&]{ options.trainer=true; });
    commands.flag("--skip-intro", "Open directly on the title", [&]{ options.skipIntro=true; });
    commands.flag("--debug", "Enable god mode and the F2 CRT toggle", [&]{ options.debug=true; });
    commands.flag("--no-crt", "Start with CRT presentation off", [&]{ options.crt=false; });
    commands.flag("--sfx", "Start Remix with the alternate trial recordings", [&]{ options.sfx=true; });
    commands.flag("--classic", "Start in original C64 mode", [&]{ options.classic = true; });
    commands.flag("--tracks", "Export menu, name entry and report WAVs", [&]{ tracks = true; });
    commands.flag("--wav", "Convert the local tape track to commando.wav", [&]{ wave = true; });
    commands.flag("--demo", "Watch a complete mission", [&]{ options.demo = true; });
    commands.flag("--test", "Headless gameplay regression", [&]{ check = true; });
    commands.flag("--smoke", "Present twelve frames and quit", [&]{ options.smoke = true; });
    if (!commands.parse()) return 1;
    if (check) return test();
    if (tracks)
    {
        const char* names[]={"menu.wav","name.wav","report.wav"};
        for(int i=0;i<3;i++)
            if(!std::filesystem::exists(names[i]))exportWave(names[i],i);
        return 0;
    }
    if (wave) { exportWave("commando.wav"); return 0; }
    return engine::run<Commando>("Commando",true,options);
}
catch (const std::exception& e)
{
    std::fprintf(stderr, "Commando: %s\n", e.what());
#ifdef _WIN32
    // Double-click launches have no console. Keep command-line tests unattended.
    if (commands.size() == 1)
        MessageBoxA(nullptr, e.what(), "Commando", MB_OK | MB_ICONERROR);
#endif
    return 1;
}

#endif
