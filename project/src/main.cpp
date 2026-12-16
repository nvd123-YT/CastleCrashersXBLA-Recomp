// castle_crashers - ReXGlue Recompiled Project
//
// Launcher front-end (RecompLauncher-compatible, modelled on MK7Recomp):
//   castle_crashers --prepare --game=<path> --data=<path>   one-time setup:
//       verifies the user's own game files and writes {data}/prepared-584108b7
//   castle_crashers --game=<path> --data=<path> [rex options]  play:
//       --game may be the original Xbox 360 LIVE/STFS package file itself
//       (mounted directly by the runtime, no extraction needed) or a folder
//       containing default.xex. --data puts user saves/cache/logs/settings
//       under <path>/user, <path>/cache, <path>/logs, <path>/settings.toml.
//   castle_crashers --title.game_root=<folder> [rex options]   developer run
//
// Exit codes: 0 ok, 2 wrong/missing game input, 1 other failure.

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <rex/app/title_app.h>
#include <rex/input_keys.h>
#include <rex/result.h>
#include <rex/setting.h>
#include <rex/settings_registry.h>
#include <rex/ui/ui_system.h>

#include "generated/default/castle_crashers_init.h"
#include "launcher.h"
#include "pause_menu.h"

namespace {

constexpr std::string_view kTitleId = "584108B7";
constexpr std::string_view kMarkerName = "prepared-584108b7";
// Verified from the supported package (see docs/INPUT.md in the repo root).
constexpr std::string_view kExpectedPackageSha256 =
    "ed7b65a8de5a70fabd311df4e542cf21adad9a75ac568b5f0a8c404c31d41e74";
constexpr std::string_view kExpectedXexSha256 =
    "825e9c8cb951d62ce954901488c5b783349c98cc5c03bd08ea0739df3af5d9ad";

void Progress(double fraction, std::string_view what) {
  std::fprintf(stderr, "progress %.2f %.*s\n", fraction,
               static_cast<int>(what.size()), what.data());
  std::fflush(stderr);
}

std::uint32_t ReadBE32(const std::array<unsigned char, 0x400>& header,
                       std::size_t offset) {
  return (std::uint32_t{header[offset]} << 24) |
         (std::uint32_t{header[offset + 1]} << 16) |
         (std::uint32_t{header[offset + 2]} << 8) |
         std::uint32_t{header[offset + 3]};
}

// Returns 0 when the path is usable game input, 2 when it is the wrong input.
int VerifyGameInput(const std::filesystem::path& game, std::string& description) {
  std::error_code ec;
  if (std::filesystem::is_directory(game, ec)) {
    const auto xex = game / "default.xex";
    if (!std::filesystem::exists(xex, ec)) {
      std::fprintf(stderr,
                   "error: '%s' has no default.xex - point --game at the "
                   "extracted Castle Crashers folder or the LIVE package\n",
                   game.string().c_str());
      return 2;
    }
    description = "extracted folder (default.xex present)";
    return 0;
  }
  if (!std::filesystem::is_regular_file(game, ec)) {
    std::fprintf(stderr, "error: game path '%s' is not a file or folder\n",
                 game.string().c_str());
    return 2;
  }
  std::ifstream in(game, std::ios::binary);
  std::array<unsigned char, 0x400> header{};
  if (!in.read(reinterpret_cast<char*>(header.data()), header.size())) {
    std::fprintf(stderr, "error: cannot read '%s'\n", game.string().c_str());
    return 2;
  }
  const std::string magic(reinterpret_cast<const char*>(header.data()), 4);
  if (magic != "LIVE" && magic != "PIRS" && magic != "CON ") {
    std::fprintf(stderr,
                 "error: '%s' is not an Xbox 360 STFS/LIVE package "
                 "(magic '%s')\n",
                 game.string().c_str(), magic.c_str());
    return 2;
  }
  char title_id[16];
  std::snprintf(title_id, sizeof(title_id), "%08X", ReadBE32(header, 0x360));
  if (std::string_view(title_id) != kTitleId) {
    std::fprintf(stderr,
                 "error: package title id %s is not Castle Crashers (%.*s)\n",
                 title_id, static_cast<int>(kTitleId.size()), kTitleId.data());
    return 2;
  }
  char media_id[16];
  std::snprintf(media_id, sizeof(media_id), "%08X", ReadBE32(header, 0x354));
  description = std::string("LIVE package, title ") + title_id + ", media " +
                media_id;
  return 0;
}

int RunPrepare(const std::filesystem::path& game,
               const std::filesystem::path& data) {
  Progress(0.1, "Checking your Castle Crashers files");
  std::string description;
  const int rc = VerifyGameInput(game, description);
  if (rc != 0) {
    // RecompLauncher: a wrong picked file reopens the setup row.
    std::fprintf(stderr, "wrong-input game not the Castle Crashers (584108B7) Xbox 360 package/folder\n");
    return rc;
  }
  std::fprintf(stderr, "Castle Crashers input OK: %s\n", description.c_str());

  Progress(0.5, "Preparing data folder");
  std::error_code ec;
  std::filesystem::create_directories(data, ec);
  if (ec) {
    std::fprintf(stderr, "error: cannot create data folder '%s'\n",
                 data.string().c_str());
    return 1;
  }
  // Seed the settings file on first prepare (never overwrite the player's).
  // Keep in sync with config/settings.toml at the repo root; the values are
  // also the OnConfigure title-layer defaults.
  const auto settings_path = data / "settings.toml";
  if (!std::filesystem::exists(settings_path, ec)) {
    std::ofstream settings(settings_path);
    settings << "[ui]\n"
                "fullscreen = false\n"
                "window_width = 1280\n"
                "window_height = 720\n"
                "aspect_ratio = \"16:9\"\n"
                "\n[gpu]\n"
                "vsync = true\n"
                "resolution_scale_x = 2\n"
                "resolution_scale_y = 2\n"
                "anisotropic_override = 4\n"
                "\n[gpu.xenos]\n"
                "swap_post_effect = \"fxaa\"\n"
                "\n[hid]\n"
                "mnk_mode = true\n"
                "mnk_passthrough = false\n"
                "background_input = true\n"
                "vibration = true\n"
                "\n[kernel]\n"
                "license_mask = 4294967295\n";
  }
  const auto marker = data / kMarkerName;
  {
    std::ofstream out(marker);
    out << "title_id=" << kTitleId << "\n"
        << "input=" << game.string() << "\n"
        << "input_kind=" << description << "\n"
        << "expected_package_sha256=" << kExpectedPackageSha256 << "\n"
        << "expected_default_xex_sha256=" << kExpectedXexSha256 << "\n";
  }
  if (!std::filesystem::exists(marker, ec)) {
    std::fprintf(stderr, "error: cannot write prepare marker '%s'\n",
                 marker.string().c_str());
    return 1;
  }
  Progress(1.0, "Already built - press Play");
  return 0;
}

// STFS content type (big-endian u32 at 0x344), e.g. 00000002 marketplace
// content, 00009000 avatar items. Returns 0 when unreadable.
unsigned ContentTypeOf(const std::filesystem::path& package) {
  std::ifstream in(package, std::ios::binary);
  std::array<unsigned char, 0x400> header{};
  if (!in.read(reinterpret_cast<char*>(header.data()), header.size())) return 0;
  return ReadBE32(header, 0x344);
}

char HexDigit(unsigned value) {
  return "0123456789ABCDEF"[value & 0xF];
}

// Install a DLC package file into the SDK marketplace-content location:
// {user_root}/0000000000000000/<TitleID>/<ContentType>/<Name> (see ReXGlue
// "Folders and Storage"). The title id in the package header must match.
int InstallDlc(const std::filesystem::path& data,
               const std::filesystem::path& package) {
  std::string description;
  if (VerifyGameInput(package, description) != 0) {
    std::fprintf(stderr, "error: DLC package rejected: %s\n",
                 package.string().c_str());
    std::fprintf(stderr,
                 "wrong-input dlc not a Castle Crashers (584108B7) package\n");
    return 2;
  }
  unsigned content_type = ContentTypeOf(package);
  if (content_type == 0) content_type = 0x00000002;  // marketplace default
  char content_dir[16];
  for (int i = 0; i < 8; ++i) {
    content_dir[i] = HexDigit(content_type >> (28 - i * 4));
  }
  content_dir[8] = '\0';
  const auto dest = data / "user" / "0000000000000000" / kTitleId /
                    content_dir / package.filename();
  std::error_code ec;
  std::filesystem::create_directories(dest.parent_path(), ec);
  std::filesystem::copy_file(package, dest,
                             std::filesystem::copy_options::overwrite_existing,
                             ec);
  if (ec) {
    std::fprintf(stderr, "error: cannot install DLC to '%s'\n",
                 dest.string().c_str());
    return 1;
  }
  std::fprintf(stderr, "DLC installed: %s\n", dest.string().c_str());
  return 0;
}

// A single package file, or a folder tree of packages (e.g. an addon
// folder: <TitleID>/<ContentType>/<package> files). Non-package
// files in a folder (readme .txt etc.) are skipped.
int InstallDlcPath(const std::filesystem::path& data,
                   const std::filesystem::path& path) {
  std::error_code ec;
  if (!std::filesystem::is_directory(path, ec)) {
    return InstallDlc(data, path);
  }
  int installed = 0;
  for (const auto& entry :
       std::filesystem::recursive_directory_iterator(path, ec)) {
    if (!entry.is_regular_file(ec)) continue;
    std::string description;
    if (VerifyGameInput(entry.path(), description) != 0) continue;
    if (const int rc = InstallDlc(data, entry.path())) return rc;
    ++installed;
  }
  if (installed == 0) {
    std::fprintf(stderr, "wrong-input dlc no Castle Crashers packages in '%s'\n",
                 path.string().c_str());
    return 2;
  }
  return 0;
}

struct LauncherArgs {
  bool prepare = false;
  bool verify = false;
  std::string game;
  std::string data;
  std::string update;
  std::vector<std::string> dlc;
  std::vector<std::string> forwarded;
};

LauncherArgs SplitArgs(const rex::CLIArgList& args) {
  LauncherArgs out;
  const auto all = args.GetAll();
  for (std::size_t i = 0; i < all.size(); ++i) {
    const std::string_view token = all[i];
    auto value_of = [&](std::string_view name) -> std::optional<std::string> {
      if (token == name) {
        if (i + 1 < all.size() && !all[i + 1].starts_with("--")) {
          return std::string(all[++i]);
        }
        return std::string{};
      }
      if (token.starts_with(name) && token.size() > name.size() &&
          token[name.size()] == '=') {
        return std::string(token.substr(name.size() + 1));
      }
      return std::nullopt;
    };
    if (token == "--prepare") {
      out.prepare = true;
    } else if (token == "--verify") {
      out.verify = true;
    } else if (auto v = value_of("--game")) {
      out.game = *v;
    } else if (auto v = value_of("--data")) {
      out.data = *v;
    } else if (auto v = value_of("--update")) {
      out.update = *v;
    } else if (auto v = value_of("--dlc")) {
      out.dlc.push_back(*v);
    } else {
      out.forwarded.push_back(std::string(token));
    }
  }
  return out;
}

}  // namespace

