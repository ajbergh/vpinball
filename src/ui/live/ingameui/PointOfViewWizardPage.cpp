// license:GPLv3+

#include "core/stdafx.h"
#include "PointOfViewWizardPage.h"

#include "core/player.h"
#include "core/Settings.h"
#include "core/SettingsService.h"
#include "renderer/Window.h"
#include "parts/pintable.h"
#include "renderer/Renderer.h"
#include "ui/live/IconsLucide.h"
#include "ui/live/LiveUI.h"
#include "ui/live/ingameui/InGameUI.h"
#include "MeasurementUnits.h"

#include "imgui/imgui_internal.h"

#include <algorithm>
#include <numeric>

namespace VPX::InGameUI
{

namespace
{
   constexpr uint64_t kSelectHoldMs = 650;

   constexpr ImU32 kColText = IM_COL32(242, 246, 253, 255);
   constexpr ImU32 kColDim = IM_COL32(166, 177, 196, 255);
   constexpr ImU32 kColFaint = IM_COL32(112, 124, 144, 255);
   constexpr ImU32 kColAccent = IM_COL32(112, 182, 255, 255);
   constexpr ImU32 kColAccentBright = IM_COL32(170, 215, 255, 255);
   constexpr ImU32 kColGreen = IM_COL32(126, 231, 162, 255);
   constexpr ImU32 kColRed = IM_COL32(255, 132, 144, 255);
   constexpr ImU32 kColPanel = IM_COL32(10, 13, 20, 158);
   constexpr ImU32 kColPanelBorder = IM_COL32(255, 255, 255, 46);
   constexpr ImU32 kColCard = IM_COL32(10, 13, 20, 66);
   constexpr ImU32 kColCardHover = IM_COL32(24, 34, 50, 150);
   constexpr ImU32 kColCardSelected = IM_COL32(33, 68, 108, 196);
   constexpr ImU32 kColCardBorder = IM_COL32(255, 255, 255, 44);
   constexpr ImU32 kColSeparator = IM_COL32(255, 255, 255, 26);

   float TextW(ImFont* font, float size, const string& text) { return font->CalcTextSizeA(size, FLT_MAX, 0.f, text.c_str()).x; }
   ImVec2 TextSizeWrapped(ImFont* font, float size, const string& text, float wrapWidth) { return font->CalcTextSizeA(size, FLT_MAX, wrapWidth, text.c_str()); }

   string Ellipsize(ImFont* font, float size, const string& text, float maxWidth)
   {
      if (maxWidth <= 0.f || TextW(font, size, text) <= maxWidth)
         return text;
      string result = text;
      const string suffix = "..."s;
      while (!result.empty() && TextW(font, size, result + suffix) > maxWidth)
         result.pop_back();
      return result + suffix;
   }

   float TrackedTextWidth(ImFont* font, float size, const string& text, float tracking)
   {
      float width = 0.f;
      for (const char c : text)
         width += TextW(font, size, string(1, c)) + tracking;
      return width > 0.f ? width - tracking : 0.f;
   }

   void DrawTrackedText(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, ImU32 col, const string& text, float tracking)
   {
      float x = pos.x;
      for (const char c : text)
      {
         string ch(1, c);
         dl->AddText(font, size, ImVec2(x, pos.y), col, ch.c_str());
         x += TextW(font, size, ch) + tracking;
      }
   }

   void DrawTrackedTextRight(ImDrawList* dl, ImFont* font, float size, float rightX, float y, ImU32 col, const string& text, float tracking)
   {
      DrawTrackedText(dl, font, size, ImVec2(rightX - TrackedTextWidth(font, size, text, tracking), y), col, text, tracking);
   }

   void DrawWrappedText(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, ImU32 col, const string& text, float wrapWidth)
   {
      dl->AddText(font, size, pos, col, text.c_str(), nullptr, wrapWidth);
   }

   void DrawTrackedTextCentered(ImDrawList* dl, ImFont* font, float size, float centerX, float y, ImU32 col, const string& text, float tracking)
   {
      DrawTrackedText(dl, font, size, ImVec2(centerX - TrackedTextWidth(font, size, text, tracking) * 0.5f, y), col, text, tracking);
   }

   float NiceStep(float range)
   {
      if (range <= 0.f)
         return 1.f;
      const float s = range / 64.f;
      const float pow10 = powf(10.f, floorf(log10f(s)));
      return (5.f * pow10 <= s) ? 5.f * pow10 : (2.f * pow10 <= s) ? 2.f * pow10 : pow10;
   }

   void DrawArcadeButton(ImDrawList* dl, ImVec2 center, float radius, float dpi, bool active, bool accentFill)
   {
      const ImU32 fill = active ? (accentFill ? IM_COL32(46, 98, 152, 250) : IM_COL32(255, 255, 255, 30)) : IM_COL32(255, 255, 255, 16);
      const ImU32 border = active ? kColAccent : IM_COL32(255, 255, 255, 74);
      dl->AddCircleFilled(center, radius, fill, 32);
      dl->AddCircle(center, radius, border, 32, 2.f * dpi);
      dl->AddCircle(center, radius * 0.80f, IM_COL32(255, 255, 255, 26), 32, 1.2f * dpi);
   }

   void DrawFlipperGlyph(ImDrawList* dl, ImVec2 center, float radius, int direction, float dpi, bool active)
   {
      DrawArcadeButton(dl, center, radius, dpi, active, true);
      const ImU32 col = active ? IM_COL32(255, 255, 255, 255) : IM_COL32(235, 240, 250, 225);
      const ImVec2 tip(center.x + direction * radius * 0.42f, center.y);
      const ImVec2 baseTop(center.x - direction * radius * 0.26f, center.y - radius * 0.35f);
      const ImVec2 baseBottom(center.x - direction * radius * 0.26f, center.y + radius * 0.35f);
      dl->AddTriangleFilled(tip, baseTop, baseBottom, col);
   }

   void DrawSelectGlyph(ImDrawList* dl, ImVec2 center, float radius, float dpi, float holdProgress, bool active)
   {
      DrawArcadeButton(dl, center, radius, dpi, active, true);
      dl->AddCircleFilled(center, radius * 0.28f, active ? IM_COL32(255, 255, 255, 255) : IM_COL32(235, 240, 250, 220), 24);
      if (holdProgress > 0.01f)
      {
         const float a0 = -IM_PI * 0.5f;
         const float a1 = a0 + 2.f * IM_PI * clamp(holdProgress, 0.f, 1.f);
         dl->PathArcTo(center, radius + 4.f * dpi, a0, a1, 32);
         dl->PathStroke(kColAccent, 3.5f * dpi);
      }
   }

   void DrawCircleCheck(ImDrawList* dl, ImVec2 center, float radius, float dpi, bool selected)
   {
      const ImU32 col = selected ? kColAccent : IM_COL32(255, 255, 255, 60);
      dl->AddCircle(center, radius, col, 24, 2.f * dpi);
      if (selected)
         dl->AddCircleFilled(center, radius * 0.46f, kColAccent, 20);
   }

