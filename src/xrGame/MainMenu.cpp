#include "StdAfx.h"

#include <chrono>

// XR_MENU_DIAG_ONCE: gate per-frame menu diagnostics to first N frames per call site (Unity-safe).
#ifndef XR_MENU_DIAG_BUDGET
#define XR_MENU_DIAG_BUDGET 5
#endif
#ifndef XR_MENU_DIAG_ONCE
#define XR_MENU_DIAG_ONCE(...)                     \
    do {                                           \
        static int xr_menu_diag_budget_local = XR_MENU_DIAG_BUDGET; \
        if (xr_menu_diag_budget_local > 0) {       \
            --xr_menu_diag_budget_local;           \
            Msg(__VA_ARGS__);                      \
        }                                          \
    } while (0)
#endif

#ifndef XR_UI_PHASE_PROBES
#   define XR_UI_PHASE_PROBES 1
#endif
#include "MainMenu.h"
extern ENGINE_API bool g_ui_menu_active;
#include "ui/UIDialogWnd.h"
#include "ui/UIMessageBoxEx.h"
#include "xrEngine/XR_IOConsole.h"
#include "xrEngine/IGame_Level.h"
#include "xrEngine/CameraManager.h"
#include "xrEngine/xr_level_controller.h"
#include "xrUICore/XML/UITextureMaster.h"
#include "ui/UIXmlInit.h"
#include <SDL.h>
#include "xrUICore/Buttons/UIBtnHint.h"
#include "xrUICore/Cursor/UICursor.h"
#include "xrGameSpy/GameSpy_Full.h"
#include "xrGameSpy/GameSpy_HTTP.h"
#include "xrGameSpy/GameSpy_Available.h"
#include "xrGameSpy/GameSpy_Browser.h"
#include "xrGameSpy/xrGameSpy.h"
#include "CdkeyDecode/cdkeydecode.h"
#include "xrCore/os_clipboard.h"
#include "xrGame/game_type.h"

#include "DemoInfo.h"
#include "DemoInfo_Loader.h"

#include "ui/UICDkey.h"

#ifdef XR_PLATFORM_WINDOWS
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")
#endif

#include "Common/object_broker.h"

#include "account_manager.h"
#include "login_manager.h"
#include "profile_store.h"
#include "xrEngine/xr_input.h"

// fwd. decl.
extern ENGINE_API bool bShowPauseString;

//#define DEMO_BUILD

constexpr cpcstr ErrMsgBoxTemplate[] =
{
    "message_box_invalid_pass",
    "message_box_invalid_host",
    "message_box_session_full",
    "message_box_server_reject",
    "message_box_cdkey_in_use",
    "message_box_cdkey_disabled",
    "message_box_cdkey_invalid",
    "message_box_different_version",
    "message_box_gs_service_not_available",
    "message_box_sb_master_server_connect_failed",
    "msg_box_no_new_patch",
    "msg_box_connect_to_master_server",
    "msg_box_kicked_by_server",
    "msg_box_error_loading",
    "message_box_download_level"
};

extern bool b_shniaganeed_pp;

CMainMenu* MainMenu() { return (CMainMenu*)g_pGamePersistent->m_pMainMenu; };

