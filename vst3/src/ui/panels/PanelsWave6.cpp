#include "FaceplateToggle.h"
#include "SequencerWidgets.h"
#include <random>
#include <algorithm>

namespace VibeVolt::Ui {
namespace {
Dsp::AcidPattern randomAcidPattern() {
  static std::mt19937 rng{std::random_device{}()};
  constexpr int scale[]{12,12,15,17,19,22,24,27};
  Dsp::AcidPattern pattern{};
  for (int& v : pattern)
    v = scale[rng()%8] | (rng()%3 ? 0 : 64) | (rng()%4 ? 0 : 128) | (rng()%5 ? 0 : 256);
  pattern[0] = 76;
  return pattern;
}
}

void UiApp::renderV303Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "v303";
  const auto red = rt.colors.accent;
  auto deck = rt;
  auto seq = rt;
  const bool stock = themes_.activePackId().empty();
  const bool toggled = stock ? !v303DarkMode_ : v303DarkMode_;
  const bool orbit = rt.panelStyle == PanelStyle::Orbit;
  const bool light = toggled && !orbit;
  const bool pixel = rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate;
  if (light && rt.skin) {
    rt.skin->lightPlate(deck.colors);
  } else if (light) {
    deck.colors.panel = 0xffbcbdb9u;
    deck.colors.sectionBg = 0xffc9cbc8u;
    deck.colors.border = 0xff939597u;
    // Keep dark legends on the stock silver face, with a recessed sequencer strip.
    deck.colors.text = 0xff1a1c20u;
    deck.colors.dim = 0xff34373bu;
  } else if (stock) {
    deck.colors.panel = 0xff202225u;
    deck.colors.sectionBg = 0xff34373bu;
    deck.colors.border = 0xff54585bu;
    ctx.set_fill_style(BLRgba32(deck.colors.panel));
    ctx.fill_rect(r.x-8, r.y-7, r.w+16, r.h+14);
  }
  if (orbit && toggled) Orbit::lightHull(deck.colors);
  if (stock) {
    seq.colors.sectionBg = 0xff303336u;
    seq.colors.border = 0xff67696bu;
  }
  // Match compact step-cell proportions of SH-LOL / 808 / 909 (instead of oversized 200px tall cells)
  const double seqH = std::clamp(r.h * 0.36, 174.0, 192.0);
  const double top = std::max(130.0, r.h - seqH - 6.0);
  drawSectionCard(ctx, themes_, deck, {r.x,r.y,r.w,top}, "3003   /   BASS SYNTH", red);
  constexpr const char* keys[] = {"tuning","cutoff","resonance","envMod","decay","accent","overdrive","masterVol"};
  constexpr const char* labels[] = {"TUNING","CUTOFF","RESONANCE","ENV MOD","DECAY","ACCENT","DRIVE","VOLUME"};
  const double w = (r.w-16)/10;
  const double knobH = std::min(148.0, top - 28.0);
  const double ky = r.y + 22.0 + std::max(0.0, (top - 24.0 - knobH) * 0.5);
  for (int i=0; i<8; ++i)
    drawAndRegisterKnob(ctx,deck,{r.x+8+(i+1)*w,ky,w,knobH},id+"."+keys[i],labels[i],"",i==0,red,
                        i == 4 ? std::function<std::string(double)>([](double v) { return formatMsExp(v, 4.5 * 0.18, 4.5 * 2.2, 2.0); })
                               : nullptr);

  const double left = r.x+14;
  const double swTop = ky + std::max(8.0, (knobH - 76.0) * 0.5);
  drawAndRegisterSelector(ctx,deck,{left,swTop,w-12,32},id+".wave","WAVE",
                          {{"saw","SAW"},{"square","SQR"}},false,tr("Waveform","Przebieg"),red);
  drawAndRegisterSwitch(ctx,deck,{left,swTop+40,w-12,32},id+".midiGlide","MIDI GLIDE",
                        tr("Glide on overlapping MIDI notes only","Glide tylko przy nakładających się nutach MIDI"),red);
  drawAndRegisterKnob(ctx,deck,{r.x+8+9*w,ky,w,knobH},id+".glideMs","GLIDE",
                      tr("MIDI glide time. Step slides stay at 60 ms.","Czas glide MIDI. Slide kroków pozostaje 60 ms."),
                      false,red,[](double v){return std::to_string(int(std::round(v)))+" ms";});

