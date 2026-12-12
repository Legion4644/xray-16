#include "StdAfx.h"
#include "UIDialogWnd.h"

CUIDialogWnd::CUIDialogWnd(pcstr window_name) : CUIWindow(window_name)
{
    m_pParentHolder = NULL;
    m_bWorkInPause = false;
    m_bShowMe = false;
}

CUIDialogWnd::~CUIDialogWnd() {}
void CUIDialogWnd::Show(bool status)
{
    inherited::Show(status);

    if (status)
        ResetAll();
}

bool CUIDialogWnd::OnKeyboardAction(int dik, EUIMessages keyboard_action)
{
    if (!IR_process())
        return false;
    if (inherited::OnKeyboardAction(dik, keyboard_action))
        return true;
    return false;
}

bool CUIDialogWnd::OnControllerAction(int axis, const ControllerAxisState& state, EUIMessages controller_action)
{
    if (!IR_process())
        return false;
    if (inherited::OnControllerAction(axis, state, controller_action))
        return true;
    return false;
}

bool CUIDialogWnd::IR_process()
{
    if (!IsEnabled())
        return false;

    if (GetHolder() && GetHolder()->IgnorePause())
        return true;

    if (Device.Paused() && !WorkInPause())
        return false;

    return true;
}

void CUIDialogWnd::FillDebugInfo()
{
#ifndef MASTER_GOLD
    CUIWindow::FillDebugInfo();

    if (ImGui::CollapsingHeader(CUIDialogWnd::GetDebugType()))
    {
        ImGui::LabelText("Current holder", "%s", m_pParentHolder ? m_pParentHolder->GetDebugType() : "none");
        ImGui::LabelText("Work in pause", m_bWorkInPause ? "true" : "false");
    }
#endif
}

CDialogHolder* CurrentDialogHolder();

void CUIDialogWnd::ShowOrHideDialog(bool bDoHideIndicators)
{
    if (IsShown())
        GetHolder()->StopDialog(this);
    else
        CurrentDialogHolder()->StartDialog(this, bDoHideIndicators);
}

void CUIDialogWnd::ShowDialog(bool bDoHideIndicators)
{
    if (!IsShown())
    {
        CDialogHolder* holder = CurrentDialogHolder();
        size_t dialogs_before = holder ? holder->m_dialogsToRender.size() : 0;
        size_t pp_wnds = 0;
        if (MainMenu())
            pp_wnds = MainMenu()->m_pp_draw_wnds.size();
        Msg("[SWITCH] frame=%u dialog=%s dialogs_before=%zu dialogs_after=%zu pp_wnds=%zu",
            Device.dwFrame, WindowName() ? WindowName() : "NULL",
            dialogs_before, dialogs_before + 1, pp_wnds);
        CurrentDialogHolder()->StartDialog(this, bDoHideIndicators);
    }
}

void CUIDialogWnd::HideDialog()
{
    if (GetHolder() && IsShown())
        GetHolder()->StopDialog(this);
}