CMainMenu::CMainMenu()
{
    ZoneScoped;

    class CResetEventCb : public CEventNotifierCallbackWithCid
    {
        CMainMenu* m_mainmenu;

    public:
        CResetEventCb(CID cid, CMainMenu* mm) : CEventNotifierCallbackWithCid(cid), m_mainmenu(mm) {}
        void ProcessEvent() override
        {
            if (m_mainmenu->IsActive())
                m_mainmenu->ReloadUI();
            else
                m_mainmenu->DestroyInternal(true);
        }
    };

    m_script_reset_event_cid = ai().template Subscribe<CResetEventCb>(CAI_Space::EVENT_SCRIPT_ENGINE_RESET, this);

    m_Flags.zero();
    m_startDialog = NULL;
    m_screenshotFrame = u32(-1);
    if (Device.b_is_Ready)
        OnDeviceCreate();
    g_btnHint = NULL;
    g_statHint = NULL;
    m_deactivated_frame = 0;

    m_downloaded_mp_map_url._set("");

    //-------------------------------------------

    m_NeedErrDialog = ErrNoError;
    m_start_time = 0;

    GetPlayerName();
    GetCDKeyFromRegistry();
    m_demo_info_loader = NULL;

    if (!GEnv.isDedicatedServer)
    {
        g_btnHint = xr_new<CUIButtonHint>();
        g_statHint = xr_new<CUIButtonHint>();
        m_pGameSpyFull = xr_new<CGameSpy_Full>();

        for (cpcstr name : ErrMsgBoxTemplate)
        {
            CUIMessageBoxEx* msgBox = m_pMB_ErrDlgs.emplace_back(xr_new<CUIMessageBoxEx>());
            if (!msgBox->InitMessageBox(name))
            {
                m_pMB_ErrDlgs.pop_back();
                xr_delete(msgBox);
            }
        }

        CUIMessageBoxEx* downloadMsg = m_pMB_ErrDlgs[DownloadMPMap];
        if (downloadMsg)
        {
            downloadMsg->AddCallbackStr("button_copy", MESSAGE_BOX_COPY_CLICKED,
                CUIWndCallback::void_function(this, &CMainMenu::OnDownloadMPMap_CopyURL));
            downloadMsg->AddCallbackStr(
                "button_yes", MESSAGE_BOX_YES_CLICKED, CUIWndCallback::void_function(this, &CMainMenu::OnDownloadMPMap));
        }

        m_account_mngr = xr_new<gamespy_gp::account_manager>(m_pGameSpyFull->GetGameSpyGP());
        m_login_mngr = xr_new<gamespy_gp::login_manager>(m_pGameSpyFull);
        m_profile_store = xr_new<gamespy_profile::profile_store>();
    }

    Device.seqFrame.Add(this, REG_PRIORITY_LOW - 1000);
}

CMainMenu::~CMainMenu()
{
    Device.seqFrame.Remove(this);

    xr_delete(g_btnHint);
    xr_delete(g_statHint);

    xr_delete(m_startDialog);

    xr_delete(m_account_mngr);
    xr_delete(m_login_mngr);
    xr_delete(m_profile_store);
    xr_delete(m_pGameSpyFull);

    xr_delete(m_demo_info_loader);
    delete_data(m_pMB_ErrDlgs);

    ai().Unsubscribe(m_script_reset_event_cid, CAI_Space::EVENT_SCRIPT_ENGINE_RESET);
}

