#pragma once

#include <blend2d/blend2d.h>

namespace VibeVolt::Ui {

// Instance-owned procedural 3D PBR sprite baker.
// Generates high-resolution, supersampled, physically shaded 3D hardware sprites
// (knobs, sculpted concave fader caps, countersunk hex screws, and brushed metal plates)
// with real 3D heightfield surface normals, anisotropic radial brushed metal, GGX specular,
// ambient occlusion, and true Gaussian-blurred downward cast shadows.
//
// CRITICAL: Strictly instance-owned inside ThemeEngine (NEVER static BLImage) so Windows
// DLL unload / DAW reload (FreeLibrary) never hits a static Blend2D teardown race.
class PbrSpriteBank {
public:
  PbrSpriteBank() = default;

  // 160x160 baked 3D PBR CNC knob sprites (center at 80, 76; knob body radius 54px; full shadow + socket)
  const BLImage& knobObsidian() const;
  const BLImage& knobSilver() const;
  const BLImage& knobTitanium() const;
  const BLImage& knobChroma() const;
  const BLImage& knobCryo() const;

  // 96x72 baked 3D sculpted concave vertical fader cap (body centered at 48, 30; soft downward cast shadow)
  const BLImage& faderCapVert(bool silver) const;
  const BLImage& faderCapTitaniumVert() const;
  const BLImage& faderCapChromaVert() const;
  const BLImage& faderCapCryoVert() const;

  // 72x96 baked 3D sculpted concave horizontal fader cap (body centered at 36, 44; soft downward cast shadow)
  const BLImage& faderCapHoriz(bool silver) const;
  const BLImage& faderCapTitaniumHoriz() const;
  const BLImage& faderCapChromaHoriz() const;
  const BLImage& faderCapCryoHoriz() const;

  // 128x64 baked 3D sculpted concave hardware push-switch / toggle cap
  const BLImage& switchCapPbr(bool pressed) const;

  // 64x64 baked 3D countersunk hex-nut 3.5mm patch jack socket
  const BLImage& jackSocketPbr() const;

  // 48x48 baked 3D countersunk Allen hex socket screw
  const BLImage& hexScrew(bool silver) const;

  // 512x256 seamless high-definition directional brushed anodized & micro-blasted titanium metal textures
  const BLImage& brushedObsidianTile() const;
  const BLImage& brushedGunmetalTile() const;
  const BLImage& microBlastedTitaniumTile() const;
  const BLImage& chromaSatinTile() const;
  const BLImage& cryoFrostTile() const;

  // Soft 128x128 radial LED bloom sprite (white premultiplied Gaussian halo, tinted via mask/fill)
  const BLImage& softGlowSprite() const;

private:
  void bakeKnob(BLImage& out, bool silverCap) const;
  void bakeKnobTitanium(BLImage& out) const;
  void bakeKnobChroma(BLImage& out) const;
  void bakeKnobCryo(BLImage& out) const;
  void bakeFaderCapVert(BLImage& out, bool silver) const;
  void bakeFaderCapTitaniumVert(BLImage& out) const;
  void bakeFaderCapChromaVert(BLImage& out) const;
  void bakeFaderCapCryoVert(BLImage& out) const;
  void bakeFaderCapHoriz(BLImage& out, bool silver) const;
  void bakeFaderCapTitaniumHoriz(BLImage& out) const;
  void bakeFaderCapChromaHoriz(BLImage& out) const;
  void bakeFaderCapCryoHoriz(BLImage& out) const;
  void bakeSwitchCap(BLImage& out, bool pressed) const;
  void bakeJackSocket(BLImage& out) const;
  void bakeHexScrew(BLImage& out, bool silver) const;
  void bakeBrushedMetalTile(BLImage& out, bool gunmetal) const;
  void bakeMicroBlastedTitaniumTile(BLImage& out) const;
  void bakeChromaSatinTile(BLImage& out) const;
  void bakeCryoFrostTile(BLImage& out) const;
  void bakeSoftGlow(BLImage& out) const;

  mutable BLImage knobObsidian_;
  mutable bool hasKnobObsidian_ = false;
  mutable BLImage knobSilver_;
  mutable bool hasKnobSilver_ = false;
  mutable BLImage knobTitanium_;
  mutable bool hasKnobTitanium_ = false;
  mutable BLImage knobChroma_;
  mutable bool hasKnobChroma_ = false;
  mutable BLImage knobCryo_;
  mutable bool hasKnobCryo_ = false;

  mutable BLImage faderVertDark_;
  mutable bool hasFaderVertDark_ = false;
  mutable BLImage faderVertSilver_;
  mutable bool hasFaderVertSilver_ = false;
  mutable BLImage faderVertTitanium_;
  mutable bool hasFaderVertTitanium_ = false;
  mutable BLImage faderVertChroma_;
  mutable bool hasFaderVertChroma_ = false;
  mutable BLImage faderVertCryo_;
  mutable bool hasFaderVertCryo_ = false;

  mutable BLImage faderHorizDark_;
  mutable bool hasFaderHorizDark_ = false;
  mutable BLImage faderHorizSilver_;
  mutable bool hasFaderHorizSilver_ = false;
  mutable BLImage faderHorizTitanium_;
  mutable bool hasFaderHorizTitanium_ = false;
  mutable BLImage faderHorizChroma_;
  mutable bool hasFaderHorizChroma_ = false;
  mutable BLImage faderHorizCryo_;
  mutable bool hasFaderHorizCryo_ = false;

  mutable BLImage switchCapUp_;
  mutable bool hasSwitchCapUp_ = false;
  mutable BLImage switchCapDown_;
  mutable bool hasSwitchCapDown_ = false;

  mutable BLImage jackSocket_;
  mutable bool hasJackSocket_ = false;

  mutable BLImage screwDark_;
  mutable bool hasScrewDark_ = false;
  mutable BLImage screwSilver_;
  mutable bool hasScrewSilver_ = false;

  mutable BLImage brushedObsidian_;
  mutable bool hasBrushedObsidian_ = false;
  mutable BLImage brushedGunmetal_;
  mutable bool hasBrushedGunmetal_ = false;
  mutable BLImage microBlastedTitanium_;
  mutable bool hasMicroBlastedTitanium_ = false;
  mutable BLImage chromaSatin_;
  mutable bool hasChromaSatin_ = false;
  mutable BLImage cryoFrost_;
  mutable bool hasCryoFrost_ = false;

  mutable BLImage softGlow_;
  mutable bool hasSoftGlow_ = false;
};

} // namespace VibeVolt::Ui