// Online foundation settings (see docs/ONLINE.md). The rendezvous client
// itself is the next step; this registers the configuration surface now:
// [netplay] in settings.toml, F4 overlay, REX_NETPLAY_* env vars, or
// --netplay.rendezvous_url=... on the command line.
class NetplaySettings : public rex::SettingOwner {
 public:
  NetplaySettings() : SettingOwner("netplay") {}

  REX_SETTING(bool, enabled, false,
              "Enable online play via the rendezvous service");
  REX_SETTING(std::string, rendezvous_url, "",
              "Rendezvous service base URL (empty = LAN/direct only)");
  REX_SETTING(std::string, player_name, "Player",
              "Display name announced to sessions");
};

class CastleCrashersApp : public rex::app::TitleApp {
 public:
  CastleCrashersApp() : TitleApp("castle_crashers", GetRecompiledModule()) {}

 protected:
  // Title-layer defaults: keyboard-as-gamepad on, 2x enhanced resolution,
  // better filtering. The config file, environment and command line all
  // override these (see docs/INPUT.md and config/settings.toml).
  rex::Result<void> OnConfigure(rex::SettingsRegistry& settings) override {
    auto registered = settings.Register(netplay_);
    (void)registered;
    const auto set = [&settings](const char* name, const char* value) {
      auto result = settings.SetText(rex::SettingLayer::kTitle, name, value);
      (void)result;  // a later-registered setting keeps its value either way
    };
    set("hid.mnk_mode", "true");
    // NOT passthrough: with mnk_passthrough on, the keyboard gamepad does
    // not count as a connected controller (user 0 stays free for a pad),
    // and this title then ignores keyboard input entirely.
    set("hid.mnk_passthrough", "false");
    set("hid.background_input", "true");
    // Windowed by default (ESC pause menu or config can switch to fullscreen).
    set("ui.fullscreen", "false");
    set("ui.window_width", "1280");
    set("ui.window_height", "720");
    set("ui.aspect_ratio", "16:9");
    set("gpu.resolution_scale_x", "2");
    set("gpu.resolution_scale_y", "2");
    set("gpu.anisotropic_override", "4");
    set("gpu.xenos.swap_post_effect", "fxaa");
    // The player's own full package: report every content license bit so the
    // title runs the full game instead of the trial/demo mode it falls back
    // to when XamContentGetLicenseMask returns 0 (same approach as the
    // existing Castle Crashers ReXGlue port's base-game mode).
    set("kernel.license_mask", "4294967295");
    return rex::Ok();
  }