void CMainMenu::Activate(bool bActivate)
{
    if (m_Flags.test(flActive) == bActivate)
        return;
    if (m_Flags.test(flGameSaveScreenshot))
        return;
    if ((m_screenshotFrame == Device.dwFrame) || (m_screenshotFrame == Device.dwFrame - 1) ||
        (m_screenshotFrame == Device.dwFrame + 1))
        return;

    bool b_is_single = IsGameTypeSingle();

    if (GEnv.isDedicatedServer && bActivate)
        return;

    if (bActivate)
    {
        b_shniaganeed_pp = true;
        Device.Pause(TRUE, FALSE, TRUE, "mm_activate1");
        m_Flags.set(flActive | flNeedChangeCapture, TRUE);
        g_ui_menu_active = true;

        m_Flags.set(flRestoreCursor, GetUICursor().IsVisible());

        if (!ReloadUI())
            return;

        m_Flags.set(flRestoreConsole, Console->bVisible);

        if (b_is_single)
            m_Flags.set(flRestorePause, Device.Paused());

        Console->Hide();

        if (b_is_single)
        {
            m_Flags.set(flRestorePauseStr, bShowPauseString);
            bShowPauseString = FALSE;
            if (!m_Flags.test(flRestorePause))
                Device.Pause(TRUE, TRUE, FALSE, "mm_activate2");
        }

        if (g_pGameLevel)
        {
            if (b_is_single)
            {
                Device.seqFrame.Remove(g_pGameLevel);
            }
            Device.seqRender.Remove(g_pGameLevel);
            CCameraManager::ResetPP();
        };
        Device.seqRender.Add(this, 4); // 1-console 2-cursor 3-tutorial

        Console->Execute("stat_memory");
        log_memory_phase("menu_active");
    }
    else
    {
        m_deactivated_frame = Device.dwFrame;
        m_Flags.set(flActive, FALSE);
        g_ui_menu_active = false;
        m_Flags.set(flNeedChangeCapture, TRUE);

        Device.seqRender.Remove(this);

        const bool show = Console->bVisible;
        if (show)
            Console->Hide();

        IR_Release();
        if (show)
            Console->Show();

        if (m_startDialog->IsShown())
            m_startDialog->HideDialog();

        CleanInternals();
        if (g_pGameLevel)
        {
            if (b_is_single)
            {
                Device.seqFrame.Add(g_pGameLevel);
            }
            Device.seqRender.Add(g_pGameLevel);
        };
        if (m_Flags.test(flRestoreConsole))
            Console->Show();

        if (b_is_single)
        {
            if (!m_Flags.test(flRestorePause))
                Device.Pause(FALSE, TRUE, FALSE, "mm_deactivate1");

            bShowPauseString = m_Flags.test(flRestorePauseStr);
        }

        if (m_Flags.test(flRestoreCursor))
            GetUICursor().Show();

        Device.Pause(FALSE, TRUE, TRUE, "mm_deactivate2");

        /* Xottab_DUTY:

           Original code does Device.Reset() twice
           if we are in main menu and game level exist

           The first time is normal reset
           The second one happens when
           we are closing main menu

           Probable reason is that level needs to be precached

           I changed Mixed and Debug to do precache only
           instead of resetting entire Device

           XXX: find any problems that may happen
        */
        if (m_Flags.test(flNeedVidRestart))
        {
            m_Flags.set(flNeedVidRestart, FALSE);
#ifdef NDEBUG
            Device.Reset();
#else
            // Do only a precache for Debug and Mixed
            Device.PreCache(20, false);
#endif
        }
    }
}

bool CMainMenu::ReloadUI()
{
    if (m_startDialog)
    {
        if (m_startDialog->IsShown())
            m_startDialog->HideDialog();
        CleanInternals();
    }
    IFactoryObject* dlg = NEW_INSTANCE(xray::make_clsid("MAIN_MNU"));
    if (!dlg)
    {
        m_Flags.set(flActive | flNeedChangeCapture, FALSE);
        g_ui_menu_active = false;
        return false;
    }
    xr_delete(m_startDialog);

    m_startDialog = smart_cast<CUIDialogWnd*>(dlg);
    VERIFY(m_startDialog);
    m_startDialog->m_bWorkInPause = true;
    m_startDialog->ShowDialog(true);
    return true;
}

bool CMainMenu::IsActive() const { return m_Flags.test(flActive); }
bool CMainMenu::CanSkipSceneRendering() { return IsActive() && !m_Flags.test(flGameSaveScreenshot); }

void CMainMenu::IR_OnActivate()
{
    MarkForemost(true);
}

void CMainMenu::IR_OnDeactivate()
{
    MarkForemost(false);
}

// IInputReceiver
void CMainMenu::IR_OnMousePress(int btn)
{
    if (!IsActive())
        return;

    IR_OnKeyboardPress(btn);
};

void CMainMenu::IR_OnMouseRelease(int btn)
{
    if (!IsActive())
        return;

    IR_OnKeyboardRelease(btn);
};

