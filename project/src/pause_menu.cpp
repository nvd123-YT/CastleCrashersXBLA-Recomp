// castle_crashers - ESC pause menu overlay.
//
// ESC toggles this menu (ui.bind.pause, default Escape). While it is open it
// blocks game input (WantsExclusiveInput). From here the player can open the
// SDK settings overlay (F4, every cvar), toggle the common live switches,
// save settings to the config file, restart the game/process, or quit.
//
// All actions are deferred to OnClose(): opening another overlay or
// restarting from inside Draw() mutates UI/overlay state while the UI system
// is still drawing this dialog, which crashed the settings overlay.

#include "pause_menu.h"

#include <array>
#include <cstring>

#include <imgui.h>

#include <rex/app/app.h>
#include <rex/setting.h>
#include <rex/settings_registry.h>

namespace castle_crashers {
namespace {

bool GetBoolSetting(const char* name, bool fallback) {
  auto* setting = rex::GetSettingsRegistry().Find(name).value_or(nullptr);
  if (!setting) return fallback;
  const std::string text = setting->GetText();
  return text == "true" || text == "True" || text == "TRUE" || text == "1";
}

void SetBoolSetting(const char* name, bool value) {
  // Runtime layer: works while the title runs, and is what SaveSettings()
  // persists into the config file.
  auto result = rex::GetSettingsRegistry().SetText(
      rex::SettingLayer::kRuntime, name, value ? "true" : "false");
  (void)result;
}

class PauseMenu : public rex::ui::DialogBase {
 public:
  explicit PauseMenu(rex::ui::IUISystem& ui) : ui_(ui) {}

