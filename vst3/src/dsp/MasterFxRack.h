#pragma once

#include "DspCommon.h"
#include "FxDefaults.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace VibeVolt::Dsp {

enum class DriveModelId : uint8_t {
  Tape1073 = 0,
  TarDist,
  Ivanez808,
  BigMuv,
  GrossDsv,
  AloneVentaur,
  VuzzFace,
  GrossHmv,
  TubeAmp,
  WestFold,
  Vpc60,
  Bitcrusher,
};

enum class ModModelId : uint8_t {
  Chorus = 0,
  DimensionV,
  Ensemble,
  Vutron2Phase,
  SmallStoneVaser,
  Flanger,
};

enum class DelayModelId : uint8_t {
  SpaceVibe201 = 0,
  MemoryVanVvd,
  P3Evoplex,
  Duck2290,
  OilContainer,
  Digital,
};

enum class ReverbModelId : uint8_t {
  Hall224 = 0,
  Plate140,
  SpringTank3,
  VrsRoom,
  ShimmerVerb,
  AmbientSpace,
  Gated80s,
};

enum class EqModelId : uint8_t {
  Console4000v = 0,
  Vqp1aTube,
  Eq550v,
  CleanDigital,
};

enum class CompModelId : uint8_t {
  VBusVca = 0,
  LaVaOpto,
  V176Fet,
};



/**
 * Circuit-Modeled Studio Master & Channel FX Rack (1:1 port of src/dsp/fx/masterRack.ts):
 * 1. Analog Saturation / Stompbox Drive (1073 Vape, TAR, VS-808, Large Muffin, GROSS DS-V,
 *    Clown Ventaur, Vuzz Face, GROSS HM-V, Triode Tube, Wavefolder, VPC60 12-bit, Bitcrusher)
 * 2. Vintage Analog Modulation (GROSS CE-V Chorus, Dimension V, Volina 3-Phase Ensemble,
 *    Moot Ron 2Phase, Pebble Vaser, VXR Flanger)
 * 3. Vintage Delays (Space Vibe 201 3-Head Tape, Deluxe Memory Van VVD MN3005, V3 Evoplex,
 *    2290 Duck Delay Dynamic Ducking, Oil Container)
 * 4. Schematic-Modeled Reverbs (224 Concert Hall Dattorro Hall, 140 Steel Plate,
 *    3-Spring Tank Dispersive 3-Spring, VRS Wood Room, Shimmer)
 * 5. Studio Console EQ (4000V, VQP1A Tube Trick, 550 Proportion V Prop-Q)
 * 6. Bus Compressor (V-Bus, LA-VA Dual-Release Opto, V176 FET) + Brickwall Limiter
 */
class MasterFxRack {
public:
  // Non-destructive A/B rack bypass (preserves all individual FX states and parameters)
  bool fxBypass = false;

  // 1. Drive / Saturation
  bool driveEnabled = false;
  DriveModelId driveModel = DriveModelId::Tape1073;
  double driveAmount = 0.25;
  double driveTone = 0.55;
  double driveBias = 0.5;
  double driveBoost = 0.0; // Pre-gain input boost in dB (0..24 dB)
  double driveMix = 1.0;

  // 2. Vintage Modulation
  double syncBpm = 120.0;
  bool modEnabled = false;
  ModModelId modMode = ModModelId::Chorus;
  double modRate = 0.28;
  bool modRateSync = false;
  double modRateHzOverride = 0.0; // >0 overrides knob (0.01..500 Hz via manual entry); 0 = use knob (0.05..20 Hz)
  double modDepth = 0.45;
  double modFeedback = 0.35;
  double modMix = 0.45;

  // 3. Iconic Delay
  bool delayEnabled = false;
  DelayModelId delayModel = DelayModelId::SpaceVibe201;
  double delayTimeL = 0.375;
  bool delayTimeLSync = false;
  double delayTimeR = 0.5;
  bool delayTimeRSync = false;
  bool delayLink = false;
  bool delayPingPong = true;
  double delayFeedback = 0.38;
  double delayDamp = 0.55;
  double delayFlutter = 0.18;
  double delayMix = 0.24;

  // 4. Schematic-Accurate Reverb
  bool reverbEnabled = false;
  ReverbModelId reverbModel = ReverbModelId::Hall224;
  double reverbPreDelay = 0.018;
  double reverbSize = 0.62;
  double reverbDecay = 0.65;
  double reverbDamp = 0.45;
  double reverbWidth = 0.85;
  double reverbMix = 0.28;