  drawFaceplateToggle(*this, ctx, r, id, toggled, pixel, v303DarkMode_, orbit ? rt.colors.accent : 0u, rt.skin ? &rt : nullptr);
  const RectF bar{r.x,r.y+top+6,r.w,r.h-top-6};
  drawSectionCard(ctx,themes_,seq,bar,"",red);
  const auto in = bar.inset(8., 6.);
  const double x = SequencerWidgets::transport(*this,ctx,seq,in,id,"shuffle",true);
  const double rx = SequencerWidgets::slots(*this,ctx,seq,in,id);
  const int slot = model_.patternChain(id).activeSlot;
  auto transpose = [this](int delta) {
    auto pattern = model_.acidSteps();
    for (auto& step : pattern) {
      if (!(step & 256)) step = Dsp::transposeAcid(step, delta);
    }
    pushUndoSnapshot();
    model_.setAcidSteps(pattern);
  };
  double tx = SequencerWidgets::rotateButtons(*this,ctx,seq,x,in.y,id,[this](int direction) {
    auto pattern = model_.acidSteps();
    std::rotate(pattern.begin(),direction<0 ? pattern.begin()+1 : pattern.end()-1,pattern.end());
    pushUndoSnapshot();
    model_.setAcidSteps(pattern);
  });
  tx = SequencerWidgets::transposeButtons(*this,ctx,seq,in,id,tx,24,red,transpose);
  {
  drawAndRegisterActionButton(ctx,seq,{tx,in.y,75,24},id+".rnd","RND ACID",false,red,
    tr("Randomize sequence","Losuj sekwencję"),"",[this]{pushUndoSnapshot(); model_.setAcidSteps(randomAcidPattern());},8,true);
  }
  drawAndRegisterActionButton(ctx,seq,{rx,in.y,32,24},id+".copy","COPY",false,red,
    tr("Copy into next slot","Skopiuj do następnego slotu"),"",[this,slot]{
      pushUndoSnapshot();
      model_.autoSaveActiveSequenceSlot("v303");
      model_.copySequenceSlot("v303",slot,(slot+1)%4);
    },7,true);
  drawAndRegisterActionButton(ctx,seq,{rx+36,in.y,36,24},id+".seq.clr","CLR",false,red,
    tr("Clear current slot","Wyczyść bieżący slot"),"",[this,slot]{
      pushUndoSnapshot();
      model_.clearSequenceSlot("v303",slot);
    },8,true);


  constexpr const char* names[]{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
  const int live = getLiveSeqStep(id);
  const double gap = 3.5, width = (in.w-15*gap)/16;
  const double height = in.h-29;
  // Compact note cap (~50px) matching SH-LOL / 808 / 909 + tight articulation buttons below
  const double bh = std::clamp((height - 46.0) / 5.0, 15.0, 18.5);
  const double noteH = std::max(34.0, height - 5.0 * bh - 5.0);
  for (int i=0; i<16; ++i) {
    const int bits = model_.acidSteps()[i];
    const int pitch = Dsp::acidMidi(bits);
    const bool rest = bits & 256;
    const RectF cell = RectF{in.x+i*(width+gap),in.y+29,width,noteH};
    SequencerWidgets::noteCell(ctx,seq,cell,i,red,i==live,rest);
    const std::string key = id+".step."+std::to_string(i);
    const std::string note = std::string(names[pitch%12])+std::to_string(pitch/12-1);
    const auto& label = cell;
    const uint32_t ink = seq.skin ? seq.skin->noteInk(seq, i==live, rest) : 0u;
    drawText(ctx,themes_.makeMonoFont(7.4f,false),std::to_string(i+1),label.cx(),label.y+8.5,width-4,
             ink ? ink : i==live ? 0xff121317u : seq.colors.dim,TextAlign::Center);
    drawText(ctx,themes_.makeMonoFont(9.8f,true),note,label.cx(),label.y+noteH*0.62,width-4,
             ink ? ink : i==live ? 0xff121317u : (rest ? seq.colors.dim : 0xfffafafau),TextAlign::Center);
    auto change = [this,i](int delta,int mask) {
      auto pattern = model_.acidSteps();
      pattern[i] = Dsp::transposeAcid(pattern[i],delta)^mask;
      pushUndoSnapshot();
      model_.setAcidSteps(pattern);
    };
    registerCustomHit(label,key,note,tr("Wheel: pitch, right click: rest","Kółko: wysokość, PPM: pauza"),
      [change](double,double,int b,Modifiers){if (b==1) change(0,256);},
      nullptr,nullptr,nullptr,[change](double,double dy){change(dy>0?1:-1,0);});
    for (int row=0; row<5; ++row) {
      const double y = label.bottom()+4.5+row*bh;
      const double btnH = std::max(12.5, bh - 2.2);
      if (row<2) {
        const double half = (width-2.5)*.5;
        for (int sign : {-1,1}) {
          const int delta = sign*(row ? 12 : 1);
          drawAndRegisterActionButton(ctx,seq,{cell.x+(sign>0 ? (half+2.5) : 0),y,half,btnH},
            key+"."+std::to_string(delta),std::string(sign>0?"+":"-")+(row?"OCT":"1"),false,red,
            row?tr("Octave","Oktawa"):tr("Semitone","Półton"),"",[change,delta]{change(delta,0);},row?6.2f:7.0f,true);
        }
      } else {
        const int mask = 1<<(row+4);
        const char* name = row==2 ? "ACC" : (row==3 ? "SLIDE" : "REST");
        drawAndRegisterActionButton(ctx,seq,{cell.x,y,cell.w,btnH},key+"."+name,name,(bits&mask)!=0,
          row==3 ? 0xff38bdf8u : red,name,"",[change,mask]{change(0,mask);},7.2f,true);
      }
    }
  }
}
}