   void DrawRoundedCard(ImDrawList* dl, ImVec2 min, ImVec2 max, float radius, ImU32 bg, ImU32 border, float borderSize, float dpi)
   {
      dl->AddRectFilled(min, max, bg, radius);
      dl->AddRect(min, max, border, radius, 0, borderSize * dpi);
   }
}

PointOfViewWizardPage::PointOfViewWizardPage()
   : InGameUIPage("Point of View"s, "Quick cabinet view setup"s, SaveMode::Table)
{
}

ViewSetup& PointOfViewWizardPage::GetViewSetup() const { return m_player->m_ptable->GetViewSetup(); }

Settings& PointOfViewWizardPage::GetTableSettings() const { return m_player->m_ptable->GetSettings(); }

void PointOfViewWizardPage::Open(bool isBackwardAnimation)
{
   assert(!m_opened);
   InGameUIPage::Open(isBackwardAnimation);
   m_opened = true;
   m_staticPrepassDisabled = false;

   PinTable* const table = m_player->m_ptable;
   m_viewSetupId = table->GetViewMode();
   m_initialViewSetup = GetViewSetup();
   m_pendingRotation = m_initialViewSetup.mViewportRotation;
   const Settings& settings = GetTableSettings();
   m_initialAutoFitMode = settings.GetPlayer_CabinetAutofitMode();
   m_initialAutoFitPos = settings.GetPlayer_CabinetAutofitPos();
   m_defaultViewSetup = BuildDefaultViewSetup();
   const Settings& appSettings = g_settingsService.GetAppSettings();
   m_defaultAutoFitMode = appSettings.GetPlayer_CabinetAutofitMode();
   m_defaultAutoFitPos = appSettings.GetPlayer_CabinetAutofitPos();
   m_autoFitMode = m_initialAutoFitMode;
   m_autoFitPos = m_initialAutoFitPos;

   const auto captureGlobal = [&](const VPX::Properties::PropertyRegistry::PropId propId, GlobalFloatSnapshot& snapshot)
   {
      snapshot.tableDefined = settings.IsDefinedInLayer(propId);
      snapshot.appValue = appSettings.GetFloat(propId);
      snapshot.tableValue = snapshot.tableDefined ? settings.GetFloat(propId) : 0.f;
   };
   captureGlobal(Settings::m_propPlayer_ScreenWidth, m_initialScreenWidth);
   captureGlobal(Settings::m_propPlayer_ScreenHeight, m_initialScreenHeight);
   captureGlobal(Settings::m_propPlayer_ScreenPlayerX, m_initialPlayerX);
   captureGlobal(Settings::m_propPlayer_ScreenPlayerY, m_initialPlayerY);
   captureGlobal(Settings::m_propPlayer_ScreenPlayerZ, m_initialPlayerZ);
   m_globalDirty = false;

   // Detect the playfield display resolution/aspect so the screen setup step can
   // compute physical width/height from a diagonal and warn on aspect mismatch.
   m_displayPixelW = 0;
   m_displayPixelH = 0;
   m_displayAspect = 16.f / 9.f;
   m_displayValid = false;
   const vector<VPX::Window::DisplayConfig> displays = VPX::Window::GetDisplays();
   if (!displays.empty())
   {
      const string& selected = appSettings.GetWindow_Display(VPXWindowId::VPXWINDOW_Playfield);
      const VPX::Window::DisplayConfig* chosen = nullptr;
      for (const auto& display : displays)
      {
         if (chosen == nullptr && display.isPrimary)
            chosen = &display;
         if (!selected.empty() && display.displayId == selected)
         {
            chosen = &display;
            break;
         }
      }
      if (chosen == nullptr)
         chosen = &displays.front();
      const int width = chosen->videomode.GetPixelWidth();
      const int height = chosen->videomode.GetPixelHeight();
      if (width > 0 && height > 0)
      {
         m_displayPixelW = width;
         m_displayPixelH = height;
         m_displayAspect = static_cast<float>(std::max(width, height)) / static_cast<float>(std::min(width, height));
         m_displayValid = true;
      }
   }
   if (!m_displayValid && m_player->m_renderer != nullptr)
   {
      const float aspect = m_player->m_renderer->GetDisplayAspectRatio();
      if (aspect > 0.f && std::isfinite(aspect))
         m_displayAspect = aspect >= 1.f ? aspect : 1.f / aspect;
   }

   RefreshFitEditable();
   m_advancedMode = false;
   m_lockScale = true;
   m_windowRecommendHandled = false;
   m_windowRecommendChoice = 0;
   m_dirty = false;
   m_finishChoice = FinishChoice::Save;
   m_resetMenu = false;
   m_resetChoice = ResetChoice::Previous;
   m_selectHeld = false;
   m_selectLongFired = false;
   m_adjusting = false;
   m_adjustDirection = 0;
   m_animInitialized = false;

   RebuildSteps();
   m_step = 0;
}

void PointOfViewWizardPage::Close(bool isBackwardAnimation)
{
   assert(m_opened);
   InGameUIPage::Close(isBackwardAnimation);
   m_opened = false;
   if (m_staticPrepassDisabled)
   {
      m_player->m_renderer->DisableStaticPrePass(false);
      m_staticPrepassDisabled = false;
   }
}

void PointOfViewWizardPage::OnViewChanged()
{
   if (!m_staticPrepassDisabled)
   {
      m_player->m_renderer->DisableStaticPrePass(true);
      m_staticPrepassDisabled = true;
   }
   m_player->m_renderer->InvalidateLayout();
}

bool PointOfViewWizardPage::IsStandalonePovEdit() const
{
   return m_player->m_playMode == Player::PlayMode::EditPOV && m_player->m_ptable->m_liveBaseTable == nullptr && !m_player->HasFrontendSession();
}

bool PointOfViewWizardPage::IsImperial() const { return Units::IsImperial(GetTableSettings()); }

string PointOfViewWizardPage::UnitName() const { return Units::UnitName(IsImperial()); }

bool PointOfViewWizardPage::ShouldRecommendWindow() const
{
   if (m_viewSetupId != ViewSetupID::Cabinet || GetViewSetup().mMode == ViewLayoutMode::Window)
      return false;
   // If the table already has an explicit view mode override, respect the user's choice.
   return !GetTableSettings().IsDefinedInLayer(Settings::m_propTableOverride_ViewCabMode);
}

void PointOfViewWizardPage::RefreshFitEditable()
{
   const Settings& settings = GetTableSettings();
   m_fitEditable = m_viewSetupId == ViewSetupID::Cabinet && settings.GetPlayer_ScreenWidth() > 1.f && settings.GetPlayer_ScreenHeight() > 1.f;
}

float PointOfViewWizardPage::GetScreenWidthCm() const { return GetTableSettings().GetPlayer_ScreenWidth(); }

float PointOfViewWizardPage::GetScreenHeightCm() const { return GetTableSettings().GetPlayer_ScreenHeight(); }

float PointOfViewWizardPage::GetScreenDiagonalDisplay() const
{
   const float width = std::max(1.f, GetScreenWidthCm());
   const float height = std::max(1.f, GetScreenHeightCm());
   return Units::CmToDisplay(std::sqrt(width * width + height * height), IsImperial());
}

void PointOfViewWizardPage::SyncWindowViewFromGlobals()
{
   ViewSetup& vs = GetViewSetup();
   if (vs.mMode != ViewLayoutMode::Window)
      return;
   const Settings& settings = GetTableSettings();
   const vec3 playerPos(settings.GetPlayer_ScreenPlayerX(), settings.GetPlayer_ScreenPlayerY(), settings.GetPlayer_ScreenPlayerZ());
   vs.SetViewPosFromPlayerPosition(m_player->m_ptable, playerPos, settings.GetPlayer_ScreenInclination());
}

void PointOfViewWizardPage::UpdateWindowAfterGlobalChange()
{
   RefreshFitEditable();
   if (GetViewSetup().mMode == ViewLayoutMode::Window)
   {
      if (m_viewSetupId == ViewSetupID::Cabinet && m_autoFitMode > 0 && m_fitEditable)
      {
         if (m_player->PerformAutoFit(m_autoFitMode, m_autoFitPos))
            m_pendingRotation = GetViewSetup().mViewportRotation;
      }
      else
         SyncWindowViewFromGlobals();
   }
   OnViewChanged();
}

void PointOfViewWizardPage::CommitGlobalChanges()
{
   if (m_globalDirty)
   {
      g_settingsService.GetAppSettings().Save();
      m_globalDirty = false;
   }
}

void PointOfViewWizardPage::RestoreInitialGlobals()
{
   if (!m_globalDirty)
      return;
   Settings& appSettings = g_settingsService.GetAppSettings();
   Settings& tableSettings = GetTableSettings();
   const auto restoreGlobal = [&](const VPX::Properties::PropertyRegistry::PropId propId, const GlobalFloatSnapshot& snapshot)
   {
      appSettings.Set(propId, snapshot.appValue, false);
      if (snapshot.tableDefined)
         tableSettings.Set(propId, snapshot.tableValue, true);
      else
         tableSettings.Reset(propId);
   };
   restoreGlobal(Settings::m_propPlayer_ScreenWidth, m_initialScreenWidth);
   restoreGlobal(Settings::m_propPlayer_ScreenHeight, m_initialScreenHeight);
   restoreGlobal(Settings::m_propPlayer_ScreenPlayerX, m_initialPlayerX);
   restoreGlobal(Settings::m_propPlayer_ScreenPlayerY, m_initialPlayerY);
   restoreGlobal(Settings::m_propPlayer_ScreenPlayerZ, m_initialPlayerZ);
   m_globalDirty = false;
   RefreshFitEditable();
}

void PointOfViewWizardPage::SwitchToWindow()
{
   ViewSetup& vs = GetViewSetup();
   vs.mMode = ViewLayoutMode::Window;
   m_windowRecommendHandled = true;
   RefreshFitEditable();
   if (m_viewSetupId == ViewSetupID::Cabinet && m_fitEditable)
   {
      m_autoFitMode = 1; // Fit Table is the safe recommended default for cabinets
      m_autoFitPos = clamp(m_autoFitPos, 0.f, 0.2f);
      m_player->PerformAutoFit(m_autoFitMode, m_autoFitPos);
   }
   else
      SyncWindowViewFromGlobals();
   m_pendingRotation = vs.mViewportRotation;
   m_dirty = true;
   OnViewChanged();
   RebuildSteps();
   RequestRebuild();
}

ViewSetup PointOfViewWizardPage::BuildDefaultViewSetup() const
{
   using VPX::Properties::PropertyRegistry;
   const auto& reg = Settings::GetRegistry();
   const auto sel = [this](PropertyRegistry::PropId dt, PropertyRegistry::PropId fss, PropertyRegistry::PropId cab)
   {
      return m_viewSetupId == ViewSetupID::Desktop ? dt : m_viewSetupId == ViewSetupID::FullSingleScreen ? fss : cab;
   };
   const auto getFloat = [&](PropertyRegistry::PropId dt, PropertyRegistry::PropId fss, PropertyRegistry::PropId cab) { return reg.GetFloatProperty(sel(dt, fss, cab))->m_def; };
   const auto getEnum
      = [&](PropertyRegistry::PropId dt, PropertyRegistry::PropId fss, PropertyRegistry::PropId cab) { return static_cast<ViewLayoutMode>(reg.GetEnumProperty(sel(dt, fss, cab))->m_def); };

   ViewSetup vs;
   vs.mMode = getEnum(Settings::m_propTableOverride_ViewDTMode, Settings::m_propTableOverride_ViewFSSMode, Settings::m_propTableOverride_ViewCabMode);
   vs.mSceneScaleX = getFloat(Settings::m_propTableOverride_ViewDTScaleX, Settings::m_propTableOverride_ViewFSSScaleX, Settings::m_propTableOverride_ViewCabScaleX);
   vs.mSceneScaleY = getFloat(Settings::m_propTableOverride_ViewDTScaleY, Settings::m_propTableOverride_ViewFSSScaleY, Settings::m_propTableOverride_ViewCabScaleY);
   vs.mSceneScaleZ = getFloat(Settings::m_propTableOverride_ViewDTScaleZ, Settings::m_propTableOverride_ViewFSSScaleZ, Settings::m_propTableOverride_ViewCabScaleZ);
   vs.mViewportRotation = ViewSetup::NormalizeViewportRotation(
      getFloat(Settings::m_propTableOverride_ViewDTRotation, Settings::m_propTableOverride_ViewFSSRotation, Settings::m_propTableOverride_ViewCabRotation));
   vs.mViewX = getFloat(Settings::m_propTableOverride_ViewDTPlayerX, Settings::m_propTableOverride_ViewFSSPlayerX, Settings::m_propTableOverride_ViewCabPlayerX);
   vs.mViewY = getFloat(Settings::m_propTableOverride_ViewDTPlayerY, Settings::m_propTableOverride_ViewFSSPlayerY, Settings::m_propTableOverride_ViewCabPlayerY);
   vs.mViewZ = getFloat(Settings::m_propTableOverride_ViewDTPlayerZ, Settings::m_propTableOverride_ViewFSSPlayerZ, Settings::m_propTableOverride_ViewCabPlayerZ);
   vs.mLookAt = getFloat(Settings::m_propTableOverride_ViewDTLookAt, Settings::m_propTableOverride_ViewFSSLookAt, Settings::m_propTableOverride_ViewCabLookAt);
   vs.mFOV = getFloat(Settings::m_propTableOverride_ViewDTFOV, Settings::m_propTableOverride_ViewFSSFOV, Settings::m_propTableOverride_ViewCabFOV);
   vs.mLayback = getFloat(Settings::m_propTableOverride_ViewDTLayback, Settings::m_propTableOverride_ViewFSSLayback, Settings::m_propTableOverride_ViewCabLayback);
   vs.mViewHOfs = getFloat(Settings::m_propTableOverride_ViewDTHOfs, Settings::m_propTableOverride_ViewFSSHOfs, Settings::m_propTableOverride_ViewCabHOfs);
   vs.mViewVOfs = getFloat(Settings::m_propTableOverride_ViewDTVOfs, Settings::m_propTableOverride_ViewFSSVOfs, Settings::m_propTableOverride_ViewCabVOfs);
   vs.mWindowTopZOfs = getFloat(Settings::m_propTableOverride_ViewDTWindowTop, Settings::m_propTableOverride_ViewFSSWindowTop, Settings::m_propTableOverride_ViewCabWindowTop);
   vs.mWindowBottomZOfs = getFloat(Settings::m_propTableOverride_ViewDTWindowBot, Settings::m_propTableOverride_ViewFSSWindowBot, Settings::m_propTableOverride_ViewCabWindowBot);
   return vs;
}

void PointOfViewWizardPage::RebuildStepsKeepingStep(const StepId step)
{
   RebuildSteps();
   const auto it = std::find(m_steps.begin(), m_steps.end(), step);
   if (it != m_steps.end())
      m_step = static_cast<int>(it - m_steps.begin());
   else
      m_step = clamp(m_step, 0, std::max(0, static_cast<int>(m_steps.size()) - 1));
   RequestRebuild();
}

void PointOfViewWizardPage::RebuildSteps()
{
   m_steps.clear();
   const ViewSetup& vs = GetViewSetup();
   const bool isCabinet = m_viewSetupId == ViewSetupID::Cabinet;
   const bool advanced = m_advancedMode;

   if (!advanced && isCabinet && !m_windowRecommendHandled && ShouldRecommendWindow())
      m_steps.push_back(StepId::WindowRecommend);
   if (advanced)
      m_steps.push_back(StepId::ViewMode);

   switch (vs.mMode)
   {
   case ViewLayoutMode::Window:
      if (isCabinet)
      {
         m_steps.push_back(StepId::Units);
         m_steps.push_back(StepId::ScreenSize);
         m_steps.push_back(StepId::Fit);
         if (m_autoFitMode > 0)
            m_steps.push_back(StepId::FitPos);
      }
      m_steps.push_back(StepId::Horizontal);
      m_steps.push_back(StepId::Vertical);
      if (advanced)
         m_steps.push_back(StepId::LockScale);
      m_steps.push_back(StepId::ScaleX);
      m_steps.push_back(StepId::ScaleY);
      m_steps.push_back(StepId::ScaleZ);
      m_steps.push_back(StepId::Rotation);
      if (advanced && m_autoFitMode == 0)
      {
         m_steps.push_back(StepId::WindowTop);
         m_steps.push_back(StepId::WindowBottom);
         if (isCabinet)
         {
            m_steps.push_back(StepId::PlayerX);
            m_steps.push_back(StepId::PlayerY);
            m_steps.push_back(StepId::PlayerZ);
         }
      }
      break;

   case ViewLayoutMode::Camera:
      m_steps.push_back(StepId::LookAt);
      m_steps.push_back(StepId::FOV);
      m_steps.push_back(StepId::Horizontal);
      m_steps.push_back(StepId::Vertical);
      if (advanced)
         m_steps.push_back(StepId::LockScale);
      m_steps.push_back(StepId::ScaleX);
      m_steps.push_back(StepId::ScaleY);
      m_steps.push_back(StepId::ScaleZ);
      if (advanced)
      {
         m_steps.push_back(StepId::CameraX);
         m_steps.push_back(StepId::CameraY);
         m_steps.push_back(StepId::CameraZ);
      }
      m_steps.push_back(StepId::Rotation);
      break;

   case ViewLayoutMode::Legacy:
      m_steps.push_back(StepId::LookAt);
      m_steps.push_back(StepId::FOV);
      m_steps.push_back(StepId::Layback);
      if (advanced)
         m_steps.push_back(StepId::LockScale);
      m_steps.push_back(StepId::ScaleX);
      m_steps.push_back(StepId::ScaleY);
      m_steps.push_back(StepId::ScaleZ);
      if (advanced)
      {
         m_steps.push_back(StepId::CameraX);
         m_steps.push_back(StepId::CameraY);
         m_steps.push_back(StepId::CameraZ);
      }
      m_steps.push_back(StepId::Rotation);
      break;
   }
   m_steps.push_back(StepId::Finish);
}

PointOfViewWizardPage::StepId PointOfViewWizardPage::CurrentStep() const
{
   if (m_steps.empty())
      return StepId::Finish;
   return m_steps[clamp(m_step, 0, static_cast<int>(m_steps.size()) - 1)];
}

string PointOfViewWizardPage::GetStepTitle(StepId step) const
{
   const bool isLegacy = GetViewSetup().mMode == ViewLayoutMode::Legacy;
   switch (step)
   {
   case StepId::WindowRecommend: return "Use Window mode?"s;
   case StepId::ViewMode: return "View mode"s;
   case StepId::Units: return "Display units"s;
   case StepId::ScreenSize: return "Screen Size"s;
   case StepId::Fit: return "Auto-fit"s;
   case StepId::FitPos: return "Flipper Position"s;
   case StepId::Horizontal: return "Horizontal Offset"s;
   case StepId::Vertical: return "Vertical Offset"s;
   case StepId::ScaleX: return "Table X Scale"s;
   case StepId::ScaleY: return "Table Y Scale"s;
   case StepId::ScaleZ: return "Table Z Scale"s;
   case StepId::Rotation: return "Viewport Rotation"s;
   case StepId::LookAt: return isLegacy ? "Inclination"s : "Look at"s;
   case StepId::FOV: return "Field Of View"s;
   case StepId::Layback: return "Layback"s;
   case StepId::CameraX: return "Camera X"s;
   case StepId::CameraY: return "Camera Y"s;
   case StepId::CameraZ: return "Camera Z"s;
   case StepId::WindowTop: return "Window Top Z"s;
   case StepId::WindowBottom: return "Window Bottom Z"s;
   case StepId::PlayerX: return "Player X"s;
   case StepId::PlayerY: return "Player Y"s;
   case StepId::PlayerZ: return "Player Z"s;
   case StepId::LockScale: return "Scale Lock"s;
   case StepId::Finish: return "Save your view"s;
   }
   return ""s;
}

string PointOfViewWizardPage::GetStepDescription(StepId step) const
{
   const bool imperial = IsImperial();
   const ViewSetup& vs = GetViewSetup();
   switch (step)
   {
   case StepId::WindowRecommend:
   {
      const string mode = vs.mMode == ViewLayoutMode::Legacy ? "Legacy"s : "Camera"s;
      return std::format("This table uses the {} view mode. Window projection is designed for cabinet playfields and models the table behind the physical screen. Switch to Window with Fit "
                         "Table (recommended) or keep the current view.",
         mode);
   }
   case StepId::ViewMode: return "Choose how the view is computed. Window is recommended for cabinets; Camera is the classic desktop perspective; Legacy keeps old table POVs working."s;
   case StepId::Units: return "Choose the length unit used across cabinet setup and Point of View pages. Saved globally for all tables."s;
   case StepId::ScreenSize:
   {
      const Settings& settings = GetTableSettings();
      const float width = settings.GetPlayer_ScreenWidth();
      const float height = settings.GetPlayer_ScreenHeight();
      string desc = "Physical active screen size, measured diagonally."s;
      if (m_displayValid)
      {
         const int g = std::gcd(m_displayPixelW, m_displayPixelH);
         desc += std::format(" Detected display: {}x{} ({}:{}).", m_displayPixelW, m_displayPixelH, m_displayPixelW / std::max(1, g), m_displayPixelH / std::max(1, g));
      }
      desc += std::format(" Current: {} x {}.", Units::FormatCm(width, imperial), Units::FormatCm(height, imperial));
      if (m_displayValid && width > 1.f && height > 1.f)
      {
         const float screenAspect = std::max(width, height) / std::min(width, height);
         if (std::fabs(screenAspect - m_displayAspect) > 0.03f * m_displayAspect)
            desc += " Aspect differs from display."s;
      }
      desc += " Applies to all tables."s;
      return desc;
   }
   case StepId::Fit:
      return m_fitEditable ? "Choose Cabinet Auto-fit mode. Fit Table keeps proportions (recommended); Fit Screen stretches to fill; Manual keeps the current view for fine-tuning."s
                           : "Set the cabinet screen size first (Screen Size step or Cabinet Settings), then auto-fit the table."s;
   case StepId::FitPos: return "Lower flipper position: where the bottom of the flipper bats sits on screen for the selected auto-fit mode (0% bottom, 20% high)."s;
   case StepId::Horizontal: return std::format("Horizontal Offset: shifts the rendered view left or right, in {}.", UnitName());
   case StepId::Vertical: return std::format("Vertical Offset: shifts the rendered view up or down, in {}.", UnitName());
   case StepId::ScaleX: return "Table X Scale: stretches the scene along the playfield width axis."s;
   case StepId::ScaleY: return "Table Y Scale: stretches the scene along the playfield height axis."s;
   case StepId::ScaleZ:
      return vs.mMode == ViewLayoutMode::Window ? "Table Z Scale: adjusts depth scaling. Window view keeps Y and Z scales linked."s
                                                : "Table Z Scale: stretches the scene along the vertical axis."s;
   case StepId::Rotation: return "Viewport Rotation: turns the rendered view in quarter turns. Applied on save so these controls stay upright."s;
   case StepId::LookAt:
      return vs.mMode == ViewLayoutMode::Legacy ? "Inclination: tilt of the camera view, in degrees."s : "Look at: point of the playfield the camera is aimed at, in percent."s;
   case StepId::FOV: return "Field Of View: widens or narrows the vertical perspective, in degrees."s;
   case StepId::Layback: return "Layback: fake visual stretch giving more depth (Legacy mode only)."s;
   case StepId::CameraX: return "Camera X: viewpoint offset across the playfield width from the bottom center."s;
   case StepId::CameraY: return "Camera Y: viewpoint height offset from the bottom center of the playfield."s;
   case StepId::CameraZ: return "Camera Z: viewpoint vertical offset (distance above the bottom of the table)."s;
   case StepId::WindowTop: return "Window Top Z: height of the screen/window above the top of the playfield (Window mode only)."s;
   case StepId::WindowBottom: return "Window Bottom Z: height of the screen/window above the bottom of the playfield (Window mode only)."s;
   case StepId::PlayerX: return std::format("Global player X position: left/right from the bottom center of the screen, in {}. Applies to all tables.", UnitName());
   case StepId::PlayerY: return std::format("Global player Y position: distance from the screen toward the player, in {}. Applies to all tables.", UnitName());
   case StepId::PlayerZ: return std::format("Global player Z position: eye height above the floor, in {}. Applies to all tables.", UnitName());
   case StepId::LockScale: return "When locked, changing one scale changes all axes equally. Window mode always keeps Y and Z linked."s;
   case StepId::Finish: return "Review your changes. Save them for this table, reset them, toggle advanced controls, open the full POV page, or discard and exit."s;
   }
   return ""s;
}

const char* PointOfViewWizardPage::GetStepIcon(StepId step) const
{
   switch (step)
   {
   case StepId::WindowRecommend: return ICON_LC_MONITOR;
   case StepId::ViewMode: return ICON_LC_EYE;
   case StepId::Units: return ICON_LC_RULER;
   case StepId::ScreenSize: return ICON_LC_MONITOR;
   case StepId::Fit: return ICON_LC_SCALE_3D;
   case StepId::FitPos: return ICON_LC_MOVE_VERTICAL;
   case StepId::Vertical: return ICON_LC_MOVE_VERTICAL;
   case StepId::Horizontal: return ICON_LC_MOVE_HORIZONTAL;
   case StepId::ScaleX: return ICON_LC_RECTANGLE_HORIZONTAL;
   case StepId::ScaleY: return ICON_LC_RECTANGLE_VERTICAL;
   case StepId::ScaleZ: return ICON_LC_SCALE_3D;
   case StepId::Rotation: return ICON_LC_REFRESH_CW;
   case StepId::LookAt: return ICON_LC_EYE;
   case StepId::FOV: return ICON_LC_LENS;
   case StepId::Layback: return ICON_LC_ROTATE_3D;
   case StepId::CameraX: return ICON_LC_MOVE_HORIZONTAL;
   case StepId::CameraY: return ICON_LC_MOVE_VERTICAL;
   case StepId::CameraZ: return ICON_LC_MOVE_3D;
   case StepId::WindowTop: return ICON_LC_ARROW_UP_FROM_LINE;
   case StepId::WindowBottom: return ICON_LC_ARROW_DOWN_FROM_LINE;
   case StepId::PlayerX:
   case StepId::PlayerY:
   case StepId::PlayerZ: return ICON_LC_MOVE_3D;
   case StepId::LockScale: return ICON_LC_LOCK;
   case StepId::Finish: return ICON_LC_SAVE;
   }
   return ICON_LC_SLIDERS_HORIZONTAL;
}

bool PointOfViewWizardPage::IsChoiceStep(StepId step) const
{
   return step == StepId::WindowRecommend || step == StepId::ViewMode || step == StepId::Units || step == StepId::Fit || step == StepId::LockScale;
}

int PointOfViewWizardPage::GetChoiceCount(StepId step) const
{
   switch (step)
   {
   case StepId::WindowRecommend: return 2;
   case StepId::ViewMode: return 3;
   case StepId::Units: return 2;
   case StepId::Fit: return 3;
   case StepId::LockScale: return 2;
   default: return 0;
   }
}

int PointOfViewWizardPage::GetChoiceValue(StepId step) const
{
   const ViewSetup& vs = GetViewSetup();
   switch (step)
   {
   case StepId::WindowRecommend: return m_windowRecommendChoice;
   case StepId::ViewMode: return vs.mMode == ViewLayoutMode::Window ? 0 : (vs.mMode == ViewLayoutMode::Camera ? 1 : 2);
   case StepId::Units: return IsImperial() ? 1 : 0;
   case StepId::Fit: return m_autoFitMode;
   case StepId::LockScale: return m_lockScale ? 0 : 1;
   default: return 0;
   }
}

bool PointOfViewWizardPage::IsChoiceDisabled(StepId step, int index) const { return step == StepId::Fit && index > 0 && !m_fitEditable; }

void PointOfViewWizardPage::SetChoiceValue(StepId step, int value)
{
   switch (step)
   {
   case StepId::WindowRecommend: m_windowRecommendChoice = clamp(value, 0, 1); break;

   case StepId::ViewMode:
   {
      ViewSetup& vs = GetViewSetup();
      const ViewLayoutMode target = value == 0 ? ViewLayoutMode::Window : value == 1 ? ViewLayoutMode::Camera : ViewLayoutMode::Legacy;
      if (vs.mMode == target)
         break;
      if (target == ViewLayoutMode::Window)
      {
         SwitchToWindow();
         break;
      }
      vs.mMode = target;
      m_autoFitMode = 0; // Legacy/Camera views must not be overwritten by cabinet auto-fit at startup
      m_pendingRotation = vs.mViewportRotation;
      m_animInitialized = false;
      m_dirty = true;
      OnViewChanged();
      RebuildSteps();
      RequestRebuild();
      break;
   }

   case StepId::Units:
   {
      value = clamp(value, 0, 1);
      if (value == (IsImperial() ? 1 : 0))
         break;
      g_settingsService.GetActiveSettings().SetPlayer_Units(value, false);
      g_settingsService.GetAppSettings().Save();
      m_animInitialized = false;
      RequestRebuild();
      break;
   }

   case StepId::Fit:
   {
      const int choice = clamp(value, 0, 2);
      if (choice > 0 && !m_fitEditable)
         break;
      const int previous = m_autoFitMode;
      m_autoFitMode = choice;
      if (choice > 0 && m_player->PerformAutoFit(choice, m_autoFitPos))
      {
         m_pendingRotation = GetViewSetup().mViewportRotation;
         OnViewChanged();
      }
      if (previous != choice || choice > 0)
         m_dirty = true;
      m_animInitialized = false;
      RebuildSteps();
      if (m_step >= static_cast<int>(m_steps.size()))
         m_step = std::max(0, static_cast<int>(m_steps.size()) - 1);
      RequestRebuild();
      break;
   }

   case StepId::LockScale: m_lockScale = clamp(value, 0, 1) == 0; break;

   default: break;
   }
}

string PointOfViewWizardPage::GetChoiceLabel(StepId step, int index) const
{
   switch (step)
   {
   case StepId::WindowRecommend: return index == 0 ? "Switch to Window (recommended)"s : std::format("Keep {} view", GetViewSetup().mMode == ViewLayoutMode::Legacy ? "Legacy" : "Camera");
   case StepId::ViewMode:
      switch (index)
      {
      case 0: return "Window (recommended)"s;
      case 1: return "Camera"s;
      default: return "Legacy"s;
      }
   case StepId::Units: return index == 1 ? "Imperial (inches)"s : "Metric (centimeters)"s;
   case StepId::Fit:
      switch (index)
      {
      case 0: return "Manual"s;
      case 1: return "Fit Table"s;
      case 2: return "Fit Screen"s;
      default: return ""s;
      }
   case StepId::LockScale: return index == 0 ? "Lock XYZ Scale"s : "Independent X/Y/Z"s;
   default: return ""s;
   }
}

string PointOfViewWizardPage::GetChoiceDescription(StepId step, int index) const
{
   switch (step)
   {
   case StepId::WindowRecommend:
      return index == 0 ? "Use the cabinet Window projection and apply Fit Table. Recommended for cabinet playfields."s
                        : "Continue with the current view. You can still switch later using Advanced controls."s;
   case StepId::ViewMode:
      switch (index)
      {
      case 0: return "Cabinet window projection: models the table behind the physical screen and uses screen size and player position. Recommended."s;
      case 1: return "Classic perspective camera for desktop or standard screens. Uses Camera X/Y/Z, Look at and Field Of View."s;
      default: return "Old compatibility projection with fixed camera fitting and Layback. Keeps old table POVs working."s;
      }
   case StepId::Units: return index == 1 ? "Show lengths in inches (US). Stored values are unchanged."s : "Show lengths in centimeters (metric). Stored values are unchanged."s;
   case StepId::Fit:
      switch (index)
      {
      case 0: return "Keep the current view and fine-tune it with the offsets and scales."s;
      case 1: return "Fit the whole table on screen without stretching. Recommended."s;
      case 2: return "Stretch the table to fill the whole screen."s;
      default: return ""s;
      }
   case StepId::LockScale:
      return index == 0 ? "Changing any scale changes all three axes equally. Recommended for proportional tables."s
                        : "Adjust each scale independently. Window mode still keeps Y and Z linked."s;
   default: return ""s;
   }
}

const char* PointOfViewWizardPage::GetChoiceIcon(StepId step, int index) const
{
   switch (step)
   {
   case StepId::WindowRecommend: return index == 0 ? ICON_LC_MONITOR : ICON_LC_EYE;
   case StepId::ViewMode: return index == 0 ? ICON_LC_MONITOR : index == 1 ? ICON_LC_EYE : ICON_LC_ROTATE_3D;
   case StepId::Units: return ICON_LC_RULER;
   case StepId::Fit: return index == 0 ? ICON_LC_SLIDERS_HORIZONTAL : index == 1 ? ICON_LC_RECTANGLE_VERTICAL : ICON_LC_MONITOR;
   case StepId::LockScale: return index == 0 ? ICON_LC_LOCK : ICON_LC_LOCK_OPEN;
   default: return ICON_LC_SLIDERS_HORIZONTAL;
   }
}

bool PointOfViewWizardPage::IsFloatStep(StepId step) const
{
   switch (step)
   {
   case StepId::ScreenSize:
   case StepId::FitPos:
   case StepId::Vertical:
   case StepId::Horizontal:
   case StepId::ScaleX:
   case StepId::ScaleY:
   case StepId::ScaleZ:
   case StepId::LookAt:
   case StepId::FOV:
   case StepId::Layback:
   case StepId::CameraX:
   case StepId::CameraY:
   case StepId::CameraZ:
   case StepId::WindowTop:
   case StepId::WindowBottom:
   case StepId::PlayerX:
   case StepId::PlayerY:
   case StepId::PlayerZ: return true;
   default: return false;
   }
}

bool PointOfViewWizardPage::IsFineTuneStep(StepId step) const
{
   if (GetViewSetup().mMode != ViewLayoutMode::Window)
      return false;
   return step == StepId::Vertical || step == StepId::Horizontal || step == StepId::ScaleX || step == StepId::ScaleY || step == StepId::ScaleZ || step == StepId::Rotation;
}

bool PointOfViewWizardPage::IsSymmetricStep(StepId step) const { return step == StepId::Vertical || step == StepId::Horizontal || step == StepId::Layback; }

float PointOfViewWizardPage::GetZoomDisplayScale() const
{
   const float realToVirtual = GetViewSetup().GetRealToVirtualScale(m_player->m_ptable);
   return realToVirtual > 0.001f ? 100.f / realToVirtual : 100.f;
}

float PointOfViewWizardPage::GetFloatValue(StepId step) const
{
   const ViewSetup& vs = GetViewSetup();
   const Settings& settings = GetTableSettings();
   const bool imperial = IsImperial();
   switch (step)
   {
   case StepId::Vertical: return Units::CmToDisplay(vs.mViewVOfs, imperial);
   case StepId::Horizontal: return Units::CmToDisplay(vs.mViewHOfs, imperial);
   case StepId::ScaleX: return vs.mSceneScaleX * GetZoomDisplayScale();
   case StepId::ScaleY: return vs.mSceneScaleY * GetZoomDisplayScale();
   case StepId::ScaleZ: return vs.mSceneScaleZ * GetZoomDisplayScale();
   case StepId::LookAt: return vs.mLookAt;
   case StepId::FOV: return vs.mFOV;
   case StepId::Layback: return vs.mLayback;
   case StepId::ScreenSize: return GetScreenDiagonalDisplay();
   case StepId::FitPos: return m_autoFitPos * 100.f;
   case StepId::CameraX: return Units::CmToDisplay(VPUTOCM(vs.mViewX), imperial);
   case StepId::CameraY: return Units::CmToDisplay(VPUTOCM(vs.mViewY), imperial);
   case StepId::CameraZ: return Units::CmToDisplay(VPUTOCM(vs.mViewZ), imperial);
   case StepId::WindowTop: return Units::CmToDisplay(VPUTOCM(vs.mWindowTopZOfs), imperial);
   case StepId::WindowBottom: return Units::CmToDisplay(VPUTOCM(vs.mWindowBottomZOfs), imperial);
   case StepId::PlayerX: return Units::CmToDisplay(settings.GetPlayer_ScreenPlayerX(), imperial);
   case StepId::PlayerY: return Units::CmToDisplay(settings.GetPlayer_ScreenPlayerY(), imperial);
   case StepId::PlayerZ: return Units::CmToDisplay(settings.GetPlayer_ScreenPlayerZ(), imperial);
   default: return 0.f;
   }
}

void PointOfViewWizardPage::SetFloatValue(StepId step, float value)
{
   ViewSetup& vs = GetViewSetup();
   const bool imperial = IsImperial();
   value = clamp(value, GetFloatMin(step), GetFloatMax(step));
   switch (step)
   {
   case StepId::Vertical: vs.mViewVOfs = Units::DisplayToCm(value, imperial); break;
   case StepId::Horizontal: vs.mViewHOfs = Units::DisplayToCm(value, imperial); break;
   case StepId::ScaleX:
   {
      const float newRaw = clamp(value / GetZoomDisplayScale(), 0.5f, 1.5f);
      const float delta = newRaw - vs.mSceneScaleX;
      vs.mSceneScaleX = newRaw;
      if (m_lockScale)
      {
         vs.mSceneScaleY = clamp(vs.mSceneScaleY + delta, 0.5f, 1.5f);
         vs.mSceneScaleZ = clamp(vs.mSceneScaleZ + delta, 0.5f, 1.5f);
      }
      break;
   }
   case StepId::ScaleY:
   {
      const float newRaw = clamp(value / GetZoomDisplayScale(), 0.5f, 1.5f);
      const float delta = newRaw - vs.mSceneScaleY;
      vs.mSceneScaleY = newRaw;
      if (vs.mMode == ViewLayoutMode::Window)
         vs.mSceneScaleZ = vs.mSceneScaleY; // Window projection keeps Y and Z scaling equal
      else if (m_lockScale)
         vs.mSceneScaleZ = clamp(vs.mSceneScaleZ + delta, 0.5f, 1.5f);
      if (m_lockScale)
         vs.mSceneScaleX = clamp(vs.mSceneScaleX + delta, 0.5f, 1.5f);
      break;
   }
   case StepId::ScaleZ:
   {
      const float newRaw = clamp(value / GetZoomDisplayScale(), 0.5f, 1.5f);
      const float delta = newRaw - vs.mSceneScaleZ;
      vs.mSceneScaleZ = newRaw;
      if (vs.mMode == ViewLayoutMode::Window)
         vs.mSceneScaleY = vs.mSceneScaleZ;
      else if (m_lockScale)
         vs.mSceneScaleY = clamp(vs.mSceneScaleY + delta, 0.5f, 1.5f);
      if (m_lockScale)
         vs.mSceneScaleX = clamp(vs.mSceneScaleX + delta, 0.5f, 1.5f);
      break;
   }
   case StepId::LookAt: vs.mLookAt = value; break;
   case StepId::FOV: vs.mFOV = value; break;
   case StepId::Layback: vs.mLayback = value; break;

   case StepId::FitPos:
      m_autoFitPos = clamp(value / 100.f, 0.f, 0.2f);
      if (m_autoFitMode > 0 && m_player->PerformAutoFit(m_autoFitMode, m_autoFitPos))
      {
         m_pendingRotation = vs.mViewportRotation;
         OnViewChanged();
      }
      m_dirty = true;
      return;

   case StepId::ScreenSize:
   {
      const float diagonalCm = Units::DisplayToCm(value, imperial);
      const float aspect = m_displayValid && m_displayAspect > 0.01f
         ? m_displayAspect
         : std::max(std::max(1.f, GetScreenWidthCm()), std::max(1.f, GetScreenHeightCm())) / std::max(1.f, std::min(GetScreenWidthCm(), GetScreenHeightCm()));
      const float width = clamp(diagonalCm * aspect / std::sqrt(aspect * aspect + 1.f), 5.f, 200.f);
      const float height = clamp(diagonalCm / std::sqrt(aspect * aspect + 1.f), 5.f, 200.f);
      Settings& active = g_settingsService.GetActiveSettings();
      active.SetPlayer_ScreenWidth(width, false);
      active.SetPlayer_ScreenHeight(height, false);
      m_globalDirty = true;
      if (m_autoFitMode > 0)
         m_dirty = true;
      UpdateWindowAfterGlobalChange();
      return;
   }

   case StepId::CameraX: vs.mViewX = CMTOVPU(Units::DisplayToCm(value, imperial)); break;
   case StepId::CameraY: vs.mViewY = CMTOVPU(Units::DisplayToCm(value, imperial)); break;
   case StepId::CameraZ: vs.mViewZ = CMTOVPU(Units::DisplayToCm(value, imperial)); break;
   case StepId::WindowTop:
      vs.mWindowTopZOfs = CMTOVPU(Units::DisplayToCm(value, imperial));
      SyncWindowViewFromGlobals();
      break;
   case StepId::WindowBottom:
      vs.mWindowBottomZOfs = CMTOVPU(Units::DisplayToCm(value, imperial));
      SyncWindowViewFromGlobals();
      break;
   case StepId::PlayerX:
   case StepId::PlayerY:
   case StepId::PlayerZ:
   {
      Settings& active = g_settingsService.GetActiveSettings();
      const float cm = Units::DisplayToCm(value, imperial);
      if (step == StepId::PlayerX)
         active.SetPlayer_ScreenPlayerX(cm, false);
      else if (step == StepId::PlayerY)
         active.SetPlayer_ScreenPlayerY(cm, false);
      else
         active.SetPlayer_ScreenPlayerZ(cm, false);
      m_globalDirty = true;
      SyncWindowViewFromGlobals();
      OnViewChanged();
      return;
   }
   default: return;
   }
   const bool wasAutoFit = m_autoFitMode != 0;
   if (IsFineTuneStep(step))
      m_autoFitMode = 0; // fine-tuning turns the startup auto-fit into manual so it is not overwritten on next start
   m_dirty = true;
   OnViewChanged();
   if (wasAutoFit && m_autoFitMode == 0)
      RebuildStepsKeepingStep(step);
}

float PointOfViewWizardPage::GetFloatMin(StepId step) const
{
   const bool imperial = IsImperial();
   switch (step)
   {
   case StepId::Vertical: return Units::CmToDisplay(-20.f, imperial);
   case StepId::Horizontal: return Units::CmToDisplay(-30.f, imperial);
   case StepId::ScaleX:
   case StepId::ScaleY:
   case StepId::ScaleZ: return 0.5f * GetZoomDisplayScale();
   case StepId::LookAt: return 0.f;
   case StepId::FOV: return 25.f;
   case StepId::Layback: return -90.f;
   case StepId::ScreenSize: return Units::CmToDisplay(20.f, imperial);
   case StepId::FitPos: return 0.f;
   case StepId::CameraX: return Units::CmToDisplay(-30.f, imperial);
   case StepId::CameraY: return Units::CmToDisplay(-100.f, imperial);
   case StepId::CameraZ: return Units::CmToDisplay(-100.f, imperial);
   case StepId::WindowTop:
   case StepId::WindowBottom: return Units::CmToDisplay(0.f, imperial);
   case StepId::PlayerX: return Units::CmToDisplay(-30.f, imperial);
   case StepId::PlayerY: return Units::CmToDisplay(-70.f, imperial);
   case StepId::PlayerZ: return Units::CmToDisplay(30.f, imperial);
   default: return 0.f;
   }
}

float PointOfViewWizardPage::GetFloatMax(StepId step) const
{
   const bool imperial = IsImperial();
   switch (step)
   {
   case StepId::Vertical: return Units::CmToDisplay(50.f, imperial);
   case StepId::Horizontal: return Units::CmToDisplay(30.f, imperial);
   case StepId::ScaleX:
   case StepId::ScaleY:
   case StepId::ScaleZ: return 1.5f * GetZoomDisplayScale();
   case StepId::LookAt: return 100.f;
   case StepId::FOV: return 90.f;
   case StepId::Layback: return 90.f;
   case StepId::ScreenSize: return Units::CmToDisplay(220.f, imperial);
   case StepId::FitPos: return 20.f;
   case StepId::CameraX: return Units::CmToDisplay(30.f, imperial);
   case StepId::CameraY: return Units::CmToDisplay(100.f, imperial);
   case StepId::CameraZ: return Units::CmToDisplay(100.f, imperial);
   case StepId::WindowTop:
   case StepId::WindowBottom: return Units::CmToDisplay(50.f, imperial);
   case StepId::PlayerX: return Units::CmToDisplay(30.f, imperial);
   case StepId::PlayerY: return Units::CmToDisplay(30.f, imperial);
   case StepId::PlayerZ: return Units::CmToDisplay(100.f, imperial);
   default: return 1.f;
   }
}

float PointOfViewWizardPage::GetFloatStep(StepId step) const
{
   const bool imperial = IsImperial();
   switch (step)
   {
   case StepId::Vertical:
   case StepId::Horizontal:
   case StepId::CameraX:
   case StepId::CameraY:
   case StepId::CameraZ:
   case StepId::WindowTop:
   case StepId::WindowBottom:
   case StepId::PlayerX:
   case StepId::PlayerY:
   case StepId::PlayerZ: return Units::LengthStepDisplay(imperial);
   case StepId::ScreenSize: return Units::DiagonalStepDisplay(imperial);
   case StepId::FitPos: return 1.f;
   case StepId::ScaleX:
   case StepId::ScaleY:
   case StepId::ScaleZ:
   case StepId::LookAt:
   case StepId::FOV:
   case StepId::Layback: return 1.f;
   default: return 1.f;
   }
}

float PointOfViewWizardPage::GetFloatScrollStep(StepId step) const { return NiceStep(GetFloatMax(step) - GetFloatMin(step)); }

float PointOfViewWizardPage::GetFloatNormalized(StepId step, float value) const
{
   const float minValue = GetFloatMin(step);
   const float maxValue = GetFloatMax(step);
   return maxValue > minValue ? clamp((value - minValue) / (maxValue - minValue), 0.f, 1.f) : 0.f;
}

float PointOfViewWizardPage::FromNormalized(StepId step, float normalized) const
{
   const float minValue = GetFloatMin(step);
   const float maxValue = GetFloatMax(step);
   return clamp(minValue + clamp(normalized, 0.f, 1.f) * (maxValue - minValue), minValue, maxValue);
}

string PointOfViewWizardPage::FormatFloatValue(StepId step, float value) const
{
   const bool imperial = IsImperial();
   switch (step)
   {
   case StepId::Vertical:
   case StepId::Horizontal: return Units::FormatDisplay(value, imperial, true, 1);
   case StepId::ScaleX:
   case StepId::ScaleY:
   case StepId::ScaleZ: return std::format("{:.0f} %", value);
   case StepId::LookAt: return GetViewSetup().mMode == ViewLayoutMode::Legacy ? std::format("{:.1f} deg", value) : std::format("{:.0f} %", value);
   case StepId::FOV: return std::format("{:.0f} deg", value);
   case StepId::Layback: return std::format("{:+.0f} deg", value);
   case StepId::FitPos: return std::format("{:.0f} %", value);
   case StepId::ScreenSize:
   case StepId::CameraX:
   case StepId::CameraY:
   case StepId::CameraZ:
   case StepId::WindowTop:
   case StepId::WindowBottom:
   case StepId::PlayerX:
   case StepId::PlayerY:
   case StepId::PlayerZ: return Units::FormatDisplay(value, imperial, false, 1);
   default: return std::format("{:.1f}", value);
   }
}

vector<std::pair<string, string>> PointOfViewWizardPage::GetSummaryRows() const
{
   vector<std::pair<string, string>> rows;
   const ViewSetup& vs = GetViewSetup();
   switch (vs.mMode)
   {
   case ViewLayoutMode::Window: rows.emplace_back("View mode"s, "Window"s); break;
   case ViewLayoutMode::Camera: rows.emplace_back("View mode"s, "Camera"s); break;
   case ViewLayoutMode::Legacy: rows.emplace_back("View mode"s, "Legacy"s); break;
   }
   for (const StepId step : m_steps)
   {
      if (step == StepId::Finish || step == StepId::ViewMode || step == StepId::WindowRecommend || step == StepId::Units)
         continue;
      if (step == StepId::FitPos && m_autoFitMode == 0)
         continue;
      if (step == StepId::Fit)
         rows.emplace_back("Auto-fit"s, GetChoiceLabel(step, m_autoFitMode));
      else if (step == StepId::LockScale)
         rows.emplace_back("Scale lock"s, m_lockScale ? "Locked"s : "Independent"s);
      else if (step == StepId::Rotation)
         rows.emplace_back(GetStepTitle(step), std::format("{:.0f}°", m_pendingRotation));
      else
         rows.emplace_back(GetStepTitle(step), FormatFloatValue(step, GetFloatValue(step)));
   }
   return rows;
}

string PointOfViewWizardPage::GetFinishChoiceLabel(FinishChoice choice) const
{
   switch (choice)
   {
   case FinishChoice::Save: return "Save for this table"s;
   case FinishChoice::Reset: return "Reset view"s;
   case FinishChoice::AdvancedControls: return m_advancedMode ? "Quick controls"s : "Advanced controls"s;
   case FinishChoice::Advanced: return "Full POV page"s;
   case FinishChoice::Discard: return "Discard & exit"s;
   default: return ""s;
   }
}

string PointOfViewWizardPage::GetFinishChoiceDescription(FinishChoice choice) const
{
   switch (choice)
   {
   case FinishChoice::Save: return "Store these settings in this table's settings file. The table file is not modified."s;
   case FinishChoice::Reset: return "Restore the previous view or the table's default view without leaving the wizard."s;
   case FinishChoice::AdvancedControls:
      return m_advancedMode ? "Hide the extra camera, window and cabinet adjustments and return to the quick cabinet flow."s
                            : "Show extra controls in this wizard: view mode, scale lock, camera XYZ, window Z offsets and global cabinet position."s;
   case FinishChoice::Advanced: return "Open the full Point of View settings page with all camera and window parameters."s;
   case FinishChoice::Discard: return "Leave without saving and restore the previous view."s;
   default: return ""s;
   }
}

const char* PointOfViewWizardPage::GetFinishChoiceIcon(FinishChoice choice) const
{
   switch (choice)
   {
   case FinishChoice::Save: return ICON_LC_SAVE;
   case FinishChoice::Reset: return ICON_LC_UNDO_2;
   case FinishChoice::AdvancedControls: return m_advancedMode ? ICON_LC_SLIDERS_HORIZONTAL : ICON_LC_SETTINGS;
   case FinishChoice::Advanced: return ICON_LC_EYE;
   case FinishChoice::Discard: return ICON_LC_X;
   default: return ICON_LC_SAVE;
   }
}

string PointOfViewWizardPage::GetResetChoiceLabel(ResetChoice choice) const
{
   switch (choice)
   {
   case ResetChoice::Previous: return "Restore previous view"s;
   case ResetChoice::Defaults: return "Restore table defaults"s;
   case ResetChoice::Back: return "Back"s;
   default: return ""s;
   }
}

string PointOfViewWizardPage::GetResetChoiceDescription(ResetChoice choice) const
{
   switch (choice)
   {
   case ResetChoice::Previous: return "Undo all changes made in this wizard and return to the first step."s;
   case ResetChoice::Defaults: return "Reset the table to its default Point of View and return to the first step."s;
   case ResetChoice::Back: return "Return to the finish actions without changing the view."s;
   default: return ""s;
   }
}

const char* PointOfViewWizardPage::GetResetChoiceIcon(ResetChoice choice) const
{
   switch (choice)
   {
   case ResetChoice::Previous: return ICON_LC_UNDO_2;
   case ResetChoice::Defaults: return ICON_LC_REFRESH_CW;
   case ResetChoice::Back: return ICON_LC_CIRCLE_ARROW_LEFT;
   default: return ICON_LC_UNDO_2;
   }
}

float PointOfViewWizardPage::GetSelectHoldProgress() const
{
   if (!m_selectHeld || m_selectLongFired)
      return 0.f;
   return clamp(static_cast<float>(SDL_GetTicks() - m_selectDownMs) / static_cast<float>(kSelectHoldMs), 0.f, 1.f);
}

void PointOfViewWizardPage::GoToStep(int step)
{
   step = clamp(step, 0, std::max(0, static_cast<int>(m_steps.size()) - 1));
   if (m_step == step)
      return;
   m_step = step;
   m_adjusting = false;
   m_adjustDirection = 0;
   m_animInitialized = false;
   if (CurrentStep() == StepId::Finish)
      m_finishChoice = FinishChoice::Save;
   RequestRebuild();
}

void PointOfViewWizardPage::NextStep()
{
   if (m_step + 1 < static_cast<int>(m_steps.size()))
      GoToStep(m_step + 1);
}

void PointOfViewWizardPage::BackStep()
{
   if (m_resetMenu)
   {
      m_resetMenu = false;
      return;
   }
   if (m_step > 0)
      GoToStep(m_step - 1);
   else
      DiscardAndClose();
}

void PointOfViewWizardPage::Confirm()
{
   if (!m_opened)
      return;
   if (m_resetMenu)
   {
      ExecuteResetChoice(m_resetChoice);
      return;
   }
   const StepId step = CurrentStep();
   if (step == StepId::WindowRecommend)
   {
      if (m_windowRecommendChoice == 0)
         SwitchToWindow();
      else
      {
         m_windowRecommendHandled = true;
         RebuildSteps();
      }
      m_step = 0;
      m_adjusting = false;
      m_adjustDirection = 0;
      m_animInitialized = false;
      RequestRebuild();
      return;
   }
   if (step == StepId::Finish)
   {
      ExecuteFinishChoice(m_finishChoice);
      return;
   }
   NextStep();
}

void PointOfViewWizardPage::SelectPrevItem()
{
   if (!m_opened)
      return;
   if (m_resetMenu)
   {
      constexpr int count = static_cast<int>(ResetChoice::Count);
      m_resetChoice = static_cast<ResetChoice>((static_cast<int>(m_resetChoice) + count - 1) % count);
      return;
   }
   // Navigation at the first step must not exit/discard the wizard: only the
   // explicit Cancel gestures (hold Select / Discard) may close it.
   if (m_step > 0)
      GoToStep(m_step - 1);
}

void PointOfViewWizardPage::SelectNextItem()
{
   if (!m_opened)
      return;
   if (m_resetMenu)
   {
      constexpr int count = static_cast<int>(ResetChoice::Count);
      m_resetChoice = static_cast<ResetChoice>((static_cast<int>(m_resetChoice) + 1) % count);
      return;
   }
   NextStep();
}

void PointOfViewWizardPage::ExecuteFinishChoice(FinishChoice choice)
{
   switch (choice)
   {
   case FinishChoice::Save: SaveAndClose(); break;
   case FinishChoice::Reset:
      m_resetMenu = true;
      m_resetChoice = ResetChoice::Previous;
      RequestRebuild();
      break;
   case FinishChoice::AdvancedControls:
      m_advancedMode = !m_advancedMode;
      m_finishChoice = FinishChoice::Save;
      m_animInitialized = false;
      RebuildSteps();
      m_step = 0;
      m_adjusting = false;
      m_adjustDirection = 0;
      RequestRebuild();
      break;
   case FinishChoice::Advanced:
   {
      CommitGlobalChanges();
      ViewSetup& vs = GetViewSetup();
      const float rotation = ViewSetup::NormalizeViewportRotation(m_pendingRotation);
      if (fabsf(rotation - vs.mViewportRotation) > 0.01f)
      {
         vs.mViewportRotation = rotation;
         OnViewChanged();
      }
      m_player->m_liveUI->m_inGameUI.Navigate("settings/pov"s);
      break;
   }
   case FinishChoice::Discard: DiscardAndClose(); break;
   default: break;
   }
}

void PointOfViewWizardPage::ExecuteResetChoice(ResetChoice choice)
{
   switch (choice)
   {
   case ResetChoice::Previous: RestorePreviousView(); break;
   case ResetChoice::Defaults: RestoreDefaultView(); break;
   case ResetChoice::Back:
      m_resetMenu = false;
      RequestRebuild();
      break;
   default: break;
   }
}

void PointOfViewWizardPage::RestorePreviousView()
{
   RestoreInitialGlobals();
   GetViewSetup() = m_initialViewSetup;
   m_autoFitMode = m_initialAutoFitMode;
   m_autoFitPos = m_initialAutoFitPos;
   m_pendingRotation = m_initialViewSetup.mViewportRotation;
   m_windowRecommendHandled = false;
   m_windowRecommendChoice = 0;
   m_dirty = false;
   m_resetMenu = false;
   m_adjusting = false;
   m_adjustDirection = 0;
   m_animInitialized = false;
   OnViewChanged();
   RebuildSteps();
   m_step = 0;
   RequestRebuild();
}

void PointOfViewWizardPage::RestoreDefaultView()
{
   GetViewSetup() = m_defaultViewSetup;
   ViewSetup& vs = GetViewSetup();
   m_windowRecommendHandled = false;
   m_windowRecommendChoice = 0;
   if (vs.mMode == ViewLayoutMode::Window)
   {
      m_autoFitMode = m_defaultAutoFitMode;
      m_autoFitPos = m_defaultAutoFitPos;
      if (m_autoFitMode > 0 && m_fitEditable && m_player->PerformAutoFit(m_autoFitMode, m_autoFitPos))
         m_pendingRotation = vs.mViewportRotation;
      else
      {
         m_pendingRotation = vs.mViewportRotation;
         SyncWindowViewFromGlobals();
      }
   }
   else
   {
      m_autoFitMode = 0;
      m_autoFitPos = m_defaultAutoFitPos;
      m_pendingRotation = vs.mViewportRotation;
   }
   m_dirty = true;
   m_resetMenu = false;
   m_adjusting = false;
   m_adjustDirection = 0;
   m_animInitialized = false;
   OnViewChanged();
   RebuildSteps();
   m_step = 0;
   RequestRebuild();
}

bool PointOfViewWizardPage::OnUISelectAction()
{
   if (!m_opened || m_steps.empty())
      return false;
   // Page-scoped Start-as-next contract: consume the Select press instead of the
   // default Save action. Update() observes the release for a short press (next)
   // and the hold duration for the back/cancel gesture.
   if (!m_selectHeld)
   {
      m_selectHeld = true;
      m_selectLongFired = false;
      m_selectDownMs = SDL_GetTicks();
   }
   return true;
}

void PointOfViewWizardPage::Save()
{
   if (m_opened)
      SaveAndClose();
}

void PointOfViewWizardPage::SaveAndClose()
{
   CommitGlobalChanges();
   Settings& tableSettings = GetTableSettings();
   const bool viewDirty = m_dirty;
   if (m_dirty)
   {
      ViewSetup& vs = GetViewSetup();
      vs.mViewportRotation = ViewSetup::NormalizeViewportRotation(m_pendingRotation);
      if (m_viewSetupId == ViewSetupID::Cabinet)
      {
         // A non-Window view must disable cabinet autofit for this table, otherwise
         // startup auto-fit (which forces Window mode) would override the chosen mode.
         tableSettings.Set(Settings::m_propPlayer_CabinetAutofitMode, vs.mMode == ViewLayoutMode::Window ? m_autoFitMode : 0, true);
         if (vs.mMode == ViewLayoutMode::Window)
            tableSettings.Set(Settings::m_propPlayer_CabinetAutofitPos, m_autoFitPos, true);
      }
      vs.SaveToSettings(tableSettings, m_viewSetupId, true);
      m_dirty = false;
   }
   // Persist the table file when view settings changed, or when editing a global
   // setting cleared/restored an existing table-level override.
   if (tableSettings.IsModified())
      tableSettings.Save();
   if (viewDirty)
   {
      m_savedNotifId = m_player->m_liveUI->PushNotification("Saved the point of view for this table"s, 5000, m_savedNotifId);
      OnViewChanged(); // Apply a staged viewport rotation to the live renderer
   }
   CloseAfterFinish();
}

void PointOfViewWizardPage::DiscardAndClose()
{
   if (m_opened)
   {
      RestoreInitialGlobals();
      g_settingsService.GetAppSettings().Save();
      GetViewSetup() = m_initialViewSetup;
      OnViewChanged();
      m_dirty = false;
   }
   CloseAfterFinish();
}

void PointOfViewWizardPage::CloseAfterFinish()
{
   if (!m_opened)
      return;
   if (IsStandalonePovEdit())
   {
      m_player->SetCloseState(Player::CS_CLOSE_APP);
      return;
   }
   if (m_player->m_playMode == Player::PlayMode::EditPOV && m_player->HasFrontendSession())
   {
      m_player->SetCloseState(Player::CS_STOP_PLAY);
      return;
   }
   m_player->m_liveUI->HideUI();
}

void PointOfViewWizardPage::BuildPage()
{
   // The desktop renderer uses the bespoke cabinet layout (RenderCabinetUI). This
   // model still exposes the current step as plain items for the fallback renderer.
   AddItem(std::make_unique<InGameUIItem>(InGameUIItem::LabelType::Header, GetStepTitle(CurrentStep())));
   AddItem(std::make_unique<InGameUIItem>(InGameUIItem::LabelType::Info, GetStepDescription(CurrentStep())));
}

void PointOfViewWizardPage::Update(float elapsedS)
{
   InGameUIPage::Update(elapsedS);
   if (!m_opened || m_steps.empty())
      return;

   const StepId step = CurrentStep();
   if (IsFloatStep(step))
   {
      const float target = GetFloatValue(step);
      if (!m_animInitialized || m_animStep != step)
      {
         m_animStep = step;
         m_animValue = target;
         m_animInitialized = true;
      }
      else
      {
         const float blend = 1.f - expf(-elapsedS * 18.f);
         m_animValue += (target - m_animValue) * blend;
         if (fabsf(target - m_animValue) < 0.0005f * std::max(1.f, fabsf(GetFloatStep(step))))
            m_animValue = target;
      }
   }
   else
   {
      m_animInitialized = false;
   }

   // Safety net: if the flipper release was consumed while the page was not
   // processing continuous input (e.g. window focus transition), end the gesture.
   if (m_adjusting)
   {
      InputManager& input = m_player->m_pininput;
      const bool leftHeld = input.IsPressed(input.GetLeftFlipperActionId()) || input.IsPressed(input.GetUILeftActionId());
      const bool rightHeld = input.IsPressed(input.GetRightFlipperActionId()) || input.IsPressed(input.GetUIRightActionId());
      if (!leftHeld && !rightHeld)
         ReleaseAdjustedItem();
   }

   if (m_selectHeld)
   {
      const uint64_t now = SDL_GetTicks();
      const bool pressed = m_player->m_pininput.IsPressed(m_player->m_pininput.GetStartActionId());
      if (pressed)
      {
         if (!m_selectLongFired && now - m_selectDownMs >= kSelectHoldMs)
         {
            m_selectLongFired = true;
            BackStep();
         }
      }
      else
      {
         m_selectHeld = false;
         if (!m_selectLongFired)
            Confirm();
      }
   }
}

void PointOfViewWizardPage::AdjustItem(float direction, bool isInitialPress)
{
   if (!m_opened || m_steps.empty())
      return;
   if (m_resetMenu)
   {
      if (!isInitialPress)
         return;
      constexpr int count = static_cast<int>(ResetChoice::Count);
      m_resetChoice = static_cast<ResetChoice>((static_cast<int>(m_resetChoice) + (direction > 0.f ? 1 : count - 1)) % count);
      return;
   }
   const StepId step = CurrentStep();
   if (step == StepId::Finish)
   {
      if (!isInitialPress)
         return;
      constexpr int count = static_cast<int>(FinishChoice::Count);
      const int current = static_cast<int>(m_finishChoice);
      m_finishChoice = static_cast<FinishChoice>((current + (direction > 0.f ? 1 : count - 1)) % count);
      return;
   }
   if (IsChoiceStep(step))
   {
      if (!isInitialPress)
         return;
      const int count = GetChoiceCount(step);
      if (count <= 0)
         return;
      const int current = GetChoiceValue(step);
      for (int offset = 1; offset <= count; ++offset)
      {
         const int next = (current + (direction > 0.f ? offset : count - offset)) % count;
         if (!IsChoiceDisabled(step, next))
         {
            SetChoiceValue(step, next);
            break;
         }
      }
      return;
   }
   if (step == StepId::Rotation)
   {
      if (!isInitialPress)
         return;
      // The rotation is applied when the wizard finishes (or hands over to the
      // advanced page): changing it live would rotate the rendered frame, and
      // with it the UI, making the remaining controls hard to read.
      int quarter = static_cast<int>(roundf(fmodf(m_pendingRotation, 360.f) / 90.f));
      quarter = ((quarter + (direction > 0.f ? 1 : -1)) % 4 + 4) % 4;
      m_pendingRotation = static_cast<float>(quarter * 90);
      const bool wasAutoFit = m_autoFitMode != 0;
      if (IsFineTuneStep(step))
         m_autoFitMode = 0;
      m_dirty = true;
      if (wasAutoFit && m_autoFitMode == 0)
         RebuildStepsKeepingStep(step);
      return;
   }
   if (!IsFloatStep(step))
      return;

   const float minValue = GetFloatMin(step);
   const float maxValue = GetFloatMax(step);
   const float grid = GetFloatStep(step);
   if (isInitialPress)
   {
      m_adjustStep = step;
      m_adjusting = true;
      m_adjustDirection = direction > 0.f ? 1 : -1;
      m_adjustStartMs = SDL_GetTicks();
      m_adjustLastNs = SDL_GetTicksNS();
      const float current = GetFloatValue(step);
      const float pos = (current - minValue) / grid;
      const float gridPos = roundf(pos);
      const float next = fabsf(pos - gridPos) < 0.001f ? gridPos + direction : (direction < 0.f ? floorf(pos) : ceilf(pos));
      m_adjustedValue = clamp(minValue + next * grid, minValue, maxValue);
      SetFloatValue(step, m_adjustedValue);
      return;
   }
   if (!m_adjusting || m_adjustStep != step)
      return;
   const uint64_t nowNs = SDL_GetTicksNS();
   const uint64_t nowMs = nowNs / 1000000;
   const float elapsed = clamp(static_cast<float>(static_cast<double>(nowNs - m_adjustLastNs) / 1000000000.), 0.f, 0.1f);
   m_adjustLastNs = nowNs;
   const uint64_t elapsedSincePress = nowMs >= m_adjustStartMs ? nowMs - m_adjustStartMs : 0;
   const float speedFactor = elapsedSincePress < 250 ? 1.f : elapsedSincePress < 500 ? 2.f : elapsedSincePress < 1000 ? 4.f : elapsedSincePress < 1500 ? 8.f : 16.f;
   m_adjustedValue = clamp(m_adjustedValue + direction * speedFactor * elapsed * GetFloatScrollStep(step), minValue, maxValue);
   SetFloatValue(step, m_adjustedValue);
}

void PointOfViewWizardPage::ReleaseAdjustedItem()
{
   if (!m_opened || !m_adjusting || m_steps.empty())
      return;
   const StepId step = CurrentStep();
   if (step == m_adjustStep && IsFloatStep(step))
   {
      const float minValue = GetFloatMin(step);
      const float maxValue = GetFloatMax(step);
      const float grid = GetFloatStep(step);
      const float snapped = clamp(minValue + roundf((m_adjustedValue - minValue) / grid) * grid, minValue, maxValue);
      m_adjustedValue = snapped;
      SetFloatValue(step, snapped);
   }
   m_adjusting = false;
   m_adjustDirection = 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Cabinet UI (bespoke, high-contrast layout designed for a playfield display viewed from standing distance)
// ---------------------------------------------------------------------------------------------------------------------

void PointOfViewWizardPage::RenderCabinetUI()
{
   const float dpi = m_player->m_liveUI->GetDPI();
   ImDrawList* const dl = ImGui::GetWindowDrawList();
   ImFont* const font = ImGui::GetFont();
   const float baseFont = ImGui::GetFontSize();
   const ImVec2 pos = ImGui::GetCursorScreenPos();
   const ImVec2 size = ImGui::GetContentRegionAvail();
   if (size.x < 80.f || size.y < 80.f || m_steps.empty())
      return;

   const float outerPad = clamp(std::min(size.x, size.y) * 0.022f, 8.f * dpi, 22.f * dpi);
   const ImVec4 content(pos.x + outerPad, pos.y + outerPad, size.x - 2.f * outerPad, size.y - 2.f * outerPad);
   const bool wide = content.z > content.w * 1.25f;

   // On wide frames the panel docks to the right, keeping a large part of the live
   // table preview visible on the left. On square/portrait cabinet frames the panel
   // docks to the bottom of the UI inset, stays translucent and keeps more of the
   // live playfield visible above and behind it.
   ImVec4 panel;
   if (wide)
   {
      const float panelW = clamp(content.z * 0.56f, std::min(content.z, 560.f * dpi), 900.f * dpi);
      panel = ImVec4(content.x + content.z - panelW, content.y, panelW, content.w);
   }
   else
   {
      const float panelH = std::min(content.w, std::max(500.f * dpi, content.w * 0.70f));
      panel = ImVec4(content.x, content.y + content.w - panelH, content.z, panelH);
   }

   if (wide && content.z - panel.z > 150.f * dpi)
   {
      // Live preview badge in the exposed left area
      const float badgeH = 30.f * dpi;
      const ImVec2 badgePos(content.x + 12.f * dpi, content.y + 12.f * dpi);
      const string badgeText = "LIVE TABLE PREVIEW"s;
      const float badgeSize = std::max(11.f * dpi, baseFont * 0.62f);
      const float textW = TrackedTextWidth(font, badgeSize, badgeText, badgeSize * 0.12f);
      const float iconW = TextW(font, badgeSize * 1.2f, ICON_LC_EYE);
      const float badgeW = iconW + 8.f * dpi + textW + 24.f * dpi;
      DrawRoundedCard(dl, badgePos, badgePos + ImVec2(badgeW, badgeH), badgeH * 0.5f, IM_COL32(10, 13, 20, 145), IM_COL32(255, 255, 255, 40), 1.f, dpi);
      dl->AddText(font, badgeSize * 1.2f, ImVec2(badgePos.x + 11.f * dpi, badgePos.y + (badgeH - badgeSize * 1.35f) * 0.5f), kColAccent, ICON_LC_EYE);
      DrawTrackedText(dl, font, badgeSize, ImVec2(badgePos.x + 11.f * dpi + iconW + 8.f * dpi, badgePos.y + (badgeH - badgeSize * 1.25f) * 0.5f), kColDim, badgeText, badgeSize * 0.12f);
   }

   const float panelRadius = 20.f * dpi;
   dl->AddRectFilled(ImVec2(panel.x + 4.f * dpi, panel.y + 6.f * dpi), ImVec2(panel.x + panel.z + 4.f * dpi, panel.y + panel.w + 6.f * dpi), IM_COL32(0, 0, 0, 46), panelRadius);
   dl->AddRectFilled(ImVec2(panel.x, panel.y), ImVec2(panel.x + panel.z, panel.y + panel.w), kColPanel, panelRadius);
   dl->AddRect(ImVec2(panel.x, panel.y), ImVec2(panel.x + panel.z, panel.y + panel.w), kColPanelBorder, panelRadius, 0, 1.2f * dpi);
   // Subtle accent hairline along the top edge
   dl->AddLine(ImVec2(panel.x + panelRadius, panel.y + 1.f * dpi), ImVec2(panel.x + panel.z - panelRadius, panel.y + 1.f * dpi), IM_COL32(112, 182, 255, 90), 1.5f * dpi);

   const float pad = clamp(std::min(panel.z, panel.w) * 0.035f, 16.f * dpi, 28.f * dpi);
   const ImVec4 inner(panel.x + pad, panel.y + pad, panel.z - 2.f * pad, panel.w - 2.f * pad);
   const float hintH = clamp(baseFont * 2.85f, 52.f * dpi, 78.f * dpi);
   const float gap = 12.f * dpi;
   const ImVec4 hintsRect(inner.x, inner.y + inner.w - hintH, inner.z, hintH);
   const ImVec4 mainRect(inner.x, inner.y, inner.z, inner.w - hintH - gap);

   const float headerH = clamp(baseFont * 5.35f, 88.f * dpi, 124.f * dpi);
   const ImVec4 headerRect(mainRect.x, mainRect.y, mainRect.z, std::min(headerH, mainRect.w * 0.42f));
   const ImVec4 deckRect(mainRect.x, headerRect.y + headerRect.w + gap, mainRect.z, std::max(1.f, mainRect.w - headerRect.w - gap));

   RenderHeader(dl, font, headerRect, dpi, baseFont);
   RenderDeck(dl, font, deckRect, dpi, baseFont);
   RenderHints(dl, font, hintsRect, dpi, baseFont);
}

void PointOfViewWizardPage::RenderHeader(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont)
{
   const StepId step = CurrentStep();
   const int stepCount = static_cast<int>(m_steps.size());
   const int stepIndex = clamp(m_step, 0, std::max(0, stepCount - 1));

   const float eyebrowSize = std::max(10.f * dpi, baseFont * 0.62f);
   const float titleSize = std::min(baseFont * 2.15f, rect.z * 0.28f);
   const float descSize = std::max(12.f * dpi, baseFont * 0.86f);

   // Right block: table pill + step counter + progress segments
   const float rightW = std::min(210.f * dpi, rect.z * 0.34f);
   const float leftW = rect.z - rightW - 18.f * dpi;
   const float padY = 2.f * dpi;

   // Accent bar
   dl->AddRectFilled(ImVec2(rect.x, rect.y + 2.f * dpi), ImVec2(rect.x + 4.f * dpi, rect.y + rect.w - 2.f * dpi), kColAccent, 2.f * dpi);

   const float contentX = rect.x + 16.f * dpi;
   const float eyebrowY = rect.y + padY;
   DrawTrackedText(dl, font, eyebrowSize, ImVec2(contentX, eyebrowY), kColAccent, "CABINET VIEW SETUP"s, eyebrowSize * 0.13f);

   const string headerTitle = m_resetMenu ? "Reset view"s : GetStepTitle(step);
   const string headerDesc = m_resetMenu ? "Restore the previous view or the table's default Point of View, then return to the first step."s : GetStepDescription(step);

   const float titleY = eyebrowY + eyebrowSize * 1.45f;
   const string title = Ellipsize(font, titleSize, headerTitle, leftW - 16.f * dpi);
   dl->AddText(font, titleSize, ImVec2(contentX, titleY), kColText, title.c_str());

   const float descY = titleY + font->CalcTextSizeA(titleSize, FLT_MAX, 0.f, "Ag").y + 3.f * dpi;
   const float descH = std::min(rect.y + rect.w - descY, font->CalcTextSizeA(descSize, FLT_MAX, leftW - 16.f * dpi, headerDesc.c_str()).y);
   if (descH > 0.f)
      DrawWrappedText(dl, font, descSize, ImVec2(contentX, descY), kColDim, headerDesc, leftW - 16.f * dpi);

   // Right side
   const float rightX = rect.x + rect.z - 2.f * dpi;
   const string tableName = m_player->m_ptable->m_tableName.empty() ? "This table"s : m_player->m_ptable->m_tableName;
   const float pillH = 26.f * dpi;
   const float pillSize = std::max(10.f * dpi, baseFont * 0.68f);
   const float pillIconW = TextW(font, pillSize * 1.2f, ICON_LC_EYE);
   const float pillTextW = std::min(TextW(font, pillSize, tableName), rightW - pillIconW - 32.f * dpi);
   const float pillW = std::min(rightW, pillIconW + 8.f * dpi + pillTextW + 22.f * dpi);
   const ImVec2 pillMin(rightX - pillW, rect.y + padY);
   DrawRoundedCard(dl, pillMin, pillMin + ImVec2(pillW, pillH), pillH * 0.5f, IM_COL32(255, 255, 255, 14), IM_COL32(255, 255, 255, 32), 1.f, dpi);
   dl->AddText(font, pillSize * 1.2f, ImVec2(pillMin.x + 10.f * dpi, pillMin.y + (pillH - pillSize * 1.2f) * 0.5f - 1.f * dpi), kColAccent, ICON_LC_EYE);
   const string pillText = Ellipsize(font, pillSize, tableName, rightW - pillIconW - 32.f * dpi);
   dl->AddText(font, pillSize, ImVec2(pillMin.x + 10.f * dpi + pillIconW + 7.f * dpi, pillMin.y + (pillH - pillSize * 1.25f) * 0.5f), kColText, pillText.c_str());

   const float stepY = pillMin.y + pillH + 8.f * dpi;
   const float stepSize = std::max(10.f * dpi, baseFont * 0.66f);
   const string stepText = m_resetMenu ? "RESET VIEW"s : std::format("STEP {} OF {}", stepIndex + 1, stepCount);
   DrawTrackedTextRight(dl, font, stepSize, rightX, stepY, kColFaint, stepText, stepSize * 0.10f);

   if (!m_resetMenu)
   {
      const float segY = stepY + stepSize * 1.65f;
      const float segH = 5.f * dpi;
      const float segGap = 4.f * dpi;
      const float segW = (rightW - segGap * (stepCount - 1)) / std::max(1, stepCount);
      for (int i = 0; i < stepCount; ++i)
      {
         const float x0 = rightX - rightW + i * (segW + segGap);
         const ImU32 col = i == stepIndex ? kColAccent : (i < stepIndex ? IM_COL32(112, 182, 255, 150) : IM_COL32(255, 255, 255, 30));
         dl->AddRectFilled(ImVec2(x0, segY), ImVec2(x0 + segW, segY + segH), col, segH * 0.5f);
      }
   }
}

void PointOfViewWizardPage::RenderDeck(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont)
{
   const StepId step = CurrentStep();
   const ImVec4 deck(rect.x, rect.y, rect.z, rect.w);
   dl->AddRectFilled(ImVec2(deck.x, deck.y), ImVec2(deck.x + deck.z, deck.y + deck.w), IM_COL32(10, 13, 20, 46), 14.f * dpi);
   dl->AddRect(ImVec2(deck.x, deck.y), ImVec2(deck.x + deck.z, deck.y + deck.w), IM_COL32(255, 255, 255, 30), 14.f * dpi, 0, 1.f * dpi);

   const float deckPad = clamp(std::min(deck.z, deck.w) * 0.04f, 12.f * dpi, 22.f * dpi);
   const ImVec4 inner(deck.x + deckPad, deck.y + deckPad, deck.z - 2.f * deckPad, deck.w - 2.f * deckPad);
   if (m_resetMenu)
   {
      RenderResetChoices(dl, font, inner, dpi, baseFont);
      return;
   }
   const bool showPreview = step != StepId::Finish && inner.z >= 560.f * dpi && inner.w >= 190.f * dpi;
   const float previewW = showPreview ? clamp(inner.z * 0.30f, 180.f * dpi, 280.f * dpi) : 0.f;
   const float colGap = showPreview ? 18.f * dpi : 0.f;

   if (showPreview)
   {
      const ImVec4 previewRect(inner.x, inner.y, previewW, inner.w);
      RenderPreview(dl, font, previewRect, dpi, baseFont);
      const ImVec4 controlRect(inner.x + previewW + colGap, inner.y, inner.z - previewW - colGap, inner.w);
      if (IsChoiceStep(step))
         RenderChoices(dl, font, controlRect, dpi, baseFont, step);
      else if (step == StepId::Rotation)
         RenderRotationControl(dl, font, controlRect, dpi, baseFont);
      else
         RenderFloatControl(dl, font, controlRect, dpi, baseFont, step);
   }
   else if (step == StepId::Finish)
   {
      const auto rows = GetSummaryRows();
      const bool manyRows = rows.size() > 10;
      const float summaryW = inner.z * (manyRows ? 0.50f : 0.43f);
      const ImVec4 summaryRect(inner.x, inner.y, summaryW, inner.w);
      const ImVec4 choicesRect(inner.x + summaryW + 18.f * dpi, inner.y, inner.z - summaryW - 18.f * dpi, inner.w);
      // Summary column (switch to two compact columns when advanced controls add many rows)
      DrawTrackedText(dl, font, std::max(11.f * dpi, baseFont * 0.66f), ImVec2(summaryRect.x, summaryRect.y), kColAccent, "CURRENT SETTINGS"s, baseFont * 0.07f);
      const float rowTop = summaryRect.y + baseFont * 1.55f;
      const int cols = manyRows ? 2 : 1;
      const int perCol = (static_cast<int>(rows.size()) + cols - 1) / std::max(1, cols);
      const float colGap = 12.f * dpi;
      const float colW = (summaryRect.z - colGap * (cols - 1)) / cols;
      const float rowH = std::min(46.f * dpi, (summaryRect.w - baseFont * 1.55f) / std::max(1, perCol));
      const float rowLabelSize = std::max(11.f * dpi, baseFont * (manyRows ? 0.74f : 0.84f));
      const float rowValueSize = std::max(12.f * dpi, baseFont * (manyRows ? 0.84f : 0.96f));
      for (int i = 0; i < static_cast<int>(rows.size()); ++i)
      {
         const int col = i / std::max(1, perCol);
         const int row = i % std::max(1, perCol);
         const float x = summaryRect.x + col * (colW + colGap);
         const float y = rowTop + row * rowH;
         const float midY = y + rowH * 0.5f;
         const string labelText = Ellipsize(font, rowLabelSize, rows[i].first, colW * 0.58f);
         dl->AddText(font, rowLabelSize, ImVec2(x, midY - rowLabelSize * 0.65f), kColDim, labelText.c_str());
         const string valueText = Ellipsize(font, rowValueSize, rows[i].second, colW * 0.50f);
         const float valueW = TextW(font, rowValueSize, valueText);
         dl->AddText(font, rowValueSize, ImVec2(x + colW - valueW, midY - rowValueSize * 0.65f), kColText, valueText.c_str());
         if (row + 1 < perCol && i + 1 < static_cast<int>(rows.size()))
            dl->AddLine(ImVec2(x, y + rowH - 0.5f * dpi), ImVec2(x + colW, y + rowH - 0.5f * dpi), kColSeparator, 1.f * dpi);
      }
      RenderFinishChoices(dl, font, choicesRect, dpi, baseFont);
   }
   else
   {
      if (IsChoiceStep(step))
         RenderChoices(dl, font, inner, dpi, baseFont, step);
      else if (step == StepId::Rotation)
         RenderRotationControl(dl, font, inner, dpi, baseFont);
      else
         RenderFloatControl(dl, font, inner, dpi, baseFont, step);
   }
}

void PointOfViewWizardPage::RenderPreview(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont)
{
   const StepId step = CurrentStep();
   // Caption above/below the stylised playfield screen
   const float captionSize = std::max(9.f * dpi, baseFont * 0.52f);
   DrawTrackedTextCentered(dl, font, captionSize, rect.x + rect.z * 0.5f, rect.y, kColFaint, "VIEW PREVIEW"s, captionSize * 0.12f);

   const float top = rect.y + captionSize * 1.9f;
   const float availH = rect.w - captionSize * 1.9f;
   const float screenAspect = 0.62f; // portrait playfield display
   float screenH = availH * 0.90f;
   float screenW = screenH * screenAspect;
   if (screenW > rect.z * 0.84f)
   {
      screenW = rect.z * 0.84f;
      screenH = screenW / screenAspect;
   }
   const ImVec2 screenMin(rect.x + (rect.z - screenW) * 0.5f, top + (availH - screenH) * 0.5f);
   const ImVec2 screenMax(screenMin.x + screenW, screenMin.y + screenH);

   // Screen bezel
   dl->AddRectFilled(screenMin - ImVec2(6.f * dpi, 6.f * dpi), screenMax + ImVec2(6.f * dpi, 6.f * dpi), IM_COL32(4, 6, 10, 255), 10.f * dpi);
   dl->AddRect(screenMin - ImVec2(6.f * dpi, 6.f * dpi), screenMax + ImVec2(6.f * dpi, 6.f * dpi), IM_COL32(255, 255, 255, 48), 10.f * dpi, 0, 1.4f * dpi);
   dl->AddRectFilled(screenMin, screenMax, IM_COL32(16, 24, 36, 255), 4.f * dpi);

   // Table silhouette parameters
   const float tableAspect = m_player->m_ptable->m_bottom > m_player->m_ptable->m_top
      ? clamp((m_player->m_ptable->m_right - m_player->m_ptable->m_left) / (m_player->m_ptable->m_bottom - m_player->m_ptable->m_top), 0.35f, 0.65f)
      : 0.45f;
   float scale = 0.84f;
   float scaleX = 1.f;
   float scaleY = 1.f;
   float offsetX = 0.f;
   float offsetY = 0.f;
   const ViewSetup& vs = GetViewSetup();
   if (step == StepId::Fit)
   {
      if (m_autoFitMode == 2)
         scale = 1.0f;
      else if (m_autoFitMode == 0)
         scale = clamp(0.80f * (vs.mSceneScaleX / std::max(0.4f, 0.8f)), 0.72f, 1.0f);
      else
         scale = 0.84f;
   }
   else if (step == StepId::Vertical)
   {
      const float v = Units::DisplayToCm(m_animInitialized ? m_animValue : GetFloatValue(step), IsImperial());
      offsetY = clamp(v / 50.f, -0.4f, 0.7f) * screenH * 0.30f;
   }
   else if (step == StepId::Horizontal)
   {
      const float v = Units::DisplayToCm(m_animInitialized ? m_animValue : GetFloatValue(step), IsImperial());
      offsetX = clamp(v / 30.f, -1.f, 1.f) * screenW * 0.28f;
   }
   else if (step == StepId::ScaleX)
   {
      const float norm = GetFloatNormalized(step, m_animInitialized ? m_animValue : GetFloatValue(step));
      scaleX = 0.70f + norm * 0.60f;
   }
   else if (step == StepId::ScaleY || step == StepId::ScaleZ)
   {
      const float norm = GetFloatNormalized(step, m_animInitialized ? m_animValue : GetFloatValue(step));
      scaleY = 0.70f + norm * 0.60f;
   }
   else if (step == StepId::Rotation)
   {
      scale = 0.84f;
   }

   float tableW = screenW * tableAspect * 1.42f * scale * scaleX;
   float tableH = screenH * scale * 0.94f * scaleY;
   if (step == StepId::Fit && m_autoFitMode == 1)
   {
      // Fit table: preserve the table proportions inside the screen
      const float fitScale = std::min((screenW * 0.86f) / (tableW / scale), (screenH * 0.90f) / (tableH / scale));
      tableW = (screenW * tableAspect * 1.42f) * fitScale;
      tableH = (screenH * 0.94f) * fitScale;
   }
   const ImVec2 tableCenter(screenMin.x + screenW * 0.5f + offsetX, screenMin.y + screenH * 0.5f + offsetY);
   ImVec2 tableMin(tableCenter.x - tableW * 0.5f, tableCenter.y - tableH * 0.5f);
   ImVec2 tableMax(tableCenter.x + tableW * 0.5f, tableCenter.y + tableH * 0.5f);

   dl->PushClipRect(screenMin, screenMax, true);
   if (step == StepId::Rotation)
   {
      const float angle = ANGTORAD(m_pendingRotation);
      const float c = cosf(angle), s = sinf(angle);
      const ImVec2 corners[4]
         = { ImVec2(-tableW * 0.5f, -tableH * 0.5f), ImVec2(tableW * 0.5f, -tableH * 0.5f), ImVec2(tableW * 0.5f, tableH * 0.5f), ImVec2(-tableW * 0.5f, tableH * 0.5f) };
      ImVec2 rotated[4];
      for (int i = 0; i < 4; ++i)
         rotated[i] = ImVec2(tableCenter.x + corners[i].x * c - corners[i].y * s, tableCenter.y + corners[i].x * s + corners[i].y * c);
      dl->AddConvexPolyFilled(rotated, 4, IM_COL32(38, 82, 128, 230));
      dl->AddPolyline(rotated, 4, IM_COL32(150, 210, 255, 230), 1.6f * dpi, ImDrawFlags_Closed);
   }
   else
   {
      DrawRoundedCard(dl, tableMin, tableMax, 6.f * dpi, IM_COL32(31, 66, 102, 235), IM_COL32(142, 204, 255, 210), 1.3f, dpi);
      // Stylised playfield features: bumpers and flippers
      const float cx = tableCenter.x;
      const float topY = tableMin.y;
      const float h = tableMax.y - tableMin.y;
      const float w = tableMax.x - tableMin.x;
      const ImU32 feature = IM_COL32(170, 218, 255, 170);
      dl->AddCircleFilled(ImVec2(cx, topY + h * 0.26f), w * 0.12f, IM_COL32(112, 182, 255, 100), 20);
      dl->AddCircle(ImVec2(cx, topY + h * 0.26f), w * 0.12f, feature, 20, 1.3f * dpi);
      dl->AddCircleFilled(ImVec2(cx - w * 0.20f, topY + h * 0.42f), w * 0.10f, IM_COL32(112, 182, 255, 80), 18);
      dl->AddCircle(ImVec2(cx - w * 0.20f, topY + h * 0.42f), w * 0.10f, feature, 18, 1.2f * dpi);
      dl->AddCircleFilled(ImVec2(cx + w * 0.21f, topY + h * 0.44f), w * 0.10f, IM_COL32(112, 182, 255, 80), 18);
      dl->AddCircle(ImVec2(cx + w * 0.21f, topY + h * 0.44f), w * 0.10f, feature, 18, 1.2f * dpi);
      // Flippers
      const float flipperY = topY + h * 0.76f;
      dl->AddLine(ImVec2(cx - w * 0.30f, flipperY), ImVec2(cx - w * 0.08f, flipperY + h * 0.08f), IM_COL32(210, 236, 255, 230), 4.f * dpi);
      dl->AddLine(ImVec2(cx + w * 0.30f, flipperY), ImVec2(cx + w * 0.08f, flipperY + h * 0.08f), IM_COL32(210, 236, 255, 230), 4.f * dpi);
      dl->AddCircleFilled(ImVec2(cx - w * 0.30f, flipperY), 2.8f * dpi, IM_COL32(230, 244, 255, 255), 12);
      dl->AddCircleFilled(ImVec2(cx + w * 0.30f, flipperY), 2.8f * dpi, IM_COL32(230, 244, 255, 255), 12);
   }
   dl->PopClipRect();
   dl->AddRect(screenMin, screenMax, IM_COL32(142, 204, 255, 150), 4.f * dpi, 0, 1.2f * dpi);

   // Direction cues beside the screen for offset steps
   const ImU32 cue = IM_COL32(112, 182, 255, 200);
   if (step == StepId::Vertical)
   {
      const float ax = screenMax.x + 13.f * dpi;
      const float midY = (screenMin.y + screenMax.y) * 0.5f;
      dl->AddTriangleFilled(ImVec2(ax, midY - 34.f * dpi), ImVec2(ax - 5.f * dpi, midY - 24.f * dpi), ImVec2(ax + 5.f * dpi, midY - 24.f * dpi), cue);
      dl->AddTriangleFilled(ImVec2(ax, midY + 34.f * dpi), ImVec2(ax - 5.f * dpi, midY + 24.f * dpi), ImVec2(ax + 5.f * dpi, midY + 24.f * dpi), cue);
      dl->AddLine(ImVec2(ax, midY - 22.f * dpi), ImVec2(ax, midY + 22.f * dpi), cue, 1.5f * dpi);
   }
   else if (step == StepId::Horizontal)
   {
      const float midY = (screenMin.y + screenMax.y) * 0.5f;
      const float ay = midY + 32.f * dpi;
      dl->AddTriangleFilled(ImVec2(screenMax.x + 26.f * dpi, ay), ImVec2(screenMax.x + 16.f * dpi, ay - 5.f * dpi), ImVec2(screenMax.x + 16.f * dpi, ay + 5.f * dpi), cue);
      dl->AddTriangleFilled(ImVec2(screenMax.x + 14.f * dpi, ay), ImVec2(screenMax.x + 24.f * dpi, ay - 5.f * dpi), ImVec2(screenMax.x + 24.f * dpi, ay + 5.f * dpi), cue);
   }
}

void PointOfViewWizardPage::RenderChoices(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont, StepId step)
{
   const int count = GetChoiceCount(step);
   if (count <= 0)
      return;
   const int selected = GetChoiceValue(step);
   const float gap = 9.f * dpi;
   const float cardH = (rect.w - gap * (count - 1)) / count;
   const float labelSize = std::max(13.f * dpi, baseFont * (count > 2 ? 1.02f : 1.12f));
   const float descSize = std::max(10.f * dpi, baseFont * 0.76f);
   const float iconSize = std::max(20.f * dpi, baseFont * (count > 2 ? 1.35f : 1.50f));

   for (int i = 0; i < count; ++i)
   {
      const ImVec2 cardMin(rect.x, rect.y + i * (cardH + gap));
      const ImVec2 cardMax(rect.x + rect.z, cardMin.y + cardH);
      ImGui::SetCursorScreenPos(cardMin);
      const string id = std::format("##povwiz_choice_{}_{}", static_cast<int>(step), i);
      const bool clicked = ImGui::InvisibleButton(id.c_str(), ImVec2(rect.z, cardH));
      const bool hovered = ImGui::IsItemHovered();
      const bool isSelected = i == selected;
      const bool disabled = IsChoiceDisabled(step, i);
      const ImU32 bg = disabled ? IM_COL32(255, 255, 255, 5) : isSelected ? kColCardSelected : hovered ? kColCardHover : kColCard;
      const ImU32 border = isSelected && !disabled ? kColAccent : hovered && !disabled ? IM_COL32(255, 255, 255, 70) : kColCardBorder;
      DrawRoundedCard(dl, cardMin, cardMax, 11.f * dpi, bg, border, isSelected && !disabled ? 2.2f : 1.f, dpi);
      if (isSelected && !disabled)
         dl->AddRectFilled(ImVec2(cardMin.x, cardMin.y + 8.f * dpi), ImVec2(cardMin.x + 4.f * dpi, cardMax.y - 8.f * dpi), kColAccent, 2.f * dpi);

      const float padX = 15.f * dpi;
      const ImU32 iconCol = disabled ? kColFaint : isSelected ? kColAccentBright : kColDim;
      const float iconY = cardMin.y + (cardH - iconSize * 1.2f) * 0.5f;
      dl->AddText(font, iconSize, ImVec2(cardMin.x + padX, iconY), iconCol, GetChoiceIcon(step, i));

      const float textX = cardMin.x + padX + iconSize + 11.f * dpi;
      const float textMaxW = cardMax.x - textX - 38.f * dpi;
      const bool showDesc = cardH > 42.f * dpi;
      const string label = Ellipsize(font, labelSize, GetChoiceLabel(step, i), textMaxW);
      const string desc = GetChoiceDescription(step, i);
      const float descH = showDesc ? std::min(TextSizeWrapped(font, descSize, desc, textMaxW).y, cardH - labelSize * 1.35f - 10.f * dpi) : 0.f;
      const float textBlockH = labelSize * 1.28f + (showDesc && descH > 0.f ? descH + 3.f * dpi : 0.f);
      const float labelY = cardMin.y + (cardH - textBlockH) * 0.5f;
      dl->AddText(font, labelSize, ImVec2(textX, labelY), disabled ? kColFaint : isSelected ? kColText : kColDim, label.c_str());
      if (showDesc && descH > 0.f)
      {
         dl->PushClipRect(ImVec2(textX, labelY + labelSize * 1.28f + 2.f * dpi), ImVec2(cardMax.x - 38.f * dpi, cardMax.y - 6.f * dpi), true);
         DrawWrappedText(dl, font, descSize, ImVec2(textX, labelY + labelSize * 1.28f + 2.f * dpi), disabled ? IM_COL32(112, 124, 144, 160) : kColFaint, desc, textMaxW);
         dl->PopClipRect();
      }
      DrawCircleCheck(dl, ImVec2(cardMax.x - 21.f * dpi, cardMin.y + cardH * 0.5f), 10.f * dpi, dpi, isSelected && !disabled);

      if (clicked && !disabled)
         SetChoiceValue(step, i);
   }
}

void PointOfViewWizardPage::RenderFloatControl(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont, StepId step)
{
   const float value = m_animInitialized ? m_animValue : GetFloatValue(step);
   const float normalized = GetFloatNormalized(step, value);
   const float minValue = GetFloatMin(step);
   const float maxValue = GetFloatMax(step);
   const bool symmetric = IsSymmetricStep(step);

   const float valueSize = std::min(clamp(baseFont * 3.0f, 38.f * dpi, 84.f * dpi), rect.w * 0.36f);
   const float tickSize = std::max(10.f * dpi, baseFont * 0.64f);
   const float hintSize = std::max(11.f * dpi, baseFont * 0.74f);
   const float glyphR = clamp(std::min(rect.w * 0.080f, rect.z * 0.055f), 14.f * dpi, 24.f * dpi);
   const float gaugeSide = glyphR * 2.f + 16.f * dpi;
   const float gaugeW = std::max(80.f * dpi, rect.z - 2.f * gaugeSide);
   const float gaugeH = 12.f * dpi;
   const float blockH = valueSize * 1.35f + 18.f * dpi + gaugeH + 10.f * dpi + tickSize * 1.5f + 16.f * dpi + hintSize * 1.5f;
   const float valueY = rect.y + std::max(8.f * dpi, (rect.w - blockH) * 0.42f);
   const string valueText = FormatFloatValue(step, value);
   const float valueW = TextW(font, valueSize, valueText);
   dl->AddText(font, valueSize, ImVec2(rect.x + (rect.z - valueW) * 0.5f, valueY), kColText, valueText.c_str());

   // Gauge with flipper button glyphs on each side
   const float gaugeX = rect.x + (rect.z - gaugeW) * 0.5f;
   const float gaugeY = valueY + valueSize * 1.35f + 18.f * dpi;
   const float midY = gaugeY + gaugeH * 0.5f;

   const float leftGlyphX = rect.x + glyphR + 2.f * dpi;
   const float rightGlyphX = rect.x + rect.z - glyphR - 2.f * dpi;
   DrawFlipperGlyph(dl, ImVec2(leftGlyphX, midY), glyphR, -1, dpi, m_adjusting && m_adjustDirection < 0);
   DrawFlipperGlyph(dl, ImVec2(rightGlyphX, midY), glyphR, +1, dpi, m_adjusting && m_adjustDirection > 0);

   const ImVec2 trackMin(gaugeX, gaugeY);
   const ImVec2 trackMax(gaugeX + gaugeW, gaugeY + gaugeH);
   dl->AddRectFilled(trackMin, trackMax, IM_COL32(255, 255, 255, 24), gaugeH * 0.5f);
   dl->AddRect(trackMin, trackMax, IM_COL32(255, 255, 255, 40), gaugeH * 0.5f, 0, 1.f * dpi);

   const float thumbX = gaugeX + normalized * gaugeW;
   const float zeroNorm = symmetric ? clamp((0.f - minValue) / (maxValue - minValue), 0.f, 1.f) : 0.f;
   const float fillStart = gaugeX + zeroNorm * gaugeW;
   if (fabsf(thumbX - fillStart) > 0.5f)
      dl->AddRectFilled(ImVec2(std::min(fillStart, thumbX), gaugeY + 2.f * dpi), ImVec2(std::max(fillStart, thumbX), gaugeY + gaugeH - 2.f * dpi), IM_COL32(112, 182, 255, 205),
         (gaugeH - 4.f * dpi) * 0.5f);
   // Ticks
   for (int i = 0; i <= 8; ++i)
   {
      const float tx = gaugeX + gaugeW * i / 8.f;
      const bool major = i % 4 == 0;
      dl->AddLine(ImVec2(tx, gaugeY - (major ? 5.f : 3.f) * dpi), ImVec2(tx, gaugeY + gaugeH + (major ? 5.f : 3.f) * dpi), major ? IM_COL32(255, 255, 255, 70) : IM_COL32(255, 255, 255, 34),
         1.f * dpi);
   }
   if (symmetric && zeroNorm > 0.02f && zeroNorm < 0.98f)
      dl->AddLine(ImVec2(fillStart, gaugeY - 7.f * dpi), ImVec2(fillStart, gaugeY + gaugeH + 7.f * dpi), IM_COL32(255, 255, 255, 130), 1.5f * dpi);
   // Thumb glow + knob
   dl->AddCircleFilled(ImVec2(thumbX, midY), 15.f * dpi, IM_COL32(112, 182, 255, 70), 24);
   dl->AddCircleFilled(ImVec2(thumbX, midY), 9.f * dpi, IM_COL32(235, 244, 255, 255), 24);
   dl->AddCircle(ImVec2(thumbX, midY), 9.f * dpi, kColAccent, 24, 2.2f * dpi);

   // Endpoint labels
   const string minText = FormatFloatValue(step, minValue);
   const string maxText = FormatFloatValue(step, maxValue);
   dl->AddText(font, tickSize, ImVec2(gaugeX, gaugeY + gaugeH + 10.f * dpi), kColFaint, minText.c_str());
   dl->AddText(font, tickSize, ImVec2(gaugeX + gaugeW - TextW(font, tickSize, maxText), gaugeY + gaugeH + 10.f * dpi), kColFaint, maxText.c_str());
   if (symmetric)
      dl->AddText(font, tickSize, ImVec2(fillStart - TextW(font, tickSize, "0"s) * 0.5f, gaugeY + gaugeH + 10.f * dpi), kColFaint, "0");

   const float hintY = gaugeY + gaugeH + 10.f * dpi + tickSize * 1.5f + 10.f * dpi;
   if (hintY + hintSize < rect.y + rect.w)
   {
      const string hint = "Left flipper decreases  •  Right flipper increases  •  Hold to adjust faster"s;
      dl->AddText(font, hintSize, ImVec2(rect.x + (rect.z - TextW(font, hintSize, hint)) * 0.5f, hintY), kColFaint, hint.c_str());
   }

   // Mouse interaction: drag the gauge
   ImGui::SetCursorScreenPos(ImVec2(gaugeX - 6.f * dpi, gaugeY - 12.f * dpi));
   const bool gaugeClicked = ImGui::InvisibleButton(std::format("##povwiz_gauge_{}", static_cast<int>(step)).c_str(), ImVec2(gaugeW + 12.f * dpi, gaugeH + 24.f * dpi));
   if (gaugeClicked || ImGui::IsItemActive())
   {
      if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
      {
         const float mouseX = ImGui::GetIO().MousePos.x;
         const float t = clamp((mouseX - gaugeX) / gaugeW, 0.f, 1.f);
         const float raw = FromNormalized(step, t);
         const float grid = GetFloatStep(step);
         const float snapped = clamp(minValue + roundf((raw - minValue) / grid) * grid, minValue, maxValue);
         if (fabsf(snapped - GetFloatValue(step)) > 0.0001f)
            SetFloatValue(step, snapped);
         m_adjusting = false;
         m_adjustDirection = 0;
      }
   }
}

void PointOfViewWizardPage::RenderRotationControl(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont)
{
   const float rotation = ViewSetup::NormalizeViewportRotation(m_pendingRotation);
   const float valueSize = std::min(clamp(baseFont * 3.0f, 38.f * dpi, 84.f * dpi), rect.w * 0.36f);
   const float glyphR = clamp(std::min(rect.w * 0.080f, rect.z * 0.055f), 14.f * dpi, 24.f * dpi);
   const float dialR = clamp(std::min(rect.w * 0.20f, rect.z * 0.16f), 42.f * dpi, 78.f * dpi);
   const float hintSize = std::max(11.f * dpi, baseFont * 0.74f);
   const float blockH = valueSize * 1.35f + dialR * 2.f + 14.f * dpi + hintSize * 1.6f;
   const float valueY = rect.y + std::max(6.f * dpi, (rect.w - blockH) * 0.40f);
   const string valueText = std::format("{:.0f}°", rotation);
   dl->AddText(font, valueSize, ImVec2(rect.x + (rect.z - TextW(font, valueSize, valueText)) * 0.5f, valueY), kColText, valueText.c_str());

   const ImVec2 dialCenter(rect.x + rect.z * 0.5f, valueY + valueSize * 1.35f + dialR + 8.f * dpi);

   dl->AddCircleFilled(dialCenter, dialR, IM_COL32(255, 255, 255, 12), 48);
   dl->AddCircle(dialCenter, dialR, IM_COL32(255, 255, 255, 45), 48, 1.4f * dpi);
   for (int i = 0; i < 4; ++i)
   {
      const float a = i * IM_PI * 0.5f - IM_PI * 0.5f;
      const ImVec2 p0(dialCenter.x + cosf(a) * (dialR - 7.f * dpi), dialCenter.y + sinf(a) * (dialR - 7.f * dpi));
      const ImVec2 p1(dialCenter.x + cosf(a) * (dialR - 1.f * dpi), dialCenter.y + sinf(a) * (dialR - 1.f * dpi));
      dl->AddLine(p0, p1, i == 0 ? kColAccent : IM_COL32(255, 255, 255, 90), (i == 0 ? 2.5f : 1.5f) * dpi);
   }
   // Table rectangle indicator rotated by the viewport rotation
   const float angle = ANGTORAD(rotation);
   const float halfW = dialR * 0.26f;
   const float halfH = dialR * 0.46f;
   const float c = cosf(angle), s = sinf(angle);
   const ImVec2 corners[4] = { ImVec2(-halfW, -halfH), ImVec2(halfW, -halfH), ImVec2(halfW, halfH), ImVec2(-halfW, halfH) };
   ImVec2 rotated[4];
   for (int i = 0; i < 4; ++i)
      rotated[i] = ImVec2(dialCenter.x + corners[i].x * c - corners[i].y * s, dialCenter.y + corners[i].x * s + corners[i].y * c);
   dl->AddConvexPolyFilled(rotated, 4, IM_COL32(45, 92, 142, 235));
   dl->AddPolyline(rotated, 4, kColAccentBright, 2.f * dpi, ImDrawFlags_Closed);

   DrawFlipperGlyph(dl, ImVec2(rect.x + glyphR + 2.f * dpi, dialCenter.y), glyphR, -1, dpi, m_adjusting && m_adjustDirection < 0);
   DrawFlipperGlyph(dl, ImVec2(rect.x + rect.z - glyphR - 2.f * dpi, dialCenter.y), glyphR, +1, dpi, m_adjusting && m_adjustDirection > 0);

   const string hint = "Quarter turns: 0°, 90°, 180°, 270°"s;
   const float hintY = std::min(dialCenter.y + dialR + 14.f * dpi, rect.y + rect.w - hintSize * 1.5f);
   dl->AddText(font, hintSize, ImVec2(rect.x + (rect.z - TextW(font, hintSize, hint)) * 0.5f, hintY), kColFaint, hint.c_str());

   // Clickable left/right halves of the dial for mouse users
   ImGui::SetCursorScreenPos(ImVec2(dialCenter.x - dialR, dialCenter.y - dialR));
   ImGui::InvisibleButton("##povwiz_rot_left", ImVec2(dialR, dialR * 2.f));
   if (ImGui::IsItemClicked())
      AdjustItem(-1.f, true);
   ImGui::SetCursorScreenPos(ImVec2(dialCenter.x, dialCenter.y - dialR));
   ImGui::InvisibleButton("##povwiz_rot_right", ImVec2(dialR, dialR * 2.f));
   if (ImGui::IsItemClicked())
      AdjustItem(1.f, true);
}

void PointOfViewWizardPage::RenderFinishChoices(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont)
{
   constexpr int count = static_cast<int>(FinishChoice::Count);
   constexpr int cols = 2;
   const int rows = (count + cols - 1) / cols;
   const float gap = 8.f * dpi;
   const float cardW = (rect.z - gap * (cols - 1)) / cols;
   const float cardH = (rect.w - gap * (rows - 1)) / rows;
   const float labelSize = std::max(11.f * dpi, baseFont * 0.90f);
   const float descSize = std::max(9.5f * dpi, baseFont * 0.68f);
   const float iconSize = std::max(16.f * dpi, baseFont * 1.10f);
   const int selected = static_cast<int>(m_finishChoice);

   for (int i = 0; i < count; ++i)
   {
      const FinishChoice choice = static_cast<FinishChoice>(i);
      const int col = i % cols;
      const int row = i / cols;
      const bool fullRow = i == count - 1 && (count % cols) == 1;
      const float x = rect.x + (fullRow ? 0.f : col * (cardW + gap));
      const float w = fullRow ? rect.z : cardW;
      const ImVec2 cardMin(x, rect.y + row * (cardH + gap));
      const ImVec2 cardMax(x + w, cardMin.y + cardH);
      ImGui::SetCursorScreenPos(cardMin);
      const bool clicked = ImGui::InvisibleButton(std::format("##povwiz_finish_{}", i).c_str(), ImVec2(w, cardH));
      const bool hovered = ImGui::IsItemHovered();
      const bool isSelected = i == selected;
      const ImU32 accent = choice == FinishChoice::Save ? kColGreen : choice == FinishChoice::Discard ? kColRed : kColAccent;
      const ImU32 bg = isSelected ? (choice == FinishChoice::Save           ? IM_COL32(26, 84, 56, 190)
                                          : choice == FinishChoice::Discard ? IM_COL32(88, 36, 44, 190)
                                                                            : kColCardSelected)
         : hovered                ? kColCardHover
                                  : kColCard;
      const ImU32 border = isSelected ? accent : hovered ? IM_COL32(255, 255, 255, 80) : kColCardBorder;
      DrawRoundedCard(dl, cardMin, cardMax, 10.f * dpi, bg, border, isSelected ? 2.1f : 1.f, dpi);
      if (isSelected)
         dl->AddRectFilled(ImVec2(cardMin.x, cardMin.y + 7.f * dpi), ImVec2(cardMin.x + 4.f * dpi, cardMax.y - 7.f * dpi), accent, 2.f * dpi);

      const float padX = 10.f * dpi;
      const float padY = 8.f * dpi;
      dl->AddText(font, iconSize, ImVec2(cardMin.x + padX, cardMin.y + padY), isSelected ? accent : kColDim, GetFinishChoiceIcon(choice));
      const float textX = cardMin.x + padX + iconSize + 8.f * dpi;
      const float labelMaxW = cardMax.x - textX - padX;
      const string label = Ellipsize(font, labelSize, GetFinishChoiceLabel(choice), labelMaxW);
      dl->AddText(font, labelSize, ImVec2(textX, cardMin.y + padY + (iconSize * 1.15f - labelSize * 1.2f) * 0.5f), isSelected ? kColText : kColDim, label.c_str());
      const float descY = cardMin.y + padY + iconSize * 1.25f + 4.f * dpi;
      const float descMaxW = w - 2.f * padX;
      const float descAvailH = cardMax.y - descY - padY * 0.7f;
      const string desc = GetFinishChoiceDescription(choice);
      if (descAvailH > descSize && TextSizeWrapped(font, descSize, desc, descMaxW).y > 0.f)
      {
         // Clip the description to the card body so long translations never overflow the tile
         dl->PushClipRect(ImVec2(cardMin.x + padX, descY), ImVec2(cardMax.x - padX, cardMax.y - padY * 0.7f), true);
         DrawWrappedText(dl, font, descSize, ImVec2(cardMin.x + padX, descY), isSelected ? IM_COL32(215, 225, 240, 230) : kColFaint, desc, descMaxW);
         dl->PopClipRect();
      }
      if (clicked)
      {
         m_finishChoice = choice;
         ExecuteFinishChoice(choice);
      }
   }
}

void PointOfViewWizardPage::RenderResetChoices(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont)
{
   const int count = static_cast<int>(ResetChoice::Count);
   const int selected = static_cast<int>(m_resetChoice);
   const float gap = 9.f * dpi;
   const float cardH = (rect.w - gap * (count - 1)) / count;
   const float labelSize = std::max(14.f * dpi, baseFont * 1.14f);
   const float descSize = std::max(11.f * dpi, baseFont * 0.78f);
   const float iconSize = std::max(22.f * dpi, baseFont * 1.55f);

   for (int i = 0; i < count; ++i)
   {
      const ResetChoice choice = static_cast<ResetChoice>(i);
      const ImVec2 cardMin(rect.x, rect.y + i * (cardH + gap));
      const ImVec2 cardMax(rect.x + rect.z, cardMin.y + cardH);
      ImGui::SetCursorScreenPos(cardMin);
      const bool clicked = ImGui::InvisibleButton(std::format("##povwiz_reset_{}", i).c_str(), ImVec2(rect.z, cardH));
      const bool hovered = ImGui::IsItemHovered();
      const bool isSelected = i == selected;
      const ImU32 bg = isSelected ? kColCardSelected : hovered ? kColCardHover : kColCard;
      const ImU32 border = isSelected ? kColAccent : hovered ? IM_COL32(255, 255, 255, 80) : kColCardBorder;
      DrawRoundedCard(dl, cardMin, cardMax, 11.f * dpi, bg, border, isSelected ? 2.2f : 1.f, dpi);
      if (isSelected)
         dl->AddRectFilled(ImVec2(cardMin.x, cardMin.y + 8.f * dpi), ImVec2(cardMin.x + 4.f * dpi, cardMax.y - 8.f * dpi), kColAccent, 2.f * dpi);

      const float padX = 16.f * dpi;
      dl->AddText(font, iconSize, ImVec2(cardMin.x + padX, cardMin.y + (cardH - iconSize * 1.2f) * 0.5f), isSelected ? kColAccentBright : kColDim, GetResetChoiceIcon(choice));
      const float textX = cardMin.x + padX + iconSize + 12.f * dpi;
      const float textMaxW = cardMax.x - textX - 42.f * dpi;
      const string desc = GetResetChoiceDescription(choice);
      const bool showDesc = cardH > 44.f * dpi;
      const float descH = showDesc ? TextSizeWrapped(font, descSize, desc, textMaxW).y : 0.f;
      const float textBlockH = labelSize * 1.28f + (showDesc ? descH + 3.f * dpi : 0.f);
      const float labelY = cardMin.y + (cardH - textBlockH) * 0.5f;
      dl->AddText(font, labelSize, ImVec2(textX, labelY), isSelected ? kColText : kColDim, GetResetChoiceLabel(choice).c_str());
      if (showDesc)
         DrawWrappedText(dl, font, descSize, ImVec2(textX, labelY + labelSize * 1.28f + 2.f * dpi), isSelected ? IM_COL32(215, 225, 240, 230) : kColFaint, desc, textMaxW);
      DrawCircleCheck(dl, ImVec2(cardMax.x - 22.f * dpi, cardMin.y + cardH * 0.5f), 10.f * dpi, dpi, isSelected);

      if (clicked)
      {
         m_resetChoice = choice;
         ExecuteResetChoice(choice);
      }
   }
}

void PointOfViewWizardPage::RenderHints(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont)
{
   const StepId step = CurrentStep();
   DrawRoundedCard(dl, ImVec2(rect.x, rect.y), ImVec2(rect.x + rect.z, rect.y + rect.w), 12.f * dpi, IM_COL32(6, 8, 13, 138), IM_COL32(255, 255, 255, 32), 1.f, dpi);

   string adjustVerb = "Change";
   string selectVerb = "Next";
   string holdVerb = "Back";
   if (m_resetMenu)
   {
      adjustVerb = "Choose";
      selectVerb = "Confirm";
      holdVerb = "Back";
   }
   else
   {
      if (IsChoiceStep(step) || step == StepId::Finish)
         adjustVerb = "Choose";
      else if (step == StepId::Rotation)
         adjustVerb = "Rotate";
      else
         adjustVerb = "Adjust";

      if (step == StepId::WindowRecommend)
         selectVerb = "Confirm"s;
      else if (step == StepId::Finish)
      {
         switch (m_finishChoice)
         {
         case FinishChoice::Save: selectVerb = "Save & finish"s; break;
         case FinishChoice::Reset: selectVerb = "Open reset"s; break;
         case FinishChoice::AdvancedControls: selectVerb = m_advancedMode ? "Hide advanced"s : "Show advanced"s; break;
         case FinishChoice::Advanced: selectVerb = "Open full page"s; break;
         case FinishChoice::Discard: selectVerb = "Discard & exit"s; break;
         default: break;
         }
      }
      holdVerb = m_step == 0 ? "Cancel"s : "Back"s;
   }

   // Physical arcade-button chips: [◀][▶] FLIPPERS / [◉] START / [◉] HOLD START / CTRL,
   // each followed by the action it performs on this step.
   const float chipH = clamp(rect.w * 0.60f, 28.f * dpi, 46.f * dpi);
   const float chipPadX = clamp(chipH * 0.30f, 7.f * dpi, 13.f * dpi);
   const float glyphR = chipH * 0.31f;
   const float glyphGap = 3.f * dpi;
   const float keySize = clamp(baseFont * 0.62f, 9.f * dpi, 14.f * dpi);
   const float actionSize = clamp(baseFont * 0.80f, 11.f * dpi, 16.f * dpi);
   const float tracking = keySize * 0.11f;
   const float groupGap = clamp(rect.z * 0.028f, 10.f * dpi, 22.f * dpi);
   const float chipLabelGap = 7.f * dpi;

   const string key1 = "FLIPPERS"s;
   const string key2 = "START"s;
   const string key3 = "HOLD START"s;
   const string key4 = "CTRL"s;
   const float key1TextW = TrackedTextWidth(font, keySize, key1, tracking);
   const float key2TextW = TrackedTextWidth(font, keySize, key2, tracking);
   const float key3TextW = TrackedTextWidth(font, keySize, key3, tracking);
   const float key4TextW = TrackedTextWidth(font, keySize, key4, tracking);
   const float key1W = chipPadX * 2.f + 4.f * glyphR + glyphGap + 8.f * dpi + key1TextW;
   const float key2W = chipPadX * 2.f + 2.f * glyphR + 7.f * dpi + key2TextW;
   const float key3W = chipPadX * 2.f + 2.f * glyphR + 7.f * dpi + key3TextW;
   const float key4W = chipPadX * 2.f + 2.f * 5.f * dpi + 2.f * 4.f * dpi + key4TextW;
   const float label1W = TextW(font, actionSize, adjustVerb);
   const float label2W = TextW(font, actionSize, selectVerb);
   const float label3W = TextW(font, actionSize, holdVerb);
   const string ctrlVerb = "Prev / Next"s;
   const float label4W = TextW(font, actionSize, ctrlVerb);
   const float group1W = key1W + chipLabelGap + label1W;
   const float group2W = key2W + chipLabelGap + label2W;
   const float group3W = key3W + chipLabelGap + label3W;
   const float group4W = key4W + chipLabelGap + label4W;
   const float rawTotalW = group1W + group2W + group3W + group4W + 3.f * groupGap;
   const float availableW = rect.z - 16.f * dpi;
   const float scale = rawTotalW > availableW ? clamp(availableW / rawTotalW, 0.45f, 1.f) : 1.f;
   const float drawChipH = chipH * scale;
   const float drawChipPadX = chipPadX * scale;
   const float drawGlyphR = glyphR * scale;
   const float drawKeySize = keySize * scale;
   const float drawActionSize = actionSize * scale;
   const float drawTracking = tracking * scale;
   const float drawChipLabelGap = chipLabelGap * scale;
   const float drawGroupGap = groupGap * scale;
   const float totalW = rawTotalW * scale;
   const float midY = rect.y + rect.w * 0.5f;
   const float chipY = midY - drawChipH * 0.5f;
   float x = rect.x + (rect.z - totalW) * 0.5f;

   const auto drawChip = [&](const ImVec2& chipMin, float width, bool hovered)
   {
      DrawRoundedCard(dl, chipMin, chipMin + ImVec2(width, drawChipH), drawChipH * 0.5f, hovered ? IM_COL32(255, 255, 255, 48) : IM_COL32(255, 255, 255, 24),
         hovered ? IM_COL32(255, 255, 255, 110) : IM_COL32(255, 255, 255, 68), 1.1f, dpi);
   };

   // Group 1: both flipper buttons
   {
      const ImVec2 chipMin(x, chipY);
      drawChip(chipMin, key1W * scale, false);
      const ImVec2 c1(x + drawChipPadX + drawGlyphR, midY);
      const ImVec2 c2(c1.x + 2.f * drawGlyphR + glyphGap * scale, midY);
      DrawFlipperGlyph(dl, c1, drawGlyphR, -1, dpi, m_adjusting && m_adjustDirection < 0);
      DrawFlipperGlyph(dl, c2, drawGlyphR, +1, dpi, m_adjusting && m_adjustDirection > 0);
      const float keyX = c2.x + drawGlyphR + 8.f * dpi * scale;
      DrawTrackedText(dl, font, drawKeySize, ImVec2(keyX, midY - drawKeySize * 0.68f), kColText, key1, drawTracking);
      const float labelX = x + key1W * scale + drawChipLabelGap;
      dl->AddText(font, drawActionSize, ImVec2(labelX, midY - drawActionSize * 0.65f), kColDim, adjustVerb.c_str());
      x += group1W * scale + drawGroupGap;
   }

   // Group 2: Select / Start (clickable with a mouse: confirm / next)
   {
      const float group2X = x;
      ImGui::SetCursorScreenPos(ImVec2(group2X - 2.f * dpi, rect.y + 4.f * dpi));
      const bool clicked = ImGui::InvisibleButton("##povwiz_select_hint", ImVec2(group2W * scale + 4.f * dpi, rect.w - 8.f * dpi));
      const bool hovered = ImGui::IsItemHovered();
      const ImVec2 chipMin(group2X, chipY);
      drawChip(chipMin, key2W * scale, hovered || m_selectHeld);
      const ImVec2 c(group2X + drawChipPadX + drawGlyphR, midY);
      DrawSelectGlyph(dl, c, drawGlyphR, dpi, GetSelectHoldProgress(), m_selectHeld || hovered);
      const float keyX = c.x + drawGlyphR + 7.f * dpi * scale;
      DrawTrackedText(dl, font, drawKeySize, ImVec2(keyX, midY - drawKeySize * 0.68f), kColText, key2, drawTracking);
      const float labelX = group2X + key2W * scale + drawChipLabelGap;
      dl->AddText(font, drawActionSize, ImVec2(labelX, midY - drawActionSize * 0.65f), hovered ? kColAccentBright : kColText, selectVerb.c_str());
      if (clicked)
         Confirm();
      x += group2W * scale + drawGroupGap;
   }

   // Group 3: hold Select (clickable with a mouse: back / cancel)
   {
      const float group3X = x;
      ImGui::SetCursorScreenPos(ImVec2(group3X - 2.f * dpi, rect.y + 4.f * dpi));
      const bool clicked = ImGui::InvisibleButton("##povwiz_back_hint", ImVec2(group3W * scale + 4.f * dpi, rect.w - 8.f * dpi));
      const bool hovered = ImGui::IsItemHovered();
      const ImVec2 chipMin(group3X, chipY);
      drawChip(chipMin, key3W * scale, hovered);
      const ImVec2 c(group3X + drawChipPadX + drawGlyphR, midY);
      DrawSelectGlyph(dl, c, drawGlyphR, dpi, GetSelectHoldProgress(), hovered || m_selectHeld);
      // Small clock badge to distinguish the hold gesture from the short press
      dl->AddCircleFilled(ImVec2(c.x + drawGlyphR * 0.85f, c.y - drawGlyphR * 0.85f), drawGlyphR * 0.42f, IM_COL32(14, 17, 25, 255), 16);
      dl->AddCircle(ImVec2(c.x + drawGlyphR * 0.85f, c.y - drawGlyphR * 0.85f), drawGlyphR * 0.42f, kColDim, 16, 1.1f * dpi);
      dl->AddLine(ImVec2(c.x + drawGlyphR * 0.85f, c.y - drawGlyphR * 0.85f), ImVec2(c.x + drawGlyphR * 0.85f, c.y - drawGlyphR * 0.85f - drawGlyphR * 0.22f), kColDim, 1.3f * dpi);
      dl->AddLine(ImVec2(c.x + drawGlyphR * 0.85f, c.y - drawGlyphR * 0.85f), ImVec2(c.x + drawGlyphR * 0.85f + drawGlyphR * 0.16f, c.y - drawGlyphR * 0.85f + drawGlyphR * 0.10f), kColDim,
         1.3f * dpi);
      const float keyX = c.x + drawGlyphR + 7.f * dpi * scale;
      DrawTrackedText(dl, font, drawKeySize, ImVec2(keyX, midY - drawKeySize * 0.68f), kColText, key3, drawTracking);
      const float labelX = group3X + key3W * scale + drawChipLabelGap;
      dl->AddText(font, drawActionSize, ImVec2(labelX, midY - drawActionSize * 0.65f), hovered ? kColAccentBright : kColDim, holdVerb.c_str());
      if (clicked)
         BackStep();
      x += group3W * scale + drawGroupGap;
   }

   // Group 4: Ctrl keys as previous / next step (Left Ctrl = previous, Right Ctrl = next)
   {
      const ImVec2 chipMin(x, chipY);
      drawChip(chipMin, key4W * scale, false);
      const float arrow = 4.f * dpi * scale;
      const float arrowX = x + drawChipPadX + arrow;
      dl->AddTriangleFilled(ImVec2(arrowX - arrow, midY), ImVec2(arrowX, midY - arrow * 0.8f), ImVec2(arrowX, midY + arrow * 0.8f), kColDim);
      const float textX = x + drawChipPadX + 2.f * arrow + 4.f * dpi * scale;
      DrawTrackedText(dl, font, drawKeySize, ImVec2(textX, midY - drawKeySize * 0.68f), kColText, key4, drawTracking);
      const float rightArrowX = textX + key4TextW * scale + 4.f * dpi * scale + arrow;
      dl->AddTriangleFilled(ImVec2(rightArrowX + arrow, midY), ImVec2(rightArrowX, midY - arrow * 0.8f), ImVec2(rightArrowX, midY + arrow * 0.8f), kColDim);
      const float labelX = x + key4W * scale + drawChipLabelGap;
      dl->AddText(font, drawActionSize, ImVec2(labelX, midY - drawActionSize * 0.65f), kColDim, ctrlVerb.c_str());
   }
}

}