  // 5. Console EQ & Bus Compressor
  bool eqEnabled = true;
  EqModelId eqModel = EqModelId::Console4000v;
  double eqLowDb = 0.0;
  double eqMidDb = 0.0;
  double eqHighDb = 0.0;

  bool compEnabled = true;
  CompModelId compModel = CompModelId::VBusVca;
  double compThreshold = 0.78;
  double compRatio = 1.0;
  double compMakeup = 1.0;

  enum class FxStageId : uint8_t {
    Drive = 0,
    Mod = 1,
    Delay = 2,
    Reverb = 3,
    Eq = 4,
    Comp = 5,
  };

  std::array<FxStageId, 6> chainOrder = {
      FxStageId::Drive, FxStageId::Mod, FxStageId::Delay,
      FxStageId::Reverb, FxStageId::Eq, FxStageId::Comp};

  static std::array<FxStageId, 6> parseChainOrder(std::string_view csv) noexcept;
  static std::string formatChainOrder(const std::array<FxStageId, 6>& order);

  double masterGain = 1.0;
  // Rack OUTPUT belongs to the compressor card and is bypassed with it. The global rack
  // turns this off, because there masterGain is also the mixer's MASTER fader.
  bool outputFollowsComp = true;
  double outputGain() const noexcept { return (!compEnabled && outputFollowsComp) ? 1.0 : masterGain; }

  // External FX loop, set by the host for the duration of one render call. The signal before
  // stage `pos` (0..6, 6 = after the last one) leaves through send* and is replaced by ret*.
  struct LoopTap {
    float* sendL = nullptr;
    float* sendR = nullptr;
    const float* retL = nullptr;
    const float* retR = nullptr;
    int pos = 0;
    double mix = 1.0; // 1 = only the returned signal, 0 = only what was sent
  };
  LoopTap loop{};
  double loopMix_ = 1.0; // smoothed loop.mix

  MasterFxRack() = default;

  void setParam(const std::string& key, const ParamVal& value);
  void setParams(const ParamMap& params);
  void reset();
  void releaseMemory();
  bool isCleanBypass() const noexcept;
  bool hasTailActivity() const noexcept;
  void process(float* bufL, float* bufR, int numSamples, double sampleRate);

private:
  static constexpr int kModLen = 4096;
  static constexpr int kModMask = 4095;
  static constexpr int kDlyLen = 262144;
  static constexpr int kDlyMask = 262143;
  static constexpr int kDatMask = 16383;
  static constexpr std::array<int, 8> kFdnBaseLens = {1499, 1789, 2087, 2393, 2741, 3109, 3499, 3917};
  static constexpr std::array<int, 4> kDatDiffLens = {142, 107, 379, 277};

  void ensureModBufs();
  void ensureDelayBufs();
  void ensureReverbBufs();

  void resetDriveState() noexcept;
  void resetModState() noexcept;
  void resetDelayState() noexcept;
  void resetReverbState() noexcept;

  double readModLinear(const std::vector<float>& buf, double delaySamples) const noexcept;
  double readDlyLinear(const std::vector<float>& buf, double delaySamples) const noexcept;
  double computeMaxTailSec() const noexcept;

  // 1. Drive state
  double driveLpL_ = 0.0;
  double driveLpR_ = 0.0;
  double driveHpL_ = 0.0;
  double driveHpR_ = 0.0;
  double driveMidHpL_ = 0.0;
  double driveMidHpR_ = 0.0;
  double driveToneLpL_ = 0.0;
  double driveToneLpR_ = 0.0;
  double driveSlewL_ = 0.0;
  double driveSlewR_ = 0.0;
  double driveHmLpL_ = 0.0;
  double driveHmLpR_ = 0.0;
  double driveHmBpL_ = 0.0;
  double driveHmBpR_ = 0.0;
  double driveHmLowIc1L_ = 0.0;
  double driveHmLowIc2L_ = 0.0;
  double driveHmLowIc1R_ = 0.0;
  double driveHmLowIc2R_ = 0.0;
  double driveHmPkIc1L_ = 0.0;
  double driveHmPkIc2L_ = 0.0;
  double driveHmPkIc1R_ = 0.0;
  double driveHmPkIc2R_ = 0.0;
  double drivePrevInL_ = 0.0;
  double drivePrevInR_ = 0.0;
  double driveFuzzEnvL_ = 0.0;
  double driveFuzzEnvR_ = 0.0;
  double driveAutoInEnv_ = 0.0;
  double driveAutoOutEnv_ = 0.0;
  double driveAutoGain_ = 1.0;
  double lofiHoldL_ = 0.0;
  double lofiHoldR_ = 0.0;
  int lofiCounter_ = 0;
  double crushPhase_ = 0.0;

