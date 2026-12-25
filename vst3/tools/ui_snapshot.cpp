#include <chrono>
#include <cstdio>
#include <algorithm>
#include <cstdlib>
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

  if (const char* theme = std::getenv("VIBEVOLT_THEME")) app.themes().setActivePack(theme);

  constexpr int W = 1200;
  constexpr int H = 718;

  if (std::getenv("VIBEVOLT_BENCH")) {  // czas klatki: pierwsze otwarcie panelu i kolejne klatki animacji
    BLImage img(W, H, BL_FORMAT_PRGB32);
    app.setViewportSize(W, H);
    double sum = 0, worst = 0, open = 0;
    for (const auto& im : app.model().instruments()) {
      app.model().setActiveInstrument(im.id);
      auto frame = [&] {
        const auto t0 = std::chrono::steady_clock::now();
        app.render(img);
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
      };
      const double first = frame();
      if (std::string(std::getenv("VIBEVOLT_BENCH")) == "frames") {  // pętla do podglądu, kursor przechodzi nad gniazdami
        for (int i = 0; i < 48; ++i) {
          app.onMouseMove(1090.0, 80.0 + i * 11.0, {});
          for (int k = 0; k < 7; ++k) app.tick(0.01);
          char name[64]{};
          std::snprintf(name, sizeof(name), "%s_%02d.png", im.id.c_str(), i);
          renderPng(app, W, H, outDir / name);
        }
        continue;
      }
      double mean = 0;
      for (int i = 0; i < 48; ++i) { app.tick(0.07); mean += frame() / 48.0; }
      std::printf("%-10s first %6.1f ms  frame %5.2f ms\n", im.id.c_str(), first, mean);
      sum += mean / double(app.model().instruments().size());
      worst = std::max(worst, mean);
      open = std::max(open, first);
    }
    std::printf("mean %.2f ms, worst %.2f ms, slowest first %.1f ms\n", sum, worst, open);
    return 0;
  }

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

  // SH-LOL Active Playing Pills in TopBar + 1 IDLE badge + HIDDEN Keyboard Dock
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
  if (std::getenv("VIBEVOLT_CONFIG_PATH")) {  // klik zapisuje konfiguracje, wiec tylko na podstawionym pliku
    const std::string before = app.themes().activePackId();
    app.themes().setActivePack("builtin-forgebit");
    for (const char* want : {"builtin-forgebit-new", "builtin-forgebit"}) {
      renderPng(app, W, H, outDir / "view_settings_appearance_click.png");
      app.onMouseMove(1152, 210, {});
      app.onMouseDown(1152, 210, 0, {});
      app.onMouseUp(1152, 210, 0, {});
      std::printf("Forgebit switch -> %s (%s)\n", app.themes().activePackId().c_str(), app.themes().activePackId() == want ? "ok" : "FAIL");
    }
    // Przełącznik ruchu NOVABIT: klatki mają się różnić tylko, gdy jest włączony.
    app.themes().setActivePack("builtin-novabit");
    auto moves = [&] {
      std::vector<std::vector<uint8_t>> shots;
      for (int i = 0; i < 2; ++i) {
        BLImage img(W, H, BL_FORMAT_PRGB32);
        app.render(img);
        BLImageData d{};
        img.get_data(&d);
        const auto* px = static_cast<const uint8_t*>(d.pixel_data);
        shots.emplace_back(px, px + size_t(d.stride) * 600);
        for (int k = 0; k < 6; ++k) app.tick(0.07);
      }
      return shots[0] != shots[1];
    };
    for (const bool want : {true, false, true}) {
      app.onMouseMove(948, 244, {});
      const bool got = moves();
      std::printf("NOVABIT motion %s (%s)\n", got ? "on" : "off", got == want ? "ok" : "FAIL");
      app.onMouseDown(948, 244, 0, {});
      app.onMouseUp(948, 244, 0, {});
    }
    app.onMouseDown(948, 244, 0, {});
    app.onMouseUp(948, 244, 0, {});
    app.themes().setActivePack("builtin-cyber-matrix");
    app.setOverlay(VibeVolt::Ui::OverlayKind::None);
    renderPng(app, W, H, outDir / "view_vector_key.png");
    for (double x : {545.0, 580.0}) {
      app.onMouseDown(x, x < 560.0 ? 700.0 : 650.0, 0, {});
      renderPng(app, W, H, outDir / (x < 560.0 ? "view_vector_key_white.png" : "view_vector_key_black.png"));
      app.onMouseUp(x, 700.0, 0, {});
    }
    app.setOverlay(VibeVolt::Ui::OverlayKind::Settings);
    app.themes().setActivePack(before);
  }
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
  app.themes().setActivePack("builtin-obsidian-3d");  // usunięty: ma przejść na Cockpit
  if (app.themes().activePackId() != "builtin-cockpit") return 1;
  if (renderPng(app, W, H, outDir / "view_theme_cockpit.png")) ++saved;

  app.model().setActiveInstrument("strina");
  if (renderPng(app, W, H, outDir / "view_theme_cockpit_strina.png")) ++saved;

  app.model().setActiveInstrument("modelv");
  if (renderPng(app, W, H, outDir / "view_theme_cockpit_modelv.png")) ++saved;

  app.model().setActiveInstrument("modelv");
  app.themes().setActivePack("builtin-gunmetal-3d");
  if (renderPng(app, W, H, outDir / "view_theme_gunmetal3d_modelv.png")) ++saved;

  app.model().setActiveInstrument("mvs20");
  app.themes().setMultiMacroMode(VibeVolt::Ui::MultiMacroColorMode::WhiteLed);
  if (renderPng(app, W, H, outDir / "view_mvs20_gunmetal.png")) ++saved;

  app.model().setActiveInstrument("xpanda");
  if (renderPng(app, W, H, outDir / "view_theme_gunmetal3d.png")) ++saved;

  // Cockpit: skale, dymek, menu, wybór instrumentu, widoki wspólne i jasna obudowa.
  app.themes().setActivePack("builtin-cockpit");
  app.model().setActiveInstrument("vuno106");
  for (int pct : {75, 150}) {
    if (renderPng(app, W * pct / 100, H * pct / 100, outDir / ("view_cockpit_scale_" + std::to_string(pct) + ".png"))) ++saved;
  }
  app.setViewportSize(W, H);
  app.simulateHover(190.0, 18.0);
  if (renderPng(app, W, H, outDir / "view_cockpit_tooltip.png")) ++saved;
  app.onMouseLeave();
  app.openParamContextMenu(380.0, 220.0, "vuno106.cutoff");
  if (renderPng(app, W, H, outDir / "view_cockpit_menu.png")) ++saved;
  app.onMouseDown(20.0, 20.0, 0, {});
  app.setOverlay(VibeVolt::Ui::OverlayKind::InstrumentPicker);
  if (renderPng(app, W, H, outDir / "view_cockpit_layers.png")) ++saved;
  app.setOverlay(VibeVolt::Ui::OverlayKind::None);
  app.setTab(VibeVolt::Ui::WorkspaceTab::FxRack);
  if (renderPng(app, W, H, outDir / "view_cockpit_fx.png")) ++saved;
  app.setTab(VibeVolt::Ui::WorkspaceTab::Synth);
  for (const std::string pack : {"cockpit", "volt", "cyber-matrix", "novabit"}) {
    app.themes().setActivePack("builtin-" + pack);
    for (const char* id : {"wc259", "v303"}) {
      app.model().setActiveInstrument(id);
      for (int side = 0; side < 2; ++side) {  // przełącznik jasna/ciemna w rogu płyty
        if (renderPng(app, W, H, outDir / (std::string("view_") + pack + "_" + id + (side ? "_light.png" : "_dark.png")))) ++saved;
        app.onMouseMove(1177.0, 89.0, {});
        app.onMouseDown(1177.0, 89.0, 0, {});
        app.onMouseUp(1177.0, 89.0, 0, {});
        app.onMouseLeave();
      }
    }
  }

  // NOVABIT: gniazdo otwierające się pod kursorem, dymek, menu i skale okna.
  app.themes().setActivePack("builtin-novabit");
  app.model().setActiveInstrument("mvs20");
  if (renderPng(app, W, H, outDir / "view_novabit_jack_far.png")) ++saved;
  app.onMouseMove(1085.0, 241.0, {});
  for (int i = 0; i < 20; ++i) app.tick(0.03);
  if (renderPng(app, W, H, outDir / "view_novabit_jack_near.png")) ++saved;
  app.onMouseLeave();
  app.model().setActiveInstrument("vuno106");
  app.simulateHover(190.0, 18.0);
  if (renderPng(app, W, H, outDir / "view_novabit_tooltip.png")) ++saved;
  app.onMouseLeave();
  app.openParamContextMenu(380.0, 220.0, "vuno106.cutoff");
  if (renderPng(app, W, H, outDir / "view_novabit_menu.png")) ++saved;
  app.onMouseDown(20.0, 20.0, 0, {});
  app.setOverlay(VibeVolt::Ui::OverlayKind::None);
  app.setVunoExtendedView(true);
  if (renderPng(app, W, H, outDir / "view_novabit_vuno_ext.png")) ++saved;
  app.setVunoExtendedView(false);
  app.model().setActiveInstrument("vdsv");
  app.setVdsVExtendedView(true);
  if (renderPng(app, W, H, outDir / "view_novabit_vdsv_ext.png")) ++saved;
  app.setVdsVExtendedView(false);
  app.model().setActiveInstrument("vuno106");
  for (int pct : {75, 150}) if (renderPng(app, W * pct / 100, H * pct / 100, outDir / ("view_novabit_scale_" + std::to_string(pct) + ".png"))) ++saved;
  app.setViewportSize(W, H);

  // VOLT: every instrument, both routing views and the layer picker.
  app.themes().setActivePack("builtin-volt");
  app.setTab(VibeVolt::Ui::WorkspaceTab::Synth);
  app.setOverlay(VibeVolt::Ui::OverlayKind::None);
  app.setMacroDrawerOpen(false);
  for (const auto& im : app.model().instruments()) {
    app.model().setActiveInstrument(im.id);
    if(renderPng(app,W,H,outDir/("view_volt_"+im.id+".png"))) ++saved;
  }
  app.model().setActiveInstrument("vuno106");
  app.simulateHover(190.0,18.0);
  if(renderPng(app,W,H,outDir/"view_volt_tooltip.png")) ++saved;
  app.onMouseLeave();
  app.openParamContextMenu(380.0, 220.0, "vuno106.cutoff");
  if(renderPng(app,W,H,outDir/"view_volt_menu.png")) ++saved;
  app.onMouseDown(20.0, 20.0, 0, {});
  app.setOverlay(VibeVolt::Ui::OverlayKind::None);
  for(int pct : {75,85,125,150}) {
    if(renderPng(app,W*pct/100,H*pct/100,outDir/("view_volt_scale_"+std::to_string(pct)+".png"))) ++saved;
  }
  app.setViewportSize(W,H);
  app.setMacroDrawerOpen(true);
  if(renderPng(app,W,H,outDir/"view_volt_mod.png")) ++saved;
  app.setMacroDrawerOpen(false);
  app.model().setMidiPin("xd7",true);
  app.setOverlay(VibeVolt::Ui::OverlayKind::InstrumentPicker);
  if(renderPng(app,W,H,outDir/"view_volt_layers.png")) ++saved;
  app.themes().setActivePack("builtin-forgebit");
  if(renderPng(app,W,H,outDir/"view_volt_layers_forgebit.png")) ++saved;
  app.themes().setActivePack("");
  if(renderPng(app,W,H,outDir/"view_volt_layers_default.png")) ++saved;
  app.themes().setActivePack("builtin-volt");
  app.setOverlay(VibeVolt::Ui::OverlayKind::None);
  app.model().setMidiPin("xd7",false);
  app.setTab(VibeVolt::Ui::WorkspaceTab::FxRack);
  if(renderPng(app,W,H,outDir/"view_volt_fx.png")) ++saved;
  app.onMouseDown(1105, 122, 0, {});
  app.onMouseUp(1105, 122, 0, {});
  if (!renderPng(app, W, H, outDir / "delay_pairs.png")) return 1;
  ++saved;
  app.onKeyDown(27, 0, {});
  app.setTab(VibeVolt::Ui::WorkspaceTab::Mixer);
  if(renderPng(app,W,H,outDir/"view_volt_mixer.png")) ++saved;
  app.setTab(VibeVolt::Ui::WorkspaceTab::Synth);
  app.model().setActiveInstrument("mvs20");
  app.themes().setMultiMacroMode(VibeVolt::Ui::MultiMacroColorMode::SplitColors);
  if(renderPng(app,W,H,outDir/"view_volt_split.png")) ++saved;
  app.themes().setMultiMacroMode(VibeVolt::Ui::MultiMacroColorMode::WhiteLed);

  // Remaining Classic Themes
  app.model().setActiveInstrument("vuno106");
  app.themes().setActivePack("builtin-bakelite-1974");
  if (renderPng(app, W, H, outDir / "view_theme_bakelite.png")) ++saved;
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

  // Stress both layouts at capacity, with duplicate labels and a high slot.
  app.setMacroDrawerOpen(true);
  app.setModScopeGlobal(true);
  app.setModSectionTab(VibeVolt::Ui::ModSectionTab::CtrlMacros);
  while (app.model().occupiedMacros() < VibeVolt::Ui::StudioModel::MAX_MACROS)
    if (app.model().addNextVisibleMacro() < 1) return 1;
  for (int n : {1, 2, 128}) app.model().renameMacro(n, "CHARACTER");
  for (const char* pack : {"builtin-volt", "builtin-forgebit", "builtin-cockpit",
                            "builtin-gunmetal-3d", "builtin-bakelite-1974",
                            "builtin-cyber-matrix", "builtin-cryo-glass", "builtin-bios-pixel", "builtin-novabit"}) {
    app.themes().setActivePack(pack);
    app.setModMultiRow(true);
    if (!renderPng(app, W, H, outDir / (std::string("macro_grid_") + pack + ".png"))) return 1;
    ++saved;
  }
  app.setModMultiRow(false);
  if (!renderPng(app, 900, 539, outDir / "macro_row_75.png")) return 1;
  ++saved;

  app.onMouseWheel(216, 302, 1000, 0, {});
  if (!renderPng(app, 900, 539, outDir / "macro_last_75.png")) return 1;
  ++saved;
  app.setModMultiRow(true);
  if (!renderPng(app, W, H, outDir / "macro_grid_start.png")) return 1;
  ++saved;
  app.onMouseWheel(288, 245, 0, -1000, {});
  if (!renderPng(app, W, H, outDir / "macro_grid_last.png")) return 1;
  ++saved;

  struct MeterBridge : VibeVolt::Ui::IHostBridge {
    bool supportsExternalInput() const override { return true; }
    std::shared_ptr<VibeVolt::Dsp::UiTelemetry> tel = std::make_shared<VibeVolt::Dsp::UiTelemetry>();
    std::shared_ptr<VibeVolt::Dsp::UiTelemetry> getTelemetry() const override { return tel; }
    void sendDspMessage(const std::string&) override {}
    void sendParamEdit(uint32_t, double) override {}
    void syncStateToHost(const std::string&) override {}
    void requestWindowResize(int, int) override {}
  } meter;
  {  // pady HEX-V: trzy układy zależne od liczby, spoczynek i fala po uderzeniu
    auto kit = std::make_unique<VibeVolt::Ui::UiApp>(&meter);
    kit->themes().setActivePack("builtin-novabit");
    kit->model().setActiveInstrument("vdsv");
    const char* extra[] = {"ride", "crash", "clap", "oh", "china", "rim", "snare", "kick", "splash"};
    size_t added = 0;
    for (size_t want : {7u, 10u, 16u}) {
      while (kit->model().vdsvActivePads().size() < want && added < std::size(extra)) kit->model().addVdsVPadFromTemplate(extra[added++]);
      const auto pads = kit->model().vdsvActivePads();
      const std::string name = "view_pads_" + std::to_string(pads.size());
      if (renderPng(*kit, W, H, outDir / (name + ".png"))) ++saved;
      kit->model().triggerDrumPad("vdsv", pads[1].id);
      renderPng(*kit, W, H, outDir / (name + "_hit.png"));
      kit->tick(0.08);
      kit->model().triggerDrumPad("vdsv", pads.back().id);
      renderPng(*kit, W, H, outDir / (name + "_hit.png"));
      kit->tick(0.12);
      if (renderPng(*kit, W, H, outDir / (name + "_hit.png"))) ++saved;
      for (int i = 0; i < 10; ++i) kit->tick(0.1);
      // Błysk ma wywołać także krok sekwencera i nuta MIDI, a cisza nie.
      auto shot = [&](double dt) {
        BLImage img(W, H, BL_FORMAT_PRGB32);
        kit->render(img);
        kit->tick(dt);
        kit->render(img);
        BLImageData d{};
        img.get_data(&d);
        long long sum = 0;
        for (int y = 80; y < 520; ++y) { const auto* p = static_cast<const uint8_t*>(d.pixel_data) + intptr_t(y) * d.stride; for (int x = 40; x < 2000; ++x) sum += p[x]; }
        return sum;
      };
      const auto ch = size_t(VibeVolt::Dsp::telemetryChannelIndex("vdsv"));
      kit->model().setDrumStep("vdsv", pads[0].id, 5, true);
      auto loop = [&] { for (int i = 0; i < 13; ++i) kit->tick(0.25); kit->tick(0.01); };  // z klatką 0,1 s pełna pętla, więc oddech tła jest w tej samej fazie
      const long long calm = shot(0.1);
      loop();
      meter.tel->seqStep[ch] = 5;
      const long long seq = shot(0.1);
      meter.tel->seqStep[ch] = -1;
      loop();
      meter.tel->lastMidiNote = pads[2].midiNote;
      ++meter.tel->lastMidiSeq;
      const long long midi = shot(0.1);
      loop();
      const long long rest = shot(0.1);
      std::printf("pads %zu: sequencer %s, midi %s, rest %s\n", pads.size(), seq > calm + 30000 ? "ok" : "FAIL", midi > calm + 30000 ? "ok" : "FAIL", std::llabs(rest - calm) < 20000 ? "ok" : "FAIL");
      if (seq <= calm + 30000 || midi <= calm + 30000 || std::llabs(rest - calm) >= 20000) std::printf("%lld %lld %lld %lld\n", calm, seq, midi, rest);
      if (std::getenv("VIBEVOLT_PADFRAMES")) {  // pętla do podglądu: dwa takty po 24 klatki
        for (size_t p = 0; p < pads.size(); ++p) for (int s = 0; s < 16; ++s) kit->model().setDrumStep("vdsv", pads[p].id, s, (s * 5 + int(p) * 3) % 16 < (p < 3 ? 3 : 2));
        for (int i = 0; i < 64; ++i) {
          meter.tel->seqStep[ch] = (i / 2) % 16;
          char file[64]{};
          std::snprintf(file, sizeof(file), "pads%zu_%02d.png", pads.size(), i);
          renderPng(*kit, W, H, outDir / file);
          kit->tick(0.0525);
        }
        meter.tel->seqStep[ch] = -1;
      }
    }
  }
  auto mixer = std::make_unique<VibeVolt::Ui::UiApp>(&meter);
  mixer->setTab(VibeVolt::Ui::WorkspaceTab::Mixer);
  meter.tel->extPeakL = .78f;
  meter.tel->extPeakR = .42f;
  using Route = VibeVolt::Dsp::UiTelemetry::ExtRoute;
  for (const char* pack : {"builtin-volt", "builtin-forgebit", "builtin-cockpit",
                           "builtin-gunmetal-3d", "builtin-bakelite-1974",
                           "builtin-cyber-matrix", "builtin-cryo-glass", "builtin-bios-pixel", "builtin-novabit"}) {
    mixer->themes().setActivePack(pack);
    for (auto route : {Route::Master, Route::SoloMuted}) {
      meter.tel->extRoute = route;
      meter.tel->bridgeSlot = 8;
      meter.tel->bridgeReturn = route == Route::SoloMuted;
      const auto name = std::string("extin_") + pack + (route == Route::Master ? ".png" : "_muted.png");
      if (!renderPng(*mixer, W, H, outDir / name)) return 1;
      ++saved;
    }
  }

  meter.tel->extRoute = Route::Master;
  meter.tel->bridgeReturn = false;
  mixer->themes().setActivePack("builtin-volt");
  auto click = [&](double x, double y) {
    mixer->onMouseMove(x,y,{});
    mixer->onMouseDown(x,y,0,{});
    mixer->onMouseUp(x,y,0,{});
  };
  if (!renderPng(*mixer,W,H,outDir/"bridge_all.png")) return 1;
  click(430,57);
  if (!renderPng(*mixer,W,H,outDir/"bridge_bank_b.png")) return 1;
  click(788,57);
  if (mixer->activeFxScope() != "extin") return 1;
  if (!renderPng(*mixer,W,H,outDir/"bridge_input_fx.png")) return 1;
  saved += 3;

  std::printf("Rendered %d PNG snapshots to %s\n", saved, outDir.string().c_str());
  return 0;
}