void CMainMenu::IR_OnMouseHold(int btn)
{
    if (!IsActive())
        return;

    IR_OnKeyboardHold(btn);
};

void CMainMenu::IR_OnMouseMove(int x, int y)
{
    if (!IsActive())
        return;
    CDialogHolder::IR_UIOnMouseMove(x, y);
};

bool IWantMyMouseBackScreamed = false;
void CMainMenu::IR_OnKeyboardPress(int dik)
{
    if (!IsActive())
        return;

    if ((pInput->iGetAsyncKeyState(SDL_SCANCODE_LALT) || pInput->iGetAsyncKeyState(SDL_SCANCODE_RALT))
        && (pInput->iGetAsyncKeyState(SDL_SCANCODE_LGUI) || pInput->iGetAsyncKeyState(SDL_SCANCODE_RGUI)))
    {
        IWantMyMouseBackScreamed = true;
        pInput->GrabInput(false);
        Device.SetWindowDraggable(true);
    }

    switch (GetBindedAction(dik))
    {
    case kSCREENSHOT:
        GEnv.Render->Screenshot();
        return;

    case kCONSOLE:
        Console->Show();
        return;

    case kEDITOR:
        Device.editor().SwitchToNextState();
        return;
    }

    CDialogHolder::IR_UIOnKeyboardPress(dik);
};

void CMainMenu::IR_OnKeyboardRelease(int dik)
{
    if (!IsActive())
        return;

    if (IWantMyMouseBackScreamed)
    {
        IWantMyMouseBackScreamed = false;
        pInput->GrabInput(true);
        Device.SetWindowDraggable(false);
    }

    CDialogHolder::IR_UIOnKeyboardRelease(dik);
};

void CMainMenu::IR_OnKeyboardHold(int dik)
{
    if (!IsActive())
        return;

    CDialogHolder::IR_UIOnKeyboardHold(dik);
};

void CMainMenu::IR_OnTextInput(pcstr text)
{
    if (!IsActive())
        return;

    CDialogHolder::IR_UIOnTextInput(text);
}

void CMainMenu::IR_OnMouseWheel(float x, float y)
{
    if (!IsActive())
        return;

    CDialogHolder::IR_UIOnMouseWheel(x, y);
}

void CMainMenu::IR_OnControllerPress(int dik, const ControllerAxisState& state)
{
    if (!IsActive())
        return;

    if (dik > XR_CONTROLLER_BUTTON_INVALID && dik < XR_CONTROLLER_BUTTON_MAX)
    {
        IR_OnKeyboardPress(dik);
        return;
    }
    CDialogHolder::IR_UIOnControllerPress(dik, state);
}

void CMainMenu::IR_OnControllerRelease(int dik, const ControllerAxisState& state)
{
    if (!IsActive())
        return;

    if (dik > XR_CONTROLLER_BUTTON_INVALID && dik < XR_CONTROLLER_BUTTON_MAX)
    {
        IR_OnKeyboardRelease(dik);
        return;
    }
    CDialogHolder::IR_UIOnControllerRelease(dik, state);
}

void CMainMenu::IR_OnControllerHold(int dik, const ControllerAxisState& state)
{
    if (!IsActive())
        return;

    if (dik > XR_CONTROLLER_BUTTON_INVALID && dik < XR_CONTROLLER_BUTTON_MAX)
    {
        IR_OnKeyboardHold(dik);
        return;
    }
    CDialogHolder::IR_UIOnControllerHold(dik, state);
}

bool CMainMenu::OnRenderPPUI_query() { return IsActive() && !m_Flags.test(flGameSaveScreenshot) && b_shniaganeed_pp; }

void CMainMenu::OnRender()
{
    ZoneScoped;

    if (m_Flags.test(flGameSaveScreenshot))
        return;

    XR_MENU_DIAG_ONCE("[PP_GATE] frame=%u b_shniaganeed_pp=%d", Device.dwFrame, b_shniaganeed_pp);

    GEnv.Render->RenderMenu();
    if (!OnRenderPPUI_query())
    {
        DoRenderDialogs();
        UI().RenderFont();
    }
}

