// castle_crashers - visible launcher window. See launcher.h.

#include "launcher.h"

#include <imgui.h>

#include <rex/app/app.h>

#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <thread>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#elif defined(_WIN32)
#include <windows.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace castle_crashers {
namespace {

std::filesystem::path ExePath() {
  char buffer[4096] = {};
#if defined(__APPLE__)
  unsigned size = sizeof(buffer);
  if (_NSGetExecutablePath(buffer, &size) == 0) return buffer;
#elif defined(_WIN32)
  const DWORD n = GetModuleFileNameA(nullptr, buffer, sizeof(buffer));
  if (n > 0) return std::filesystem::path(std::string(buffer, n));
#else
  const ssize_t n = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
  if (n > 0) return std::filesystem::path(std::string(buffer, n));
#endif
  return buffer;
}

std::string ShellQuote(const std::filesystem::path& path) {
  const std::string raw = path.string();
#if defined(_WIN32)
  return "\"" + raw + "\"";
#else
  std::string out = "'";
  for (char c : raw) out += (c == '\'') ? "'\\''" : std::string(1, c);
  return out + "'";
#endif
}

std::filesystem::path FindRexglue() {
  const auto exe_dir = ExePath().parent_path();
  // Bundle root first: rexglue's rpath expects the libraries next to it.
  for (const auto& candidate :
       {exe_dir / "rexglue", exe_dir / "rexglue.exe",
        exe_dir / "tools" / "rexglue", exe_dir / "tools" / "rexglue.exe"}) {
    if (std::filesystem::exists(candidate)) return candidate;
  }
  return "rexglue";  // PATH lookup by the shell
}

bool LooksLikeGame(const std::filesystem::path& path, std::string& description) {
  std::error_code ec;
  if (std::filesystem::is_directory(path, ec)) {
    if (std::filesystem::exists(path / "default.xex", ec)) {
      description = "extracted folder (default.xex found)";
      return true;
    }
    description = "folder has no default.xex";
    return false;
  }
  std::ifstream in(path, std::ios::binary);
  std::array<unsigned char, 0x400> header{};
  if (!in.read(reinterpret_cast<char*>(header.data()), header.size())) {
    description = "cannot read file";
    return false;
  }
  const std::string magic(reinterpret_cast<const char*>(header.data()), 4);
  if (magic != "LIVE" && magic != "PIRS" && magic != "CON ") {
    description = "not an Xbox 360 LIVE/STFS package";
    return false;
  }
  const auto title_id =
      (std::uint32_t{header[0x360]} << 24) | (std::uint32_t{header[0x361]} << 16) |
      (std::uint32_t{header[0x362]} << 8) | std::uint32_t{header[0x363]};
  char text[32];
  std::snprintf(text, sizeof(text), "%08X", title_id);
  if (std::string(text) != "584108B7") {
    description = std::string("title ") + text + " is not Castle Crashers";
    return false;
  }
  description = "Castle Crashers LIVE package (584108B7)";
  return true;
}

}  // namespace

LauncherDialog::LauncherDialog(rex::ui::IUISystem& ui, LauncherState& state)
    : ui_(ui), state_(state) {
  // Restore last choices.
  std::ifstream in(state_.data_dir / "launcher.toml");
  std::string line;
  while (std::getline(in, line)) {
    if (line.rfind("game=", 0) == 0 && state_.game_text.empty()) {
      state_.game_text = line.substr(5);
    } else if (line.rfind("update=", 0) == 0 && state_.update_text.empty()) {
      state_.update_text = line.substr(7);
    } else if (line.rfind("dlc=", 0) == 0 && state_.dlc_text.empty()) {
      state_.dlc_text = line.substr(4);
    }
  }
  std::strncpy(game_buffer_, state_.game_text.c_str(), sizeof(game_buffer_) - 1);
  std::strncpy(update_buffer_, state_.update_text.c_str(),
               sizeof(update_buffer_) - 1);
  std::strncpy(dlc_buffer_, state_.dlc_text.c_str(), sizeof(dlc_buffer_) - 1);
  Log("Pick your Castle Crashers package file (or the extracted folder), "
      "then Extract, then Play.");
}

void LauncherDialog::Log(std::string line) {
  std::lock_guard lock(log_mutex_);
  log_.push_back(std::move(line));
  if (log_.size() > 40) log_.erase(log_.begin(), log_.begin() + 20);
}

std::filesystem::path LauncherDialog::ExtractDest() const {
  return state_.data_dir / "game";
}

void LauncherDialog::SaveState() const {
  std::ofstream out(state_.data_dir / "launcher.toml");
  out << "game=" << state_.game_text << "\n"
      << "update=" << state_.update_text << "\n"
      << "dlc=" << state_.dlc_text << "\n";
}

bool LauncherDialog::GameInputLooksValid() const {
  std::string description;
  return LooksLikeGame(std::filesystem::path(game_buffer_), description);
}

void LauncherDialog::BrowseInto(char* buffer, std::size_t size,
                                std::string& field, const char* title) {
  ui_.PostTask([this, buffer, size, &field, title] {
    rex::ui::FileDialogConfig config;
    config.mode = rex::ui::FileDialogConfig::Mode::kOpenFile;
    config.title = title;
    auto picked = ui_.ShowFileDialog(config);
    if (picked && !picked->empty()) {
      const std::string path = (*picked)[0].string();
      std::strncpy(buffer, path.c_str(), size - 1);
      buffer[size - 1] = '\0';
      field = path;
      SaveState();
      Log("Selected: " + path);
    }
  });
}