 private:
  NetplaySettings netplay_;

  rex::Result<void> OnInit() override {
    rex::Result<void> result = rex::app::TitleApp::OnInit();
    if (!result) return result;
    // ESC pause menu (ui.bind.pause = Escape). F4 stays the SDK settings
    // overlay; the pause menu opens it too.
    const rex::ui::OverlayConfig pause{
        "pause",
        rex::KeyChord{rex::VirtualKey::kEscape, rex::KeyModifiers::kNone},
        &castle_crashers::CreatePauseMenu};
    if (rex::ui::IUISystem* ui = FindUI()) {
      auto added = ui->AddOverlays(std::span<const rex::ui::OverlayConfig>{&pause, 1});
      (void)added;
      // Test hook (CC_TEST_OVERLAY=pause|settings): auto-open an overlay so
      // the ESC menu / settings overlay can be smoke-tested headlessly.
      if (const char* test = std::getenv("CC_TEST_OVERLAY")) {
        if (std::string_view(test) == "pause") ui->ShowOverlay("pause", true);
        if (std::string_view(test) == "settings") ui->ShowOverlay("settings", true);
      }
    }
    return rex::Ok();
  }
};

// One-shot tool paths (--verify/--prepare, wrong-input launch rejection)
// never Init the SDK app. Returning normally runs the app destructor on
// Windows, which segfaults when no Init happened (observed in CI: exit 139
// instead of 2). Flush and exit directly, like a standalone tool would.
[[noreturn]] void ToolExit(int rc) {
  std::fflush(nullptr);
  std::_Exit(rc);
}