void CMainMenu::OnRenderPPUI_main()
{
#if XR_UI_PHASE_PROBES
    static bool s_ui_win_init = false;
    static std::chrono::steady_clock::time_point s_ui_win_start{};
    static u32 s_ui_frames = 0;
    static double s_ui_ppstart_sum = 0.0;
    static double s_ui_dialogs_sum = 0.0;
    static double s_ui_font_sum = 0.0;
    static double s_ui_ppstop_sum = 0.0;
    static double s_ui_total_sum = 0.0;
#endif
    if (!IsActive())
        return;

    if (m_Flags.test(flGameSaveScreenshot))
        return;

#if XR_UI_PHASE_PROBES
    const auto t0 = std::chrono::steady_clock::now();
#endif
    UI().pp_start();
#if XR_UI_PHASE_PROBES
    const auto t1 = std::chrono::steady_clock::now();
    auto t2 = t1;
    auto t3 = t1;
#endif

    if (OnRenderPPUI_query())
    {
        DoRenderDialogs();
#if XR_UI_PHASE_PROBES
    t2 = std::chrono::steady_clock::now();
#endif
        UI().RenderFont();
#if XR_UI_PHASE_PROBES
    t3 = std::chrono::steady_clock::now();
#endif
    }

    UI().pp_stop();
#if XR_UI_PHASE_PROBES
    const auto t4 = std::chrono::steady_clock::now();
    const double ui_ppstart_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    const double ui_dialogs_ms = std::chrono::duration<double, std::milli>(t2 - t1).count();
    const double ui_font_ms = std::chrono::duration<double, std::milli>(t3 - t2).count();
    const double ui_ppstop_ms = std::chrono::duration<double, std::milli>(t4 - t3).count();
    const double ui_total_ms = std::chrono::duration<double, std::milli>(t4 - t0).count();
    if (!s_ui_win_init) { s_ui_win_start = t0; s_ui_win_init = true; }
    ++s_ui_frames;
    s_ui_ppstart_sum += ui_ppstart_ms;
    s_ui_dialogs_sum += ui_dialogs_ms;
    s_ui_font_sum += ui_font_ms;
    s_ui_ppstop_sum += ui_ppstop_ms;
    s_ui_total_sum += ui_total_ms;
    const u32 ui_elapsed_ms = (u32)std::chrono::duration_cast<std::chrono::milliseconds>(t0 - s_ui_win_start).count();
    if (ui_elapsed_ms >= 1000 && s_ui_frames > 0) {
        const double uf = (double)s_ui_frames;
        Msg("[UI_MS] frames=%u elapsed_ms=%u ppstart_ms=%.2f dialogs_ms=%.2f font_ms=%.2f ppstop_ms=%.2f ui_total_ms=%.2f",
            s_ui_frames, ui_elapsed_ms,
            s_ui_ppstart_sum / uf, s_ui_dialogs_sum / uf, s_ui_font_sum / uf,
            s_ui_ppstop_sum / uf, s_ui_total_sum / uf);
        s_ui_win_start = t0;
        s_ui_frames = 0;
        s_ui_ppstart_sum = 0.0; s_ui_dialogs_sum = 0.0; s_ui_font_sum = 0.0;
        s_ui_ppstop_sum = 0.0; s_ui_total_sum = 0.0;
    }
#endif
}

void CMainMenu::OnRenderPPUI_PP()
{
    if (!IsActive())
        return;

    if (m_Flags.test(flGameSaveScreenshot))
        return;

    UI().pp_start();

    for (auto& window : m_pp_draw_wnds)
        window->Draw();

    UI().pp_stop();
}
/*
void CMainMenu::StartStopMenu(CUIDialogWnd* pDialog, bool bDoHideIndicators)
{
    pDialog->m_bWorkInPause = true;
    CDialogHolder::StartStopMenu(pDialog, bDoHideIndicators);
}*/