void LauncherDialog::StartExtract() {
  state_.game_text = game_buffer_;
  const auto source = std::filesystem::path(state_.game_text);
  std::string description;
  if (!LooksLikeGame(source, description)) {
    Log("Cannot extract: " + description);
    return;
  }
  if (std::filesystem::is_directory(source)) {
    Log("That is already an extracted folder - press Play.");
    return;
  }
  const auto dest = ExtractDest();
  const auto tool = FindRexglue();
  extracting_ = true;
  extract_done_ = false;
  Log("Extracting with " + tool.string() + " -> " + dest.string());
  std::thread([this, source, dest, tool] {
    std::error_code ec;
    std::filesystem::create_directories(dest, ec);
    const std::string cmd = ShellQuote(tool) + " vfs dump " +
                            ShellQuote(source) + " " + ShellQuote(dest) +
                            " 2>&1";
#if defined(_WIN32)
    FILE* pipe = _popen(cmd.c_str(), "r");
#else
    FILE* pipe = popen(cmd.c_str(), "r");
#endif
    if (!pipe) {
      Log("error: could not start rexglue (bundled tools/rexglue missing?)");
      extracting_ = false;
      extract_done_ = true;
      extract_exit_ = 1;
      return;
    }
    std::array<char, 256> buf{};
    while (std::fgets(buf.data(), buf.size(), pipe)) {
      Log(std::string(buf.data()));
    }
#if defined(_WIN32)
    extract_exit_ = _pclose(pipe);
#else
    const int status = pclose(pipe);
    extract_exit_ = WIFEXITED(status) ? WEXITSTATUS(status) : status;
#endif
    extracting_ = false;
    extract_done_ = true;
  }).detach();
}

void LauncherDialog::PollExtract() {
  if (extract_done_ && extract_exit_ == 0) {
    extract_done_ = false;
    Log("Extraction finished: " + ExtractDest().string());
  }
}

bool LauncherDialog::Draw(ImGuiIO& /*io*/) {
  PollExtract();
  state_.game_text = game_buffer_;
  ImGui::SetNextWindowSize(ImVec2(760, 520), ImGuiCond_FirstUseEver);
  ImGui::Begin("Castle Crashers Launcher", nullptr,
               ImGuiWindowFlags_AlwaysAutoResize);
  ImGui::TextWrapped(
      "Unofficial native recompilation of the Xbox 360 XBLA Castle "
      "Crashers. Bring your own game files - nothing is included.");
  ImGui::Separator();
  ImGui::TextUnformatted("Your game files (LIVE package file or folder):");
  ImGui::SetNextItemWidth(560.0f);
  ImGui::InputText("##game", game_buffer_, sizeof(game_buffer_));
  if (ImGui::Button("Browse...")) {
    BrowseInto(game_buffer_, sizeof(game_buffer_), state_.game_text,
               "Choose your Castle Crashers LIVE package");
  }
  ImGui::TextUnformatted("Title update package/folder (optional):");
  ImGui::SetNextItemWidth(560.0f);
  ImGui::InputText("##update", update_buffer_, sizeof(update_buffer_));
  if (ImGui::Button("Browse update...")) {
    BrowseInto(update_buffer_, sizeof(update_buffer_), state_.update_text,
               "Choose a Castle Crashers title update package");
  }
  ImGui::TextUnformatted("DLC package (optional):");
  ImGui::SetNextItemWidth(560.0f);
  ImGui::InputText("##dlc", dlc_buffer_, sizeof(dlc_buffer_));
  if (ImGui::Button("Browse DLC...")) {
    BrowseInto(dlc_buffer_, sizeof(dlc_buffer_), state_.dlc_text,
               "Choose a Castle Crashers DLC package");
  }

  const auto source = std::filesystem::path(game_buffer_);
  std::string description;
  const bool valid = LooksLikeGame(source, description);
  ImGui::TextWrapped("Status: %s%s", description.c_str(),
                     valid ? "" : "  (pick the package file from your "
                                  "360, e.g. Content/584108B7/000D0000/...)");

  const bool is_file = std::filesystem::is_regular_file(source);
  const bool extracted =
      std::filesystem::exists(ExtractDest() / "default.xex");
  ImGui::BeginDisabled(!valid || !is_file || extracting_);
  if (ImGui::Button("Extract files")) StartExtract();
  ImGui::EndDisabled();
  if (extracting_) ImGui::TextUnformatted("Extracting...");
  if (extracted) {
    ImGui::TextWrapped("Extracted game ready: %s", ExtractDest().string().c_str());
  }

  ImGui::Separator();
  const bool can_play = valid || extracted;
  ImGui::BeginDisabled(!can_play);
  const bool play_clicked = ImGui::Button("Play");
  ImGui::EndDisabled();
  if (play_clicked) {
    state_.play_root = extracted ? ExtractDest().string() : source.string();
    state_.update_text = update_buffer_;
    state_.dlc_text = dlc_buffer_;
    state_.play_requested = true;
    SaveState();
    ImGui::End();
    return false;
  }
  if (ImGui::Button("Quit")) {
    ImGui::End();
    rex::app::RequestShutdown(0);
    return false;
  }

  ImGui::Separator();
  ImGui::TextUnformatted("Log:");
  {
    std::lock_guard lock(log_mutex_);
    for (const std::string& line : log_) ImGui::TextUnformatted(line.c_str());
  }
  ImGui::TextWrapped(
      "First launch only: Extract once, then Play. After that Play works "
      "directly. ESC in game = pause menu, F4 = all settings.");
  ImGui::End();
  return true;
}

}  // namespace castle_crashers
