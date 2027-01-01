// Voir od_ecran.h.
#include "od_ecran.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

#include <fmt/format.h>
#include <imgui.h>

#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#ifndef OPDARKNESS_VERSION
#define OPDARKNESS_VERSION "dev"
#endif

namespace opdarkness::ecran {
namespace {
using Horloge = std::chrono::steady_clock;

struct Etat {
  const char* titre = "";
  const char* detail = "";
  std::atomic<int> pour_mille{0};
  std::atomic<bool> fini{false};
  std::mutex verrou;
  std::string etape;
};

// Le temps restant, d'après l'avance des 10 dernières secondes. Fil de l'interface seulement.
class Restant {
 public:
  int Suivre(float p) {  // secondes, ou -1 tant qu'on ne sait pas
    const double t = Secondes();
    if (points_.empty() || t - points_.back().first >= 1.0) points_.emplace_back(t, p);
    while (points_.size() > 11) points_.pop_front();
    const double dt = t - points_.front().first, dp = p - points_.front().second;
    if (dt < 4.0 || dp <= 0.0005) return -1;
    return int((1.0 - p) * dt / dp);
  }
  double Secondes() const { return std::chrono::duration<double>(Horloge::now() - debut_).count(); }

 private:
  Horloge::time_point debut_ = Horloge::now();
  std::deque<std::pair<double, float>> points_;
};

class Fenetre final : public rex::ui::ImGuiDialog {
 public:
  Fenetre(rex::ui::ImGuiDrawer* d, Etat& etat) : ImGuiDialog(d), etat_(etat) {}

 protected:
  void OnDraw(ImGuiIO& io) override {
    const float w = io.DisplaySize.x, h = io.DisplaySize.y, echelle = h / 720.0f;
    const ImVec4 titre(0.80f, 0.66f, 0.38f, 1.0f), clair(0.85f, 0.85f, 0.85f, 1.0f), gris(0.6f, 0.6f, 0.6f, 1.0f), sombre(0.45f, 0.45f, 0.45f, 1.0f);
    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(w, h), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(1.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.04f, 0.04f, 0.05f, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    // La plus grande police qu'il y a : celle de la console (game_menu.cpp), ou celle du programme sans elle.
    ImFont* police = ImGui::GetFont();
    for (ImFont* f : io.Fonts->Fonts)
      if (f->LegacySize > police->LegacySize) police = f;
    ImGui::PushFont(police, police->LegacySize);
    if (ImGui::Begin("##od_ecran", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs |
                         ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing)) {
      std::string etape;
      {
        std::lock_guard<std::mutex> l(etat_.verrou);
        etape = etat_.etape;
      }
      const float p = std::clamp(float(etat_.pour_mille.load(std::memory_order_relaxed)) / 1000.0f, 0.0f, 1.0f);
      const auto echelle_de = [&](float taille) { return taille * echelle / police->LegacySize; };
      // Une ligne centrée à 'y', haute de 'taille' (en 720 lignes), plus petite si elle dépasse 1 180 de large.
      const auto centre = [&](const char* t, float y, float taille, const ImVec4& couleur) {
        ImGui::SetWindowFontScale(echelle_de(taille));
        float l = ImGui::CalcTextSize(t).x;
        if (l > 1180.0f * echelle) {
          ImGui::SetWindowFontScale(echelle_de(taille) * 1180.0f * echelle / l);
          l = ImGui::CalcTextSize(t).x;
        }
        ImGui::SetCursorPos(ImVec2((w - l) * 0.5f, y * echelle));
        ImGui::TextColored(couleur, "%s", t);
      };

      centre("Operation Darkness", 110, 56, titre);
      centre("(Xbox 360)", 180, 24, gris);

      centre(etat_.titre, 264, 28, clair);
      centre(etat_.detail, 304, 23, clair);
      ImGui::SetWindowFontScale(echelle_de(22));
      const float largeur = 860.0f * echelle;
      ImGui::SetCursorPos(ImVec2((w - largeur) * 0.5f, 350 * echelle));
      ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.55f, 0.43f, 0.20f, 1.0f));
      ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.14f, 0.14f, 0.15f, 1.0f));
      ImGui::PushStyleColor(ImGuiCol_Text, clair);
      ImGui::ProgressBar(p, ImVec2(largeur, 36.0f * echelle), fmt::format("{}%", int(p * 100.0f)).c_str());
      ImGui::PopStyleColor(3);
      if (!etape.empty()) centre(etape.c_str(), 398, 23, gris);
      const int s = int(restant_.Secondes()), reste = p < 1.0f ? restant_.Suivre(p) : -1;
      std::string temps = fmt::format("{}:{:02} elapsed", s / 60, s % 60);
      if (reste >= 90)
        temps += fmt::format(", about {} minutes left", (reste + 30) / 60);
      else if (reste >= 0)
        temps += reste > 45 ? ", about a minute left" : ", less than a minute left";
      centre(temps.c_str(), 430, 22, gris);

      centre("Based on renut_nx_ultimate_base by ChanseyIsTheBest and reNut by masterspike52.", 530, 20, gris);
      centre("Built on ReXGlue, Xenia, plume, XenosRecomp, uam and Mesa, and on the ports sa2-nx, renut-nx, rr6-nx,", 556, 20, gris);
      centre("nfsmw-nx, masseffect-nx, torchlight-nx and ds2-nx. Thank you to their authors.", 582, 20, gris);
      centre("This port is free. It is not affiliated with Success, Atlus or the game's rights holders,", 614, 22, clair);
      centre("and it contains none of their game files.", 641, 22, clair);
      centre("operation-darkness-nx " OPDARKNESS_VERSION " by Liartes", 672, 19, sombre);
      ImGui::SetWindowFontScale(1.0f);
    }
    ImGui::End();
    ImGui::PopFont();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();
  }

 private:
  Etat& etat_;
  Restant restant_;
};

}  // namespace

void Derriere(const char* titre, const char* detail, const std::function<void(const Progres&)>& travail, rex::ui::ImGuiDrawer* imgui,
              const std::function<void()>& presenter, int attente_ms) {
  Etat etat;
  etat.titre = titre;
  etat.detail = detail;
  std::unique_ptr<Fenetre> fenetre;
  if (imgui && presenter) fenetre = std::make_unique<Fenetre>(imgui, etat);
  const auto debut = Horloge::now();
  std::thread fil([&] {
    travail([&](int pour_mille, const char* etape) {
      etat.pour_mille.store(pour_mille, std::memory_order_relaxed);
      if (!etape) return;
      std::lock_guard<std::mutex> l(etat.verrou);
      if (etat.etape != etape) etat.etape = etape;
    });
    etat.fini.store(true, std::memory_order_release);
  });
  while (!etat.fini.load(std::memory_order_acquire)) {
    if (fenetre && Horloge::now() - debut >= std::chrono::milliseconds(attente_ms)) presenter();
    std::this_thread::sleep_for(std::chrono::milliseconds(33));
  }
  fil.join();
}

}  // namespace opdarkness::ecran