// pureFrame
void CMainMenu::OnFrame()
{
    ZoneScoped;

    if (m_Flags.test(flNeedChangeCapture))
    {
        m_Flags.set(flNeedChangeCapture, FALSE);
        if (m_Flags.test(flActive))
            IR_Capture();
        else
            IR_Release();
    }
    CDialogHolder::OnFrame();

    // screenshot stuff
    if (m_Flags.test(flGameSaveScreenshot) && Device.dwFrame > m_screenshotFrame)
    {
        m_Flags.set(flGameSaveScreenshot, FALSE);
        GEnv.Render->Screenshot(IRender::SM_FOR_GAMESAVE, m_screenshot_name);

        if (g_pGameLevel && m_Flags.test(flActive))
        {
            Device.seqFrame.Remove(g_pGameLevel);
            Device.seqRender.Remove(g_pGameLevel);
        };

        if (m_Flags.test(flRestoreConsole))
            Console->Show();
    }

    if (IsActive() || m_sPDProgress.IsInProgress)
    {
        GSUpdateStatus status = m_pGameSpyFull->Update();
        if (status != GSUpdateStatus::ConnectingToMaster)
            Hide_CTMS_Dialog();
        switch (status)
        {
        case GSUpdateStatus::MasterUnreachable:
        case GSUpdateStatus::Unknown: SetErrorDialog(ErrMasterServerConnectFailed); break;
        case GSUpdateStatus::OutOfService: SetErrorDialog(ErrGSServiceFailed); break;
        }
    }

    if (IsActive())
    {
        CheckForErrorDlg();
        if (m_Flags.test(flNeedUIRestart))
        {
            m_Flags.set(flNeedUIRestart, false);
            ReloadUI();
            m_startDialog->SendMessage(m_startDialog, MAIN_MENU_RELOADED, NULL);
        }
    }
}

void CMainMenu::OnDeviceCreate() {}
void CMainMenu::Screenshot(IRender::ScreenshotMode mode, LPCSTR name)
{
    if (mode != IRender::SM_FOR_GAMESAVE)
    {
        GEnv.Render->Screenshot(mode, name);
    }
    else
    {
        m_Flags.set(flGameSaveScreenshot, TRUE);
        xr_strcpy(m_screenshot_name, name);
        if (g_pGameLevel && m_Flags.test(flActive))
        {
            Device.seqFrame.Add(g_pGameLevel);
            Device.seqRender.Add(g_pGameLevel);
        };
        m_screenshotFrame = Device.dwFrame + 1;
        m_Flags.set(flRestoreConsole, Console->bVisible);
        Console->Hide();
    }
}

void CMainMenu::RegisterPPDraw(CUIWindow* w)
{
    UnregisterPPDraw(w);
    m_pp_draw_wnds.push_back(w);
}

void CMainMenu::UnregisterPPDraw(CUIWindow* w)
{
    m_pp_draw_wnds.erase(std::remove(m_pp_draw_wnds.begin(), m_pp_draw_wnds.end(), w), m_pp_draw_wnds.end());
}

void CMainMenu::SetErrorDialog(EErrorDlg ErrDlg) { m_NeedErrDialog = ErrDlg; };
void CMainMenu::CheckForErrorDlg()
{
    if (m_NeedErrDialog == ErrNoError)
        return;
    m_pMB_ErrDlgs[m_NeedErrDialog]->ShowDialog(false);
    m_NeedErrDialog = ErrNoError;
};

