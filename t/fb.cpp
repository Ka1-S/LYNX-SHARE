// first audio block after an edit, 1,501 audio clips: instructions of RackRenderer::process, counted by callgrind (one dump a block, its name says which), snapshots handed on as publishSong does
#include "core/RackRenderer.h"
#include "core/Scheduler.h"
#include <valgrind/callgrind.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
using namespace lynx;
int main(int argc,char**){
  auto data=std::make_shared<SampleData>(); data->sampleRate=44100; const int len=44100*30; data->left.resize(len); for(int i=0;i<len;++i) data->left[(size_t)i]=0.05f*(float)std::sin(i*0.03); data->right=data->left;
  auto provide=[data](const std::string&)->std::shared_ptr<const SampleData>{return data;};
  for(const bool stacked:{false,true}){
    Song song; song.bpm=120; song.mixer=Song::defaultMixer(12); song.mode=PlayMode::song;
    for(int c=0;c<12;++c){ChannelDef ch; ch.name="C"+std::to_string(c); ch.instrument=InstrumentKind::audioClip; ch.samplePath="/x/"+std::to_string(c)+".wav"; ch.mixerTrack=c+1; song.channels.push_back(ch);}
    song.playlistTracks.resize(200);
    for(int i=0;i<1501;++i){Clip c; c.kind=ClipKind::audio; c.channel=i%12; c.uid=(std::uint64_t)i+1; c.length=stacked&&i<192?60*ppq:4*ppq; c.start=stacked&&i<192?0:(std::int64_t)(i/12)*4*ppq; c.track=stacked&&i<192?i:i%12; song.playlist.push_back(c);}
    auto& p=song.patterns.emplace_back(); p.lengthTicks=song.barTicks();
    RackState shape; std::vector<std::unique_ptr<const RackState>> kept;
    const auto publish=[&]{ auto st=RackState::build(song,kept.empty()?nullptr:&shape,44100.0,provide);
      shape.song.channels=song.channels; shape.song.mixer=song.mixer;
     #ifdef HANDS_ON
      shape.song.playlist=song.playlist; shape.clipStep=st->clipStep;
     #endif
      shape.song.bpm=song.bpm; shape.instruments=st->instruments; shape.serial=st->serial; shape.effects=st->effects; shape.sampleRate=st->sampleRate; shape.latencies=st->latencies; shape.pdc=st->pdc;
      shape.channelDelays=st->channelDelays; shape.sendDelays=st->sendDelays; shape.shifterStock=st->shifterStock;
      kept.push_back(std::move(st)); };
    publish();
    RackRenderer r; r.prepare(44100.0,2048); const int block=512; const auto tps=ticksPerSample(120.0,44100.0); std::vector<float> l(block),q(block); double pos=0;
    const auto run=[&](int n,const std::string& name={}){ for(int k=0;k<n;++k){ if(!name.empty()){CALLGRIND_ZERO_STATS; CALLGRIND_TOGGLE_COLLECT;} r.process(kept.back().get(),true,pos,block,l.data(),q.data()); if(!name.empty()){CALLGRIND_TOGGLE_COLLECT; CALLGRIND_DUMP_STATS_AT(name.c_str());} pos+=block*tps;} };
    run(60);
    struct E{const char*w;std::function<void(int)>f;}; const E edits[]={{"a channel's colour",[&](int k){song.channels.edit()[0].colour=0xff000000u+(unsigned)k;}},{"an audio clip moved (far from the song position)",[&](int k){song.playlist.edit()[1400].start+=k%2?-240:240;}}};
    for(const auto&e:edits) for(int k=0;k<40;++k){ const std::string w=std::string(stacked?"192 clips under the song position, ":"spread (12 under the song position), ")+e.w; e.f(k); publish(); run(1,w+": first block"); run(3); run(1,w+": an ordinary block"); }
  }
}
