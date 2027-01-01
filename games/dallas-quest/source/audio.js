// Approximate the three SID voices from this disk's own timed register writes.
// The interpreter runs ahead to its next prompt. Buffering that interval lets
// Web Audio handle playback independently of rendering and browser timers.
function synth(events, rate) {
    const clock=1022727;
    const samples=new Float32Array(Math.ceil(((events.at(-3)-events[0])/clock+0.45)*rate));
    const reg=new Uint8Array(25);
    const voices=[0,7,14].map(base=>({base,phase:0,amp:0,noise:0x7ffff8}));
    const attack=[2,8,16,24,38,56,68,80,100,250,500,800,1000,3000,5000,8000];
    const release=[6,24,48,72,114,168,204,240,300,750,1500,2400,3000,9000,15000,24000];
    let cursor=0;
    for(let i=0;i<samples.length;i++) {
        const cycle=events[0]+i*clock/rate;
        while(cursor<events.length && events[cursor]<=cycle) {
            const addr=events[cursor+1], val=events[cursor+2];
            if(addr<21 && addr%7===4 && val&1 && !(reg[addr]&1))
                voices[Math.floor(addr/7)].attack=true;
            reg[addr]=val;
            cursor+=3;
        }
        let mix=0;
        for(const v of voices) {
            const b=v.base, ctrl=reg[b+4], ad=reg[b+5], sr=reg[b+6];
            if(!(ctrl&1)) {
                v.attack=false;
                v.amp=Math.max(0,v.amp-1000/(rate*release[sr&15]));
            } else if(v.attack) {
                v.amp=Math.min(1,v.amp+1000/(rate*attack[ad>>4]));
                if(v.amp>=1) v.attack=false;
            } else v.amp=Math.max((sr>>4)/15,v.amp-1000/(rate*release[ad&15]));
            const inc=(reg[b]+256*reg[b+1])*clock/(16777216*rate);
            const prev=v.phase;
            v.phase=ctrl&8 ? 0 : (v.phase+inc)%1;
            let wave=0;
            if(ctrl&128) {
                if(Math.floor(prev*16)!==Math.floor((prev+inc)*16))
                    v.noise=((v.noise<<1)&0x7fffff)|((v.noise>>22^v.noise>>17)&1);
                wave=v.noise/4194304-1;
            } else if(ctrl&64) wave=v.phase<(reg[b+2]+256*(reg[b+3]&15))/4096 ? -1 : 1;
            else if(ctrl&32) wave=v.phase*2-1;
            else if(ctrl&16) wave=1-4*Math.abs(v.phase-.5);
            mix+=wave*v.amp;
        }
        samples[i]=mix*(reg[24]&15)*.01*Math.min(1,(samples.length-i)/512);
    }
    return samples;
}
// Convert the music driver's SID gates into instrument attacks and releases.
// Every pitch and duration comes directly from the running game. Keep effects
// outside the music routine on the SID path, even in a mixed command buffer.
function instruments(events,rate,spans) {
    if(!spans.length) return synth(events,rate);
    const fx=events.slice(), notes=[];
    const time=i=>(events[i]-events[0])/1022727;
    for(const [first,end] of spans) {
        const reg=new Uint8Array(25), active=[null,null];
        for(let i=first;i<end;i+=3) {
            const addr=events[i+1], val=events[i+2];
            reg[addr]=val;
            if(addr===24) fx[i+2]=0;
            if(addr!==4 && addr!==11) continue;
            const channel=addr===4 ? 0 : 1;
            if(active[channel]) {
                active[channel].off=time(i);
                active[channel]=null;
            }
            const word=reg[addr-4]+256*reg[addr-3];
            if(!(val&1) || !word) continue;
            const note={channel,hz:word*1022727/16777216,on:time(i),off:time(end-3)};
            notes.push(note);
            active[channel]=note;
        }
    }
    const out=synth(fx,rate);
    for(const {channel,hz,on,off} of notes) {
        // Hammered electric piano on voice 1, muted picked strings on voice 2.
        // Overtones decay faster than the fundamental. Let successive notes ring.
        const start=Math.round(on*rate), release=Math.round(off*rate);
        const limit=Math.min(out.length,release+Math.round(.38*rate));
        const inc=2*Math.PI*hz/rate;
        const decay=Math.exp(-(channel ? 4.1 : 1.65)/rate);
        const damp=Math.exp(-(channel ? 21 : 14)/rate);
        const brightness=Math.exp(-(channel ? 8 : 13)/rate);
        const rise=1/((channel ? .002 : .005)*rate);
        let amp=channel ? .135 : .21, bright=1;
        for(let i=start;i<limit;i++) {
            const phase=(i-start)*inc;
            const tone=channel
                ? Math.sin(phase)+bright*(.43*Math.sin(2*phase)+.23*Math.sin(3*phase)+.1*Math.sin(5*phase))
                : Math.sin(phase+.54*bright*Math.sin(2.003*phase))+.13*Math.sin(2.001*phase);
            out[i]+=tone*amp*Math.min(1,(i-start)*rise);
            amp*=i<release ? decay : damp;
            bright*=brightness;
        }
    }
    return out;
}

class AudioPlayer {
    enable() {
        this.ctx ??= new AudioContext();
        return this.ctx.resume();
    }
    stop() {
        if(this.node) {
            this.node.onended=null;
            this.node.stop();
            this.node=null;
        }
        this.track=null;
    }
    play(events,spans,remaster,done) {
        this.stop();
        if(!this.ctx || !events.length) return done?.();
        this.track={events,spans,done,buffers:[]};
        this.select(remaster);
    }
    select(remaster) {
        if(!this.track) return;
        const {events,spans,done,buffers}=this.track;
        const index=Number(remaster && spans.length>0);
        if(this.node && this.node.buffer===buffers[index]) return;
        if(!buffers[index]) {
            const samples=index ? instruments(events,44100,spans) : synth(events,44100);
            const buffer=this.ctx.createBuffer(1,samples.length,44100);
            buffer.copyToChannel(samples,0);
            buffers[index]=buffer;
        }
        // Keep the playhead when the user changes modes during the intro.
        if(this.node) {
            this.node.onended=null;
            this.node.stop();
        } else this.started=this.ctx.currentTime;
        const node=this.node=this.ctx.createBufferSource();
        node.buffer=buffers[index];
        node.connect(this.ctx.destination);
        node.onended=()=>{ this.node=null; this.track=null; done?.(); };
        node.start(0,this.ctx.currentTime-this.started);
    }
}