bool CMainMenu::FillDebugTree(const CUIDebugState& debugState)
{
#ifndef MASTER_GOLD
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_OpenOnArrow;
    if (debugState.selected == this)
        flags |= ImGuiTreeNodeFlags_Selected;

    const bool open = ImGui::TreeNodeEx(this, flags, "Main menu (%s)", GetDebugType());
    if (ImGui::IsItemClicked())
        debugState.select(this);

    if (open)
    {
        CDialogHolder::FillDebugTree(debugState);
        if (m_startDialog)
            m_startDialog->FillDebugTree(debugState);
        else
            ImGui::BulletText("Please, open main menu to see it's structure");
        ImGui::TreePop();
    }

    return open;
#else
    UNUSED(debugState);
    return false;
#endif
}

void CMainMenu::SwitchToMultiplayerMenu() { m_startDialog->Dispatch(2, 1); };
void CMainMenu::DestroyInternal(bool bForce)
{
    if (m_startDialog && ((m_deactivated_frame < Device.dwFrame + 4) || bForce))
    {
        m_startDialog->HideDialog();
        xr_delete(m_startDialog);
    }
}

void CMainMenu::OnPatchCheck(bool success)
{
    if (!success)
    {
        m_pMB_ErrDlgs[NoNewPatch]->ShowDialog(false);
        return;
    }
    if (m_sPDProgress.IsInProgress)
        return;
}

void CMainMenu::OnSessionTerminate(LPCSTR reason)
{
    if (m_NeedErrDialog == SessionTerminate && (Device.dwTimeGlobal - m_start_time) < 8000)
        return;

    m_start_time = Device.dwTimeGlobal;
    LPCSTR str = StringTable().translate("ui_st_kicked_by_server").c_str();
    pstr text;

    if (reason && xr_strlen(reason) && reason[0] == '@')
    {
        STRCONCAT(text, reason + 1);
    }
    else
    {
        STRCONCAT(text, str, " ", reason);
    }

    m_pMB_ErrDlgs[SessionTerminate]->SetText(StringTable().translate(text).c_str());
    SetErrorDialog(CMainMenu::SessionTerminate);
}

void CMainMenu::OnLoadError(LPCSTR module)
{
    LPCSTR str = StringTable().translate("ui_st_error_loading").c_str();
    string1024 Text;
    strconcat(sizeof(Text), Text, str, " ");
    xr_strcat(Text, sizeof(Text), module);
    m_pMB_ErrDlgs[LoadingError]->SetText(Text);
    SetErrorDialog(CMainMenu::LoadingError);
}

void CMainMenu::CancelDownload()
{
    m_sPDProgress.IsInProgress = false;
}

void CMainMenu::SetNeedVidRestart() { m_Flags.set(flNeedVidRestart, TRUE); }
void CMainMenu::OnDeviceReset()
{
    if (IsActive() && g_pGameLevel)
        SetNeedVidRestart();
}

void CMainMenu::OnUIReset()
{
    // At this point, we may still be executing Lua script.
    // It is not safe to recreate the menu here.
    m_Flags.set(flNeedUIRestart, true);
}

// -------------------------------------------------------------------------------------------------

LPCSTR AddHyphens(LPCSTR c)
{
    static string64 buf;

    u32 sz = xr_strlen(c);
    u32 j = 0;

    for (u32 i = 1; i <= 3; ++i)
    {
        buf[i * 5 - 1] = '-';
    }

    for (u32 i = 0; i < sz; ++i)
    {
        j = i + iFloor(i / 4.0f);
        buf[j] = c[i];
    }
    buf[sz + iFloor(sz / 4.0f)] = 0;

    return buf;
}

LPCSTR DelHyphens(LPCSTR c)
{
    static string64 buf;

    u32 sz = xr_strlen(c);
    u32 sz1 = _min(iFloor(sz / 4.0f), 3);

    u32 j = 0;
    for (u32 i = 0; i < sz - sz1; ++i)
    {
        j = i + iFloor(i / 4.0f);
        buf[i] = c[j];
    }
    buf[sz - sz1] = 0;

    return buf;
}

// extern	int VerifyClientCheck(const char *key, unsigned short cskey);

