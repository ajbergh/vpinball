// license:GPLv3+

#pragma once

#include "InGameUIPage.h"
#include "renderer/ViewSetup.h"

#include <utility>

namespace VPX::InGameUI
{

// Cabinet-first, button-driven point of view setup.
//
// The page exposes a short, task-oriented flow using the standard Point of View
// terminology (Auto-fit, Horizontal/Vertical Offset, Table X/Y/Z Scale,
// Viewport Rotation) and then saves for this table. It is designed for cabinets
// where the player only has the two flipper buttons and a Start/Select button:
//   - flippers: adjust the current step (or cycle options)
//   - Select: next step / confirm (page-scoped override of the default Save action)
//   - hold Select: go back one step, or cancel from the first step
//   - UI Prev/Next (Left/Right Ctrl by default, i.e. the Magna buttons): step back/forward
// The page-scoped Select hook keeps the normal Save behavior on every other page.
class PointOfViewWizardPage final : public InGameUIPage
{
public:
   PointOfViewWizardPage();

   void Open(bool isBackwardAnimation) override;
   void Close(bool isBackwardAnimation) override;
   void Update(float elapsedS) override;
   void BuildPage() override;
   void AdjustItem(float direction, bool isInitialPress) override;
   void ReleaseAdjustedItem() override;
   void Save() override;
   bool OnUISelectAction() override;
   void SelectPrevItem() override;
   void SelectNextItem() override;
   bool UsesStandardActionItems() const override { return false; }
   bool IsFlipperNavNeeded() const override { return true; }

   // Bespoke cabinet layout, rendered by InGameUIDesktopRenderer inside the content area.
   void RenderCabinetUI();

private:
   enum class StepId
   {
      WindowRecommend,
      ViewMode,
      Units,
      ScreenSize,
      Fit,
      FitPos,
      Horizontal,
      Vertical,
      ScaleX,
      ScaleY,
      ScaleZ,
      Rotation,
      LookAt,
      FOV,
      Layback,
      CameraX,
      CameraY,
      CameraZ,
      WindowTop,
      WindowBottom,
      PlayerX,
      PlayerY,
      PlayerZ,
      LockScale,
      Finish
   };

   enum class FinishChoice
   {
      Save,
      Reset,
      AdvancedControls,
      Advanced,
      Discard,
      Count
   };

   enum class ResetChoice
   {
      Previous,
      Defaults,
      Back,
      Count
   };

   ViewSetup& GetViewSetup() const;
   Settings& GetTableSettings() const;
   void OnViewChanged();
   bool IsStandalonePovEdit() const;
   ViewSetup BuildDefaultViewSetup() const;
   bool ShouldRecommendWindow() const;
   void SwitchToWindow();
   void RebuildSteps();
   void RebuildStepsKeepingStep(StepId step);
   StepId CurrentStep() const;
   void GoToStep(int step);
   void NextStep();
   void BackStep();
   void Confirm();
   void ExecuteFinishChoice(FinishChoice choice);
   void ExecuteResetChoice(ResetChoice choice);
   void RestorePreviousView();
   void RestoreDefaultView();
   void SaveAndClose();
   void DiscardAndClose();
   void CloseAfterFinish();

   bool IsImperial() const;
   string UnitName() const;
   bool IsChoiceStep(StepId step) const;
   int GetChoiceCount(StepId step) const;
   int GetChoiceValue(StepId step) const;
   void SetChoiceValue(StepId step, int value);
   bool IsChoiceDisabled(StepId step, int index) const;
   string GetChoiceLabel(StepId step, int index) const;
   string GetChoiceDescription(StepId step, int index) const;
   const char* GetChoiceIcon(StepId step, int index) const;

   // Screen/cabinet-global helpers
   void RefreshFitEditable();
   void SyncWindowViewFromGlobals();
   void UpdateWindowAfterGlobalChange();
   void CommitGlobalChanges();
   void RestoreInitialGlobals();
   float GetScreenWidthCm() const;
   float GetScreenHeightCm() const;
   float GetScreenDiagonalDisplay() const;

   string GetStepTitle(StepId step) const;
   string GetStepDescription(StepId step) const;
   const char* GetStepIcon(StepId step) const;