int GameMain(CastleCrashersApp& app, const rex::CLIArgList& args) {
  std::fprintf(stderr, "castle_crashers: entry\n");
  std::fflush(stderr);
  const LauncherArgs parsed = SplitArgs(args);
  std::fprintf(stderr, "castle_crashers: args parsed prepare=%d verify=%d game='%s'\n",
               parsed.prepare ? 1 : 0, parsed.verify ? 1 : 0,
               parsed.game.c_str());
  std::fflush(stderr);
  const std::filesystem::path game = parsed.game;
  const std::filesystem::path data = parsed.data;

  if (parsed.prepare || parsed.verify) {
    if (game.empty()) {
      std::fprintf(stderr, "error: --prepare needs --game=<path>\n");
      ToolExit(2);
    }
    if (parsed.verify) {
      std::string description;
      std::fprintf(stderr, "castle_crashers: verifying input\n");
      std::fflush(stderr);
      const int rc = VerifyGameInput(game, description);
      if (rc == 0) std::fprintf(stderr, "OK: %s\n", description.c_str());
      ToolExit(rc);
    }
    const std::filesystem::path prepare_data =
        data.empty() ? std::filesystem::path(".") : data;
    for (const std::string& dlc : parsed.dlc) {
      if (const int rc = InstallDlcPath(prepare_data, dlc)) ToolExit(rc);
    }
    ToolExit(RunPrepare(game, prepare_data));
  }

  std::vector<std::string> forwarded = parsed.forwarded;
  if (!game.empty()) {
    std::string description;
    if (VerifyGameInput(game, description) != 0) ToolExit(2);
    forwarded.push_back("--title.game_root=" + game.string());
  }
  if (!parsed.update.empty()) {
    forwarded.push_back("--title.update_root=" + parsed.update);
  }
  if (!parsed.dlc.empty() && !data.empty()) {
    for (const std::string& dlc : parsed.dlc) {
      if (const int rc = InstallDlcPath(data, dlc)) ToolExit(rc);
    }
  }
  if (!data.empty()) {
    forwarded.push_back("--app.user_root=" + (data / "user").string());
    forwarded.push_back("--app.cache_root=" + (data / "cache").string());
    forwarded.push_back("--app.config_file=" +
                        (data / "settings.toml").string());
    forwarded.push_back("--app.log_root=" + (data / "logs").string());
  }
  // Visible launcher: with no game selected (and no frame-limit smoke run),
  // show the launcher window first - pick your files, Extract, then Play.
  bool has_game_root = !game.empty();
  bool smoke_run = false;
  for (const std::string& token : forwarded) {
    if (token.starts_with("--title.game_root") ||
        token.starts_with("--game_data_root")) {
      has_game_root = true;
    }
    if (token.starts_with("--perf.exit_after_frames")) smoke_run = true;
  }
  const bool launcher_mode = !has_game_root && !smoke_run;
  std::filesystem::path data_dir = data;
  if (launcher_mode && data_dir.empty()) {
    data_dir = std::filesystem::current_path() / "castle-crashers-data";
    forwarded.push_back("--app.user_root=" + (data_dir / "user").string());
    forwarded.push_back("--app.cache_root=" + (data_dir / "cache").string());
    forwarded.push_back("--app.config_file=" +
                        (data_dir / "settings.toml").string());
    forwarded.push_back("--app.log_root=" + (data_dir / "logs").string());
  }

  if (const char* env_url = std::getenv("CC_RENDEZVOUS_URL")) {
    bool explicit_url = false;
    for (const std::string& token : forwarded) {
      if (token.starts_with("--netplay.rendezvous_url")) explicit_url = true;
    }
    if (!explicit_url && env_url[0] != '\0') {
      forwarded.push_back(std::string("--netplay.rendezvous_url=") + env_url);
      forwarded.push_back("--netplay.enabled=true");
    }
  }

  const rex::CLIArgList forwarded_args =
      rex::CLIArgList::Parse(forwarded);
  if (!app.Init(forwarded_args)) {
    return app.Shutdown();
  }
  if (launcher_mode) {
    if (app.GetUI().IsHeadless()) {
      std::fprintf(stderr,
                   "error: launcher needs a window; pass --game=<path> "
                   "for headless runs\n");
      return app.Shutdown();
    }
    std::error_code ec;
    std::filesystem::create_directories(data_dir, ec);
    castle_crashers::LauncherState state;
    state.data_dir = data_dir;
    state.game_text = game.string();
    state.update_text = parsed.update;
    if (!parsed.dlc.empty()) state.dlc_text = parsed.dlc.front();
    // The unique_ptr AddDialog form owns the dialog and removes it once
    // Draw() returns false (Play/Quit inside the launcher).
    app.GetUI().AddDialog(
        std::unique_ptr<rex::ui::IDialog>(new castle_crashers::LauncherDialog(
            app.GetUI(), state)));
    while (!state.play_requested && app.RunFrame()) {
    }
    if (!state.play_requested) {
      return app.Shutdown();
    }
    auto set_root = rex::GetSettingsRegistry().SetText(
        rex::SettingLayer::kTitle, "title.game_root", state.play_root);
    (void)set_root;
    if (!state.update_text.empty()) {
      auto set_update = rex::GetSettingsRegistry().SetText(
          rex::SettingLayer::kTitle, "title.update_root", state.update_text);
      (void)set_update;
    }
    if (!state.dlc_text.empty()) {
      InstallDlcPath(data_dir, state.dlc_text);
    }
    std::fprintf(stderr, "launcher: playing %s\n", state.play_root.c_str());
  }
  if (app.LaunchTitle()) {
    app.Run();
  }
  return app.Shutdown();
}

REX_TITLE_APP_MAIN(CastleCrashersApp, GameMain)
