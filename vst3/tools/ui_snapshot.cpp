#include "../src/ui/UiApp.h"

#include <blend2d/blend2d.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static bool renderPng(VibeVolt::Ui::UiApp& app, int w, int h, const fs::path& outPath) {
  BLImage img(w, h, BL_FORMAT_PRGB32);
  app.setViewportSize(w, h);
  app.render(img);
  BLImageCodec codec;
  codec.find_by_name("PNG");
  return img.write_to_file(outPath.string().c_str(), codec) == BL_SUCCESS;
}

int main(int argc, char** argv) {
  fs::path outDir = (argc >= 2) ? fs::path(argv[1]) : fs::path("ui-snapshots");
  std::error_code ec;
  fs::create_directories(outDir, ec);

  VibeVolt::Ui::UiApp app(nullptr);

  // Add a sample macro + velocity route so MACROS drawer & knob mod arcs are exercised
  app.model().addNextVisibleMacro();
  app.model().addNextVisibleMacro();
  app.model().addModRoute("macro1", "vuno106.cutoff");
  app.model().addModRoute("velocity", "vuno106.envAmt");
  app.model().addModRoute("modWheel", "vuno106.lfoFilterAmt");
  app.model().setMacroValue(1, 0.62);

  int saved = 0;
  // 1. All 14 instruments at 100% (1200x680)
  for (const auto& im : app.model().instruments()) {
    app.setTab(VibeVolt::Ui::WorkspaceTab::Synth);
    app.setOverlay(VibeVolt::Ui::OverlayKind::None);
    app.setMacroDrawerOpen(false);
    app.model().setActiveInstrument(im.id);
    if (renderPng(app, 1200, 680, outDir / ("panel_" + im.id + ".png"))) {
      ++saved;
    }
  }

  // 2. Key interactive views & overlays
  app.model().setActiveInstrument("vuno106");
  app.setTab(VibeVolt::Ui::WorkspaceTab::Synth);
  app.setMacroDrawerOpen(true);
  if (renderPng(app, 1200, 680, outDir / "view_macros_drawer.png")) ++saved;
  app.setMacroDrawerOpen(false);

  // Preset Browser overlay (category headers + Export/Import + visible vertical scrollbar)
  app.model().setActiveInstrument("vuno106");
  app.setOverlay(VibeVolt::Ui::OverlayKind::PresetBrowser);
  if (renderPng(app, 1200, 680, outDir / "view_preset_browser.png")) ++saved;
  app.setOverlay(VibeVolt::Ui::OverlayKind::None);

  // Rich PPM Value & Mod Editor context menu (showing canonical ID, VST3 #, inline routes)
  app.model().setActiveInstrument("vuno106");
  app.openParamContextMenu(380.0, 220.0, "vuno106.cutoff");
  if (renderPng(app, 1200, 680, outDir / "view_context_menu.png")) ++saved;
  app.onMouseDown(20.0, 20.0, 0, {}); // dismiss context menu

  // Instrument Picker overlay (live playing dots + Mute + DSP Power buttons)
  app.model().setInstrumentParam("shlol", "seqPlaying", VibeVolt::Dsp::ParamVal::fromBool(true));
  app.model().setInstrumentParam("d808", "seqPlaying", VibeVolt::Dsp::ParamVal::fromBool(true));
  app.model().setChannelDspEnabled("ovxa", false);
  app.setOverlay(VibeVolt::Ui::OverlayKind::InstrumentPicker);
  if (renderPng(app, 1200, 680, outDir / "view_instrument_picker.png")) ++saved;
  app.setOverlay(VibeVolt::Ui::OverlayKind::None);

  // SH LOL Active Playing Pills in TopBar + 1 DSP OFF badge + full SH LOL Seq + MINI Keyboard Dock
  app.model().setActiveInstrument("shlol");
  app.setKeyboardMode(VibeVolt::Ui::KeyboardMode::Mini);
  if (renderPng(app, 1200, 680, outDir / "view_shlol_playing_mini.png")) ++saved;
  app.setKeyboardMode(VibeVolt::Ui::KeyboardMode::Full);

  // Hover tooltip over instrument picker (proves hardware description bubble!)
  app.model().setActiveInstrument("vuno106");
  app.simulateHover(190.0, 18.0);
  if (renderPng(app, 1200, 680, outDir / "view_hover_tooltip.png")) ++saved;
  app.onMouseLeave();

  // XD7 4x4 foreground algorithm picker
  app.model().setActiveInstrument("xd7");
  app.setOverlay(VibeVolt::Ui::OverlayKind::Xd7AlgPicker);
  if (renderPng(app, 1200, 680, outDir / "view_xd7_4x4_picker.png")) ++saved;
  app.setOverlay(VibeVolt::Ui::OverlayKind::None);

  // Settings overlay (with quiet v29 version footer) + expandable Changelog view
  app.model().setActiveInstrument("modelv");
  app.setOverlay(VibeVolt::Ui::OverlayKind::Settings);
  if (renderPng(app, 1200, 680, outDir / "view_settings.png")) ++saved;
  // Click the understated "v33 · CHANGES" button at bottom-right of Settings popover (pop: x=782..1190, y=40..566)
  app.onMouseDown(1134.0, 547.0, 0, {});
  app.onMouseUp(1134.0, 547.0, 0, {});
  if (renderPng(app, 1200, 680, outDir / "view_settings_changelog.png")) ++saved;
  app.setOverlay(VibeVolt::Ui::OverlayKind::None);

  // v31: Lemons VDS-V 12-pad honeycomb hex kit, 16-pad 4x4 kit, and full-width EXTENDED Deck
  app.setTab(VibeVolt::Ui::WorkspaceTab::Synth);
  app.model().setActiveInstrument("vdsv");
  app.model().addVdsVPadFromTemplate("oh");
  app.model().addVdsVPadFromTemplate("ride");
  app.model().addVdsVPadFromTemplate("crash");
  app.model().addVdsVPadFromTemplate("china");
  app.model().addVdsVPadFromTemplate("splash");
  app.drumEditVoice("vdsv") = "p9"; // Ride
  if (renderPng(app, 1200, 680, outDir / "view_vdsv_12pads.png")) ++saved;

  app.setVdsVExtendedView(true);
  if (renderPng(app, 1200, 680, outDir / "view_vdsv_extended_deck.png")) ++saved;
  app.setVdsVExtendedView(false);

  app.model().addVdsVPadFromTemplate("clap");
  app.model().addVdsVPadFromTemplate("rim");
  app.model().addVdsVPadFromTemplate("snare");
  app.model().addVdsVPadFromTemplate("kick");
  if (renderPng(app, 1200, 680, outDir / "view_vdsv_16pads.png")) ++saved;

  // FX Rack: TAR + +24dB Boost + 2290 Duck Delaying Delay
  app.model().setFxParam("global", "driveEnabled", VibeVolt::Dsp::ParamVal::fromBool(true));
  app.model().setFxParam("global", "driveModel", VibeVolt::Dsp::ParamVal::fromString("tar_dist"));
  app.model().setFxParam("global", "driveBoost", VibeVolt::Dsp::ParamVal::fromNumber(24.0));
  app.model().setFxParam("global", "driveAmount", VibeVolt::Dsp::ParamVal::fromNumber(0.78));
  app.model().setFxParam("global", "driveTone", VibeVolt::Dsp::ParamVal::fromNumber(0.35));
  app.model().setFxParam("global", "driveMix", VibeVolt::Dsp::ParamVal::fromNumber(1.0));
  app.model().setFxParam("global", "delayEnabled", VibeVolt::Dsp::ParamVal::fromBool(true));
  app.model().setFxParam("global", "delayModel", VibeVolt::Dsp::ParamVal::fromString("duck_2290"));
  app.model().setFxParam("global", "delayPingPong", VibeVolt::Dsp::ParamVal::fromBool(true));
  app.setTab(VibeVolt::Ui::WorkspaceTab::FxRack);
  if (renderPng(app, 1200, 680, outDir / "view_fx_rack.png")) ++saved;

  // FX Rack: New Bitcrusher 1–16b + +12dB Boost
  app.model().setFxParam("global", "driveModel", VibeVolt::Dsp::ParamVal::fromString("bitcrusher"));
  app.model().setFxParam("global", "driveBoost", VibeVolt::Dsp::ParamVal::fromNumber(12.0));
  app.model().setFxParam("global", "driveAmount", VibeVolt::Dsp::ParamVal::fromNumber(0.65));
  app.model().setFxParam("global", "driveTone", VibeVolt::Dsp::ParamVal::fromNumber(0.35));
  app.model().setFxParam("global", "driveBias", VibeVolt::Dsp::ParamVal::fromNumber(0.45));
  if (renderPng(app, 1200, 680, outDir / "view_fx_bitcrusher_boost.png")) ++saved;

  // Mixer 14 (with OV-Xa powered DSP OFF & SH LOL/808 playing)
  app.setTab(VibeVolt::Ui::WorkspaceTab::Mixer);
  if (renderPng(app, 1200, 680, outDir / "view_mixer14.png")) ++saved;

  // Dual-Deck Ring Theme B + Side Panel mode (showing Mute + DSP Power in sidebar!)
  app.setTab(VibeVolt::Ui::WorkspaceTab::Synth);
  app.model().setActiveInstrument("modelv");
  app.themes().setActiveLayout("theme-c-dualdeck");
  app.themes().setSidebarMode(VibeVolt::Ui::SidebarMode::SidePanel);
  if (renderPng(app, 1200, 680, outDir / "view_dualdeck_sidebar.png")) ++saved;

  // Scale verification: 75% (900x510) and 150% (1800x1020)
  app.themes().setActiveLayout("theme-a-hardware");
  app.themes().setSidebarMode(VibeVolt::Ui::SidebarMode::TopRetractable);
  app.model().setActiveInstrument("carp2600");
  if (renderPng(app, 900, 510, outDir / "scale_75_carp2600.png")) ++saved;
  if (renderPng(app, 1800, 1020, outDir / "scale_150_carp2600.png")) ++saved;

  std::printf("Rendered %d PNG snapshots to %s\n", saved, outDir.string().c_str());
  return 0;
}
