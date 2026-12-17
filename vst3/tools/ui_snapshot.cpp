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

  // Add 5 routes to macro1 so the new independent per-macro vertical scrollbar is exercised!
  app.model().addNextVisibleMacro();
  app.model().addNextVisibleMacro();
  app.model().addModRoute("macro1", "vuno106.cutoff");
  app.model().addModRoute("macro1", "vuno106.resonance");
  app.model().addModRoute("macro1", "vuno106.envAmt");
  app.model().addModRoute("macro1", "vuno106.subLevel");
  app.model().addModRoute("macro1", "vuno106.pwmAmt");
  app.model().addModRoute("velocity", "vuno106.envAmt");
  app.model().addModRoute("modWheel", "vuno106.lfoFilterAmt");
  app.model().setMacroValue(1, 0.62);

  constexpr int W = 1200;
  constexpr int H = 718;

  int saved = 0;
  // 1. All 14 instruments at 100% (1200x718)
  for (const auto& im : app.model().instruments()) {
    app.setTab(VibeVolt::Ui::WorkspaceTab::Synth);
    app.setOverlay(VibeVolt::Ui::OverlayKind::None);
    app.setMacroDrawerOpen(false);
    app.model().setActiveInstrument(im.id);
    if (renderPng(app, W, H, outDir / ("panel_" + im.id + ".png"))) {
      ++saved;
    }
  }

  // 2. Key interactive views & overlays
  app.model().setActiveInstrument("vuno106");
  app.setTab(VibeVolt::Ui::WorkspaceTab::Synth);
  app.setMacroDrawerOpen(true);
  if (renderPng(app, W, H, outDir / "view_macros_drawer.png")) ++saved;
  app.setMacroDrawerOpen(false);

  // Preset Browser overlay
  app.model().setActiveInstrument("vuno106");
  app.setOverlay(VibeVolt::Ui::OverlayKind::PresetBrowser);
  if (renderPng(app, W, H, outDir / "view_preset_browser.png")) ++saved;
  // Exercise the real right-mouse-button path on a factory preset row.
  app.onMouseMove(250.0, 185.0, {});
  app.onMouseDown(250.0, 185.0, 1, {});
  app.onMouseUp(250.0, 185.0, 1, {});
  if (renderPng(app, W, H, outDir / "view_preset_browser_tags.png")) ++saved;
  app.setOverlay(VibeVolt::Ui::OverlayKind::None);

  // Exercise live preset search input and keyboard filtering.
  app.setOverlay(VibeVolt::Ui::OverlayKind::PresetBrowser);
  app.setPresetSearchQuery("bass");
  if (renderPng(app, W, H, outDir / "view_preset_browser_search.png")) ++saved;
  app.setOverlay(VibeVolt::Ui::OverlayKind::None);

  // Rich PPM Value & Mod Editor context menu
  app.model().setActiveInstrument("vuno106");
  app.openParamContextMenu(380.0, 220.0, "vuno106.cutoff");
  if (renderPng(app, W, H, outDir / "view_context_menu.png")) ++saved;
  app.onMouseDown(20.0, 20.0, 0, {});

  // Instrument Picker overlay (live playing dots + Mute + [X] Unload DSP)
  app.model().setInstrumentParam("shlol", "seqPlaying", VibeVolt::Dsp::ParamVal::fromBool(true));
  app.model().setInstrumentParam("d808", "seqPlaying", VibeVolt::Dsp::ParamVal::fromBool(true));
  app.model().setChannelDspEnabled("ovxa", false);
  app.setOverlay(VibeVolt::Ui::OverlayKind::InstrumentPicker);
  if (renderPng(app, W, H, outDir / "view_instrument_picker.png")) ++saved;
  app.setOverlay(VibeVolt::Ui::OverlayKind::None);

  // SH LOL Active Playing Pills in TopBar + 1 IDLE badge + HIDDEN Keyboard Dock
  app.model().setActiveInstrument("shlol");
  app.setKeyboardMode(VibeVolt::Ui::KeyboardMode::Hidden);
  if (renderPng(app, W, H, outDir / "view_shlol_playing_hidden.png")) ++saved;
  app.setKeyboardMode(VibeVolt::Ui::KeyboardMode::Full);

  // Hover tooltip over instrument picker
  app.model().setActiveInstrument("vuno106");
  app.simulateHover(190.0, 18.0);
  if (renderPng(app, W, H, outDir / "view_hover_tooltip.png")) ++saved;
  app.onMouseLeave();

  // XD7 4x4 foreground algorithm picker
  app.model().setActiveInstrument("xd7");
  app.setOverlay(VibeVolt::Ui::OverlayKind::Xd7AlgPicker);
  if (renderPng(app, W, H, outDir / "view_xd7_4x4_picker.png")) ++saved;
  app.setOverlay(VibeVolt::Ui::OverlayKind::None);

  // Settings overlay (categorized main view -> Theme Gallery -> v41 Changelog)
  app.model().setActiveInstrument("modelv");
  app.setOverlay(VibeVolt::Ui::OverlayKind::Settings);
  app.setSettingsAppearanceOpen(false);
  if (renderPng(app, W, H, outDir / "view_settings.png")) ++saved;
  app.setSettingsAppearanceOpen(true);
  if (renderPng(app, W, H, outDir / "view_settings_appearance.png")) ++saved;
  app.setSettingsAppearanceOpen(false);
  renderPng(app, W, H, outDir / "view_settings.png");
  // Click current version history button near the bottom-right of the main Settings popover.
  app.onMouseDown(1135.0, 601.0, 0, {});
  app.onMouseUp(1130.0, 519.0, 0, {});
  if (renderPng(app, W, H, outDir / "view_settings_changelog.png")) ++saved;
  app.setSettingsAppearanceOpen(false);
  app.setOverlay(VibeVolt::Ui::OverlayKind::None);

  // FX Rack (MASTER MIX) & Mixer 16
  app.model().setActiveInstrument("vuno106");
  app.setFxMasterMode(true);
  app.setTab(VibeVolt::Ui::WorkspaceTab::FxRack);
  if (renderPng(app, W, H, outDir / "view_fx_rack.png")) ++saved;
  app.setTab(VibeVolt::Ui::WorkspaceTab::Mixer);
  if (renderPng(app, W, H, outDir / "view_mixer16.png")) ++saved;

  // Dual-Deck Ring Theme B + Side Panel mode
  app.setTab(VibeVolt::Ui::WorkspaceTab::Synth);
  app.model().setActiveInstrument("modelv");
  app.themes().setActiveLayout("theme-c-dualdeck");
  app.themes().setSidebarMode(VibeVolt::Ui::SidebarMode::SidePanel);
  if (renderPng(app, W, H, outDir / "view_dualdeck_sidebar.png")) ++saved;

  // v41.2 PBR & Minimalist Themes (with translucent LED under-glow MIN-MAX modulation & crisp bounds)
  app.themes().setActiveLayout("theme-a-hardware");
  app.themes().setSidebarMode(VibeVolt::Ui::SidebarMode::TopRetractable);
  app.model().addModRoute("macro1", "modelv.cutoff");
  app.model().addModRoute("macro1", "modelv.emphasis");
  app.model().addModRoute("macro1", "xpanda.vcfFreq");
  app.model().addModRoute("macro1", "xpanda.vcfRes");
  app.model().addModRoute("macro1", "mvs20.lpfCutoff");
  app.model().addModRoute("macro2", "mvs20.lpfCutoff");
  app.model().addModRoute("macro1", "mvs20.lpfPeak");
  app.model().addModRoute("macro1", "mvs20.hpfCutoff");

  app.model().setActiveInstrument("vuno106");
  app.themes().setActivePack("builtin-obsidian-3d");
  if (renderPng(app, W, H, outDir / "view_theme_obsidian3d.png")) ++saved;

  app.model().setActiveInstrument("strina");
  if (renderPng(app, W, H, outDir / "view_theme_obsidian3d_strina.png")) ++saved;

  app.model().setActiveInstrument("modelv");
  if (renderPng(app, W, H, outDir / "view_theme_obsidian3d_modelv.png")) ++saved;

  app.model().setActiveInstrument("modelv");
  app.themes().setActivePack("builtin-gunmetal-3d");
  if (renderPng(app, W, H, outDir / "view_theme_gunmetal3d_modelv.png")) ++saved;

  app.model().setActiveInstrument("mvs20");
  app.themes().setMultiMacroMode(VibeVolt::Ui::MultiMacroColorMode::WhiteLed);
  if (renderPng(app, W, H, outDir / "view_mvs20_gunmetal.png")) ++saved;

  app.model().setActiveInstrument("xpanda");
  if (renderPng(app, W, H, outDir / "view_theme_gunmetal3d.png")) ++saved;

  // v41.3 Monolith Matte: White LED + Dots AND 1/N Split Colors verification
  app.model().setActiveInstrument("vuno106");
  app.themes().setActivePack("builtin-monolith-matte");
  app.themes().setMultiMacroMode(VibeVolt::Ui::MultiMacroColorMode::WhiteLed);
  if (renderPng(app, W, H, outDir / "view_theme_monolith.png")) ++saved;

  app.model().setActiveInstrument("mvs20");
  app.themes().setMultiMacroMode(VibeVolt::Ui::MultiMacroColorMode::SplitColors);
  if (renderPng(app, W, H, outDir / "view_theme_monolith_mvs20.png")) ++saved;
  app.themes().setMultiMacroMode(VibeVolt::Ui::MultiMacroColorMode::WhiteLed);

  // Remaining Classic Themes
  app.model().setActiveInstrument("vuno106");
  app.themes().setActivePack("builtin-bakelite-1974");
  if (renderPng(app, W, H, outDir / "view_theme_bakelite.png")) ++saved;
  app.themes().setActivePack("builtin-silver-hifi");
  if (renderPng(app, W, H, outDir / "view_theme_silver.png")) ++saved;
  app.themes().setActivePack("builtin-cyber-matrix");
  if (renderPng(app, W, H, outDir / "view_theme_cyber.png")) ++saved;

  // v43.2 Theme Showcase: Cryo Glass Lab (3D PBR + Dosis + frosted keybed/pads) & Pixel Terminal (dark 2px grid + per-synth colors)
  app.model().setActiveInstrument("vuno106");
  app.themes().setActivePack("builtin-cryo-glass");
  if (renderPng(app, W, H, outDir / "view_theme_cryo.png")) ++saved;
  app.model().setActiveInstrument("vdsv");
  if (renderPng(app, W, H, outDir / "view_theme_cryo_vdsv.png")) ++saved;
  app.setTab(VibeVolt::Ui::WorkspaceTab::FxRack);
  if (renderPng(app, W, H, outDir / "view_theme_cryo_fx.png")) ++saved;
  app.setTab(VibeVolt::Ui::WorkspaceTab::Synth);

  app.model().setActiveInstrument("profit5");
  app.themes().setActivePack("builtin-bios-pixel");
  if (renderPng(app, W, H, outDir / "view_theme_bios.png")) ++saved;
  app.model().setActiveInstrument("vdsv");
  if (renderPng(app, W, H, outDir / "view_theme_bios_vdsv.png")) ++saved;
  app.setTab(VibeVolt::Ui::WorkspaceTab::FxRack);
  if (renderPng(app, W, H, outDir / "view_theme_bios_fx.png")) ++saved;
  app.setTab(VibeVolt::Ui::WorkspaceTab::Synth);

  // Forgebit (Hardpixel Industrial) showcase across distinct per-instrument colorschemes
  app.themes().setActivePack("builtin-forgebit");
  app.model().setActiveInstrument("xpanda");
  if (renderPng(app, W, H, outDir / "view_theme_forgebit_xpanda.png")) ++saved;
  app.model().setActiveInstrument("vuno106");
  if (renderPng(app, W, H, outDir / "view_theme_forgebit_vuno106.png")) ++saved;
  app.model().setActiveInstrument("vdsv");
  if (renderPng(app, W, H, outDir / "view_theme_forgebit_vdsv.png")) ++saved;
  app.setTab(VibeVolt::Ui::WorkspaceTab::FxRack);
  if (renderPng(app, W, H, outDir / "view_theme_forgebit_fx.png")) ++saved;
  app.setTab(VibeVolt::Ui::WorkspaceTab::Synth);
  app.themes().setActivePack("");

  // Scale verification: 75% (900x538) and 150% (1800x1077)
  app.model().setActiveInstrument("carp2600");
  if (renderPng(app, 900, 539, outDir / "scale_75_carp2600.png")) ++saved;
  if (renderPng(app, 1800, 1077, outDir / "scale_150_carp2600.png")) ++saved;

  std::printf("Rendered %d PNG snapshots to %s\n", saved, outDir.string().c_str());
  return 0;
}
