// castle_crashers - visible launcher window (shown when no --game is given).
//
// Flow: pick your own Castle Crashers package file (or extracted folder) ->
// Extract (bundled tools/rexglue unpacks the LIVE package into the data
// folder) -> Play. Last choices persist in {data}/launcher.toml.
#pragma once

#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <rex/ui/ui_system.h>

namespace castle_crashers {

struct LauncherState {
  std::filesystem::path data_dir;
  std::string game_text;
  std::string update_text;
  std::string dlc_text;
  bool play_requested = false;
  std::string play_root;
};

class LauncherDialog : public rex::ui::DialogBase {
 public:
  LauncherDialog(rex::ui::IUISystem& ui, LauncherState& state);
  bool Draw(ImGuiIO& io) override;
  bool WantsExclusiveInput() const override { return true; }

 private:
  void Log(std::string line);
  void BrowseInto(char* buffer, std::size_t size, std::string& field,
                  const char* title);
  void StartExtract();
  void PollExtract();
  bool GameInputLooksValid() const;
  std::filesystem::path ExtractDest() const;
  void SaveState() const;

  rex::ui::IUISystem& ui_;
  LauncherState& state_;
  std::vector<std::string> log_;
  std::mutex log_mutex_;
  bool extracting_ = false;
  bool extract_done_ = false;
  int extract_exit_ = -1;
  char game_buffer_[1024] = {};
  char update_buffer_[1024] = {};
  char dlc_buffer_[1024] = {};
};

}  // namespace castle_crashers
