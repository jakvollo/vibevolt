#include "SynthV303.h"

namespace VibeVolt::Dsp {
void V303Synth::trigger(int note, double vel, bool legato) {
  target = note;
  velocity = vel;
  accented = vel >= .78;
  if (!legato) {
    pitch = target;
    meg = 1;
    vcaEnv = 1;
  }
  gate = true;
}

void V303Synth::noteOn(int midi, double vel) {
  if (playing || midi < 0 || midi > 127) return;
  if (vel <= 0) return noteOff(midi);
  noteOff(midi);
  velocities[midi] = vel;
  trigger(midi, vel, count > 0);
  held[count++] = midi;
}

void V303Synth::noteOff(int midi) {
  for (int i = 0; i < count; ++i) {
    if (held[i] != midi) continue;
    --count;
    for (int j = i; j < count; ++j) held[j] = held[j+1];
    if (!count) gate = false;
    else if (i == count) trigger(held[count-1], velocities[held[count-1]], true);
    break;
  }
}

void V303Synth::allNotesOff() {
  count = repeat = 0;
  playing = gate = slide = false;
  amp = vcaEnv = meg = charge = dc = clock = 0;
  for (double& p : poles) p = 0;
  last = audible = -1;
  chain.resetBarProgress();
}

void V303Synth::setParam(const std::string& k, const ParamVal& v) {
  const double x = clamp(v.asNumber(), 0., 1.);
  if (k == "wave") square = v.asString() == "square";
  else if (k == "tuning") tune = clamp(v.asNumber(), -12., 12.);
  else if (k == "cutoff") cutoff = x;
  else if (k == "resonance") resonance = x;
  else if (k == "envMod") envMod = x;
  else if (k == "decay") decay = x;
  else if (k == "accent") accent = x;
  else if (k == "overdrive") drive = x;
  else if (k == "masterVol") volume = x;
  else if (k == "midiGlide") midiGlide = v.asBool();
  else if (k == "glideMs") glideMs = clamp(v.asNumber(), 0., 500.);
  else if (k == "shuffle") shuffle = std::min(x, .4);
  else if (k == "bpm") bpm = clamp(v.asNumber(), 40., 240.);
  else if (k == "seqPlaying" && playing != v.asBool()) {
    allNotesOff();
    playing = v.asBool();
  }
}

bool V303Synth::getClockPosition(double, SequencerClockPosition& pos) const {
  if (!playing) return false;
  pos.playing = true;
  pos.frac = 1 - (clock - int(clock));
  // REP release can move the phrase relative to the free-running clock.
  pos.step = (int(clock) + (last >= 0 && !repeat ? audible-last : 0)) & 15;
  return true;
}

void V303Synth::alignClockPosition(int step, double frac, double) {
  clock = std::fmod((step & 15) + 1 - clamp(frac, 0., 1.), 16.);
  if (playing && last >= 0) {
    // Reposition a running phrase without retriggering a partial note.
    const int pair = int(clock) & ~1;
    const int next = pair + int(clock-pair >= 1+shuffle);
    if (audible == next && last == next) return;
    last = audible = next;
    gate = false;
  }
  slide = false;
}

void V303Synth::setStepRepeat(bool active, int length) {
  if (active && !repeat) {
    anchor = std::max(audible, 0);
    sub = audible >= 0 ? 1 : 0;
  }
  if (!active && repeat && repeatSlip_) audible = real;
  repeat = active ? std::clamp(length, 1, 8) : 0;
}

void V303Synth::startStep(int index) {
  int next = 0;
  // Clock edges keep swing and PPQ phase. The phrase follows the last heard note.
  const int position = last < 0 ? index : (audible + 1) & 15;
  real = (!repeat || last < 0) ? position : (real + 1) & 15;
  const bool wrapped = (repeat && repeatSlip_) ? real == 0 : (!repeat && position == 0);
  if (last >= 0 && wrapped && chain.advanceOnBarWrap(next))
    steps = slots[next];
  last = index;
  audible = position;
  if (repeat) {
    audible = (anchor + sub % repeat) & 15;
    sub = (sub + 1) % repeat;
  }
  const int bits = steps[audible];
  if (bits & 256) gate = slide = false;
  else {
    trigger(acidMidi(bits), (bits & 64) ? 1. : .65, slide && gate);
    slide = (bits & 128) != 0;
  }
}

void V303Synth::process(float* l, float* r, int n, double sr) {
  if (!l || !r || sr <= 0) return;
  const auto env = computeCircuitEnvFactors(environment, .3, .6, -.15);
  const double gain = masterVolToGain(volume);
  const double dcRate = 1 - std::exp(-100 / sr);
  // Step slides retain their original RC time, independent of live keyboard glide.
  const double seconds = playing ? .06 : (midiGlide ? .001 * glideMs : 0.);
  const double glide = seconds > 0 ? 1 - std::exp(-1 / (seconds * sr)) : 1.;
  const double normal = std::exp(-1 / ((.18 + 2.02 * decay * decay) * sr * env.envTimeMult));
  const double fast = std::exp(-5 / sr);
  // Authentic 3003 separate VCA envelope: fast ~1.5 ms attack, slow ~3.0 s gate droop independent of filter decay, crisp ~8 ms release
  const double vcaDroop = std::exp(-1 / (3.0 * sr * env.envTimeMult));
  const double attack = 1 - std::exp(-680 / sr), release = 1 - std::exp(-125 / sr);
  const double sweep = 1 - std::exp(-1 / (sr * (.006 + .04 * resonance)));
  for (int i = 0; i < n; ++i) {
    if (playing) {
      // Keep straight PPQ for the host. Delay only the odd trigger in each pair.
      const int pair = int(clock) & ~1;
      const double t = clock - pair;
      const bool odd = t >= 1 + shuffle;
      const int step = pair + int(odd);
      if (step != last) startStep(step);
      if (!slide && (odd ? (t-1-shuffle)/(1-shuffle) : t/(1+shuffle)) >= .55) gate = false;
      clock += bpm / (15 * sr);
      if (clock >= 16) clock -= 16;
    }
    pitch += glide * (target - pitch);
    meg *= accented ? fast : normal;
    if (gate) vcaEnv *= vcaDroop;
    else vcaEnv = 0;
    charge += sweep * ((accented && gate ? meg : 0.) - charge);
    amp += (gate ? attack : release) * ((gate ? vcaEnv : 0.) - amp);
    if (!gate && amp < 1e-7) amp = 0;
    const double hz = std::min(.4 * sr, 440 * std::exp2((pitch + env.pitchOffsetSemis + tune + bend - 69) / 12));
    const double fc = 35 * env.cutoffMult * std::exp2(6.6 * cutoff + 4.7 * envMod * meg + 2.3 * accent * charge + wheel);
    const double g = 1 - std::exp(-3.14159265 * std::min(.28, fc / sr));
    double sum = 0;
    for (int os = 0; os < 2; ++os) {
      phase += .5 * hz / sr;
      if (phase >= 1) phase -= 1;
      const double saw = phase * 2 - 1 - polyBlep(phase, .5 * hz / sr);
      const double osc = square ? -std::tanh(6.5 * (saw + .12 / (1 + hz / 400))) : saw;
      // Nonlinear ladder approximation. The faster final pole extends the three-pole region.
      double x = std::tanh(.55 * osc - 4.6 * resonance * poles[3]);
      for (int j = 0; j < 4; ++j) {
        poles[j] += (x - poles[j]) * std::min(.95, g * (j == 3 ? 1.9 : 1 + .02*j));
        x = poles[j];
      }
      sum += x;
    }
    dc += (sum - dc) * dcRate;
    const double y = (sum - dc) * amp * (.54 + .52 * accent * charge) * computeVoiceAmpScale(velocity);
    const float out = float(gain * (drive > 0 ? std::tanh(y * (1 + 8 * drive)) : y));
    l[i] += out;
    r[i] += out;
  }
}
}