  // 2. Modulation state (lazy-allocated delay buffers)
  std::vector<float> modBufL_;
  std::vector<float> modBufR_;
  int modWrite_ = 0;
  double modLfo_ = 0.0;
  double modLfo2_ = 0.0;
  double modFbL_ = 0.0;
  double modFbR_ = 0.0;
  double modBbdLpL_ = 0.0;
  double modBbdLpR_ = 0.0;
  std::array<double, 6> phaserL_{};
  std::array<double, 6> phaserR_{};
  double phaserGL_ = -0.7;
  double phaserGR_ = -0.7;

  // 3. Delay state (lazy-allocated delay buffers)
  std::vector<float> dlyBufL_;
  std::vector<float> dlyBufR_;
  int dlyWrite_ = 0;
  double dlyLpL_ = 0.0;
  double dlyLpR_ = 0.0;
  double dlyHpL_ = 0.0;
  double dlyHpR_ = 0.0;
  double dlyBumpL_ = 0.0;
  double dlyBumpR_ = 0.0;
  double dlyWowPhase_ = 0.0;
  double dlyFlutterPhase_ = 0.0;
  double dlyDuckEnv_ = 0.0;
  double dlyCurSampL_ = 0.0;
  double dlyCurSampR_ = 0.0;
  bool dlySlewInit_ = false;

  // 4. Reverb state (lazy-allocated buffers)
  std::vector<float> preDelayBufL_;
  std::vector<float> preDelayBufR_;
  int preWrite_ = 0;

  // 8-channel FDN (VRS Wood Room)
  std::array<std::vector<float>, 8> fdnBufs_;
  std::array<double, 8> fdnTaps_{};
  std::array<int, 8> fdnWrites_{};
  std::array<double, 8> fdnDampStates_{};
  double revLfo_ = 0.0;

  // Dattorro Figure-8 Tank (224 Concert Hall / 140 Steel Plate / Shimmer)
  std::array<std::vector<float>, 4> datDiffL_;
  std::array<std::vector<float>, 4> datDiffR_;
  std::array<int, 4> datDiffWL_{};
  std::array<int, 4> datDiffWR_{};
  std::vector<float> datTankApA1_;
  std::vector<float> datTankApA2_;
  std::vector<float> datTankApB1_;
  std::vector<float> datTankApB2_;
  std::vector<float> datTankDelA1_;
  std::vector<float> datTankDelA2_;
  std::vector<float> datTankDelB1_;
  std::vector<float> datTankDelB2_;
  int datWrite_ = 0;
  double datLpA_ = 0.0;
  double datLpB_ = 0.0;
  double datDcA_ = 0.0;
  double datDcB_ = 0.0;

  // +12st / +24st Shimmer Dual-Grain Pitch Shifter for Shimmer
  std::vector<float> shimBufL_;
  std::vector<float> shimBufR_;
  int shimWrite_ = 0;
  double shimPhase_ = 0.0;
  double shimPhase2_ = 0.0;
  double revGateEnv_ = 0.0;
  int revGateHold_ = 0;

  // 3-Spring Tank 3-Spring Dispersive Tank
  std::array<double, 12> springApZ_{};
  std::array<double, 12> springApZ2_{};
  std::array<std::vector<float>, 3> springBufs_;
  int springWrite_ = 0;
  std::array<double, 3> springLp_{};
  std::array<double, 3> springHp_{};

  // 5. Console EQ & Bus Compressor state
  double eqLowL_ = 0.0;
  double eqLowR_ = 0.0;
  double eqMidLpL_ = 0.0;
  double eqMidLpR_ = 0.0;
  double eqMidHpL_ = 0.0;
  double eqMidHpR_ = 0.0;
  double eqHighL_ = 0.0;
  double eqHighR_ = 0.0;
  double eqVqp1aDipL_ = 0.0;
  double eqVqp1aDipR_ = 0.0;

  double compEnv_ = 0.0;
  double compOptoSlowEnv_ = 0.0;

  // Tail tracking state
  int64_t tailFramesRemaining_ = 0;
  double lastTailPeak_ = 0.0;
  int64_t quietTailSamples_ = 0;
};

} // namespace VibeVolt::Dsp