bool CMainMenu::IsCDKeyIsValid()
{
#ifdef XR_PLATFORM_WINDOWS
    if (!m_pGameSpyFull || !m_pGameSpyFull->GetGameSpyHTTP())
        return false;
    string64 CDKey = "";
    GetCDKey_FromRegistry(CDKey);

#ifndef DEMO_BUILD
    if (!xr_strlen(CDKey))
        return true;
#endif

    int GameID = 0;
    for (int i = 0; i < 4; i++)
    {
        GetGameID(&GameID, i);
        if (VerifyClientCheck(CDKey, (unsigned short)(GameID)) == 1)
            return true;
    };
    return false;
#else
    return true;
#endif
}

bool CMainMenu::ValidateCDKey()
{
    if (IsCDKeyIsValid())
        return true;
    SetErrorDialog(CMainMenu::ErrCDKeyInvalid);
    return false;
}

void CMainMenu::Show_CTMS_Dialog()
{
    if (!m_pMB_ErrDlgs[ConnectToMasterServer])
        return;
    if (m_pMB_ErrDlgs[ConnectToMasterServer]->IsShown())
        return;
    m_pMB_ErrDlgs[ConnectToMasterServer]->ShowDialog(false);
}

void CMainMenu::Hide_CTMS_Dialog()
{
    if (!m_pMB_ErrDlgs[ConnectToMasterServer])
        return;
    if (!m_pMB_ErrDlgs[ConnectToMasterServer]->IsShown())
        return;
    m_pMB_ErrDlgs[ConnectToMasterServer]->HideDialog();
}

LPCSTR CMainMenu::GetGSVer()
{
    static string256 buff;
    xr_strcpy(buff, GetGameVersion());
    return buff;
}

LPCSTR CMainMenu::GetPlayerName()
{
    gamespy_gp::login_manager* l_mngr = GetLoginMngr();
    gamespy_gp::profile const* tmp_prof = l_mngr ? l_mngr->get_current_profile() : NULL;

    if (tmp_prof)
    {
        m_player_name = tmp_prof->unique_nick();
    }
    else
    {
        string512 name;
        GetPlayerName_FromRegistry(name, sizeof(name));
        m_player_name = name;
    }
    return m_player_name.c_str();
}

LPCSTR CMainMenu::GetCDKeyFromRegistry()
{
    string512 key = { 0 };
    GetCDKey_FromRegistry(key);
    m_cdkey._set(key);
    return m_cdkey.c_str();
}

void CMainMenu::Show_DownloadMPMap(LPCSTR text, LPCSTR url)
{
    m_downloaded_mp_map_url._set(url);

    if (CUIMessageBoxEx* downloadMsg = m_pMB_ErrDlgs[DownloadMPMap])
    {
        downloadMsg->SetText(text);
        downloadMsg->SetTextEditURL(url);

        downloadMsg->ShowDialog(false);
    }
    else
    {
        OnDownloadMPMap(nullptr, nullptr);
    }
}

void CMainMenu::OnDownloadMPMap_CopyURL(CUIWindow* w, void* d)
{
    LPCSTR url = m_downloaded_mp_map_url.c_str();
    os_clipboard::copy_to_clipboard(url);
}

void CMainMenu::OnDownloadMPMap(CUIWindow* w, void* d)
{
    LPCSTR url = m_downloaded_mp_map_url.c_str();
#ifdef XR_PLATFORM_WINDOWS
    LPCSTR params = NULL;
    STRCONCAT(params, "/C start ", url);
    ShellExecute(0, "open", "cmd.exe", params, NULL, SW_SHOW);
#else
    std::string command = "xdg-open " + std::string{url};
    std::ignore = system(command.c_str());
#endif
}

demo_info const* CMainMenu::GetDemoInfo(LPCSTR file_name)
{
    if (!m_demo_info_loader)
    {
        m_demo_info_loader = xr_new<demo_info_loader>();
    }
    return m_demo_info_loader->get_demofile_info(file_name);
}