  bool Draw(ImGuiIO& /*io*/) override {
    ImGui::Begin("Castle Crashers - Paused", nullptr,
                 ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::TextUnformatted("ESC pause menu");
    ImGui::Separator();

    bool closing = false;
    if (ImGui::Button("Resume")) {
      closing = true;
    }
    if (ImGui::Button("Settings (all options, F4)")) {
      pending_ = PendingAction::kOpenSettings;
      closing = true;
    }

    ImGui::Separator();
    bool vsync = GetBoolSetting("gpu.vsync", true);
    if (ImGui::Checkbox("VSync", &vsync)) SetBoolSetting("gpu.vsync", vsync);
    bool mute = GetBoolSetting("apu.mute", false);
    if (ImGui::Checkbox("Mute audio", &mute)) SetBoolSetting("apu.mute", mute);
    bool mnk = GetBoolSetting("hid.mnk_mode", true);
    if (ImGui::Checkbox("Keyboard as gamepad", &mnk))
      SetBoolSetting("hid.mnk_mode", mnk);
    bool fullscreen = GetBoolSetting("ui.fullscreen", false);
    if (ImGui::Checkbox("Fullscreen", &fullscreen))
      SetBoolSetting("ui.fullscreen", fullscreen);

    ImGui::Separator();
    ImGui::TextWrapped(
        "Resolution scale and other restart-required settings live in the "
        "Settings overlay (F4); use Save & restart there, or the button "
        "below.");
    if (ImGui::Button("Save settings & restart")) {
      pending_ = PendingAction::kSaveAndRestart;
      closing = true;
    }
    if (ImGui::Button("Restart game")) {
      pending_ = PendingAction::kRestart;
      closing = true;
    }
    if (ImGui::Button("Quit")) {
      pending_ = PendingAction::kQuit;
      closing = true;
    }

    ImGui::Separator();
    if (DrawControls()) closing = true;
    ImGui::TextUnformatted(
        "Controller: any SDL/XInput pad, plug in or pair any time - it "
        "joins automatically. Keyboard and pad work together; remap the "
        "pad itself in Steam Input. F4 = all settings (press F4 again to "
        "close it), Backtick console, F7 achievements.");
    ImGui::End();
    return !closing;
  }

  void OnClose() override {
    switch (pending_) {
      case PendingAction::kOpenSettings:
        ui_.ShowOverlay("settings", true);
        break;
      case PendingAction::kSaveAndRestart: {
        auto saved = rex::app::SaveSettings();
        (void)saved;
        rex::app::RequestRestart();
        break;
      }
      case PendingAction::kRestart:
        rex::app::RequestRestart();
        break;
      case PendingAction::kQuit:
        rex::app::RequestShutdown(0);
        break;
      case PendingAction::kCloseSettings:
        ui_.ShowOverlay("settings", false);
        break;
      case PendingAction::kNone:
        break;
    }
    pending_ = PendingAction::kNone;
  }

  bool WantsExclusiveInput() const override { return true; }

 private:
  // Keyboard-as-gamepad bindings (hid.keybind_*). Type new values such as
  // "Space", "B" or "Shift+Up" and press Enter; chords/lists use commas.
  // Applied live at the runtime layer and saved with SaveSettings().
  // Returns true when the pause menu should close (action deferred to OnClose).
  bool DrawControls() {
    struct Row {
      const char* label;
      const char* setting;
    };
    static constexpr std::array<Row, 14> kRows{{
        {"A (jump/confirm)", "hid.keybind_a"},
        {"B (block/cancel)", "hid.keybind_b"},
        {"X (attack)", "hid.keybind_x"},
        {"Y (magic)", "hid.keybind_y"},
        {"Left shoulder", "hid.keybind_left_shoulder"},
        {"Right shoulder", "hid.keybind_right_shoulder"},
        {"Left trigger", "hid.keybind_left_trigger"},
        {"Right trigger", "hid.keybind_right_trigger"},
        {"Back", "hid.keybind_back"},
        {"Start", "hid.keybind_start"},
        {"Move up", "hid.keybind_lstick_up"},
        {"Move down", "hid.keybind_lstick_down"},
        {"Move left", "hid.keybind_lstick_left"},
        {"Move right", "hid.keybind_lstick_right"},
    }};
    ImGui::TextUnformatted("Keyboard controls (Enter applies):");
    for (std::size_t i = 0; i < kRows.size(); ++i) {
      RowState& state = rows_[i];
      std::string current;
      if (auto* setting =
              rex::GetSettingsRegistry().Find(kRows[i].setting).value_or(nullptr)) {
        current = setting->GetText();
      }
      if (!state.initialized || (!state.editing && current != state.synced)) {
        std::strncpy(state.buffer, current.c_str(), sizeof(state.buffer) - 1);
        state.buffer[sizeof(state.buffer) - 1] = '\0';
        state.synced = current;
        state.initialized = true;
      }
      ImGui::PushID(static_cast<int>(i));
      ImGui::SetNextItemWidth(190.0f);
      const bool editing =
          ImGui::InputText(kRows[i].label, state.buffer, sizeof(state.buffer),
                           ImGuiInputTextFlags_EnterReturnsTrue);
      state.editing = ImGui::IsItemActive();
      if (editing) {
        auto result = rex::GetSettingsRegistry().SetText(
            rex::SettingLayer::kRuntime, kRows[i].setting, state.buffer);
        (void)result;
        state.synced = state.buffer;
      }
      ImGui::PopID();
    }
    if (ImGui::Button("Reset keyboard controls to defaults")) {
      for (const Row& row : kRows) {
        if (auto* setting =
                rex::GetSettingsRegistry().Find(row.setting).value_or(nullptr)) {
          auto result = setting->Reset();
          (void)result;
        }
      }
      for (RowState& state : rows_) state.initialized = false;
    }
    ImGui::TextWrapped(
        "D-pad defaults to Shift+arrows (hid.keybind_dpad_* in F4). "
        "Settings overlay: press F4 again to close it.");
    if (ImGui::Button("Close settings overlay (F4)")) {
      pending_ = PendingAction::kCloseSettings;
      return true;
    }
    return false;
  }

  struct RowState {
    char buffer[64] = {};
    std::string synced;
    bool initialized = false;
    bool editing = false;
  };
  std::array<RowState, 14> rows_{};
  enum class PendingAction {
    kNone,
    kOpenSettings,
    kSaveAndRestart,
    kRestart,
    kQuit,
    kCloseSettings
  };

  rex::ui::IUISystem& ui_;
  PendingAction pending_ = PendingAction::kNone;
};

}  // namespace

std::unique_ptr<rex::ui::IDialog> CreatePauseMenu(rex::ui::IUISystem& ui) {
  return std::unique_ptr<rex::ui::IDialog>(new PauseMenu(ui));
}

}  // namespace castle_crashers