   bool IsFloatStep(StepId step) const;
   bool IsFineTuneStep(StepId step) const;
   bool IsSymmetricStep(StepId step) const;
   float GetFloatValue(StepId step) const;
   void SetFloatValue(StepId step, float value);
   float GetFloatMin(StepId step) const;
   float GetFloatMax(StepId step) const;
   float GetFloatStep(StepId step) const;
   float GetFloatScrollStep(StepId step) const;
   float GetFloatNormalized(StepId step, float value) const;
   float FromNormalized(StepId step, float normalized) const;
   string FormatFloatValue(StepId step, float value) const;
   float GetZoomDisplayScale() const;
   vector<std::pair<string, string>> GetSummaryRows() const;

   string GetFinishChoiceLabel(FinishChoice choice) const;
   string GetFinishChoiceDescription(FinishChoice choice) const;
   const char* GetFinishChoiceIcon(FinishChoice choice) const;

   string GetResetChoiceLabel(ResetChoice choice) const;
   string GetResetChoiceDescription(ResetChoice choice) const;
   const char* GetResetChoiceIcon(ResetChoice choice) const;

   float GetSelectHoldProgress() const;

   // Cabinet UI drawing helpers
   void RenderHeader(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont);
   void RenderDeck(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont);
   void RenderHints(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont);
   void RenderChoices(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont, StepId step);
   void RenderFloatControl(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont, StepId step);
   void RenderRotationControl(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont);
   void RenderFinishChoices(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont);
   void RenderResetChoices(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont);
   void RenderPreview(ImDrawList* dl, ImFont* font, const ImVec4& rect, float dpi, float baseFont);

   bool m_opened = false;
   bool m_staticPrepassDisabled = false;
   ViewSetupID m_viewSetupId = ViewSetupID::Cabinet;
   ViewSetup m_initialViewSetup;
   ViewSetup m_defaultViewSetup;
   int m_initialAutoFitMode = 0;
   float m_initialAutoFitPos = 0.05f;
   int m_defaultAutoFitMode = 0;
   float m_defaultAutoFitPos = 0.05f;
   int m_autoFitMode = 0;
   float m_autoFitPos = 0.05f;
   float m_pendingRotation = 0.f;
   bool m_dirty = false;
   bool m_fitEditable = true;
   bool m_advancedMode = false;
   bool m_lockScale = true;
   bool m_windowRecommendHandled = false;
   int m_windowRecommendChoice = 0;

   // Global cabinet settings edited by the wizard advanced/screen steps. These are
   // staged in the active settings (so previews update live) and restored on discard,
   // including any per-table override that existed before the wizard was opened.
   struct GlobalFloatSnapshot
   {
      bool tableDefined = false;
      float appValue = 0.f;
      float tableValue = 0.f;
   };
   GlobalFloatSnapshot m_initialScreenWidth;
   GlobalFloatSnapshot m_initialScreenHeight;
   GlobalFloatSnapshot m_initialPlayerX;
   GlobalFloatSnapshot m_initialPlayerY;
   GlobalFloatSnapshot m_initialPlayerZ;
   bool m_globalDirty = false;

   // Detected playfield display, cached when the page opens.
   int m_displayPixelW = 0;
   int m_displayPixelH = 0;
   float m_displayAspect = 16.f / 9.f;
   bool m_displayValid = false;

   vector<StepId> m_steps;
   int m_step = 0;

   // Float adjustment state (mirrors the in-game page adjust grid and hold acceleration)
   bool m_adjusting = false;
   int m_adjustDirection = 0;
   StepId m_adjustStep = StepId::Finish;
   float m_adjustedValue = 0.f;
   uint64_t m_adjustStartMs = 0;
   uint64_t m_adjustLastNs = 0;

   // Smooth display value for the gauge
   StepId m_animStep = StepId::Finish;
   float m_animValue = 0.f;
   bool m_animInitialized = false;

   // Select / Start button tracking: short press = next/confirm, hold = back/cancel
   bool m_selectHeld = false;
   bool m_selectLongFired = false;
   uint64_t m_selectDownMs = 0;

   FinishChoice m_finishChoice = FinishChoice::Save;
   bool m_resetMenu = false;
   ResetChoice m_resetChoice = ResetChoice::Previous;
   unsigned int m_savedNotifId = 0;
   unsigned int m_glassNotifId = 0;
};

}
