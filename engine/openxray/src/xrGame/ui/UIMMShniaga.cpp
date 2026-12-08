#include "StdAfx.h"
#include "UIMMShniaga.h"
#include "xrUICore/Cursor/UICursor.h"
#include "xrUICore/Static/UIStatic.h"
#include "xrUICore/ScrollView/UIScrollView.h"
#include "UIXmlInit.h"
#include "MMSound.h"
#include "game_base_space.h"
#include "Level.h"
#include "Common/object_broker.h"
#include <math.h>
#include "Actor.h"
#include "saved_game_wrapper.h"
#include "login_manager.h"
#include "MainMenu.h"
#include "xrGameSpy/GameSpy_Full.h"
#include "UIHelper.h"
#include "csce_coop_menu_native.inc"
#ifdef _WIN32
static UINT cst_menu_language(const xr_vector<CUIStatic*>& buttons);
static std::string cst_menu_encode(const wchar_t* value,UINT cp);
#endif

extern string_path g_last_saved_game;
void cst_reconcile_last_save();

CUIMMMagnifer::CUIMMMagnifer() : CUIStatic(CUIMMMagnifer::GetDebugType()) {}

CUIMMMagnifer::~CUIMMMagnifer()
{
    if (GetPPMode())
        MainMenu()->UnregisterPPDraw(this);
}

void CUIMMMagnifer::SetPPMode()
{
    m_bPP = true;
    MainMenu()->RegisterPPDraw(this);
    Show(false);
};

void CUIMMMagnifer::ResetPPMode()
{
    if (GetPPMode())
    {
        MainMenu()->UnregisterPPDraw(this);
        m_bPP = false;
    }
}

////////////////////////////////////////////

CUIMMShniaga::CUIMMShniaga() : CUIWindow(CUIMMShniaga::GetDebugType())
{
    m_sound = xr_new<CMMSound>();

    m_view = xr_new<CUIScrollView>();
    AttachChild(m_view);
    m_shniaga = xr_new<CUIStatic>("Shniaga");
    AttachChild(m_shniaga);
    m_magnifier = xr_new<CUIMMMagnifer>();
    m_shniaga->AttachChild(m_magnifier);
    m_magnifier->SetPPMode();
    m_mag_pos = 0;

    m_selected = NULL;

    m_start_time = 0;
    m_origin = 0;
    m_destination = 0;
    m_run_time = 0;

    m_flags.zero();

    m_selected_btn = -1;
    m_page = epi_none;
}

CUIMMShniaga::~CUIMMShniaga()
{
#ifdef _WIN32
    CstPanelClose();
#endif
    xr_delete(m_magnifier);
    xr_delete(m_shniaga);
    xr_delete(m_view);
    xr_delete(m_sound);

    delete_data(m_buttons);
    delete_data(m_buttons_new);
    delete_data(m_buttons_new_network);
#ifdef _WIN32
    CstRoomStop();
    CstStopProbe();
    if(m_cst_check)CloseHandle(m_cst_check);
    delete_data(m_cst_buttons);
#endif
}

void CUIMMShniaga::InitShniaga(CUIXml& xml_doc, LPCSTR path)
{
    string256 _path;

    CUIXmlInit::InitWindow(xml_doc, path, 0, this);
    strconcat(sizeof(_path), _path, path, ":shniaga:magnifire");
    CUIXmlInit::InitStatic(xml_doc, _path, 0, m_magnifier);
    m_mag_pos = m_magnifier->GetWndPos().x;
    strconcat(sizeof(_path), _path, path, ":shniaga");
    CUIXmlInit::InitStatic(xml_doc, _path, 0, m_shniaga);

    strconcat(sizeof(_path), _path, path, ":shniaga:left_anim");
    m_anims[0] = UIHelper::CreateStatic(xml_doc, _path, m_shniaga, false);

    strconcat(sizeof(_path), _path, path, ":shniaga:right_anim");
    m_anims[1] = UIHelper::CreateStatic(xml_doc, _path, m_shniaga, false);

    strconcat(sizeof(_path), _path, path, ":shniaga:left_grating");
    m_gratings[0] = UIHelper::CreateStatic(xml_doc, _path, m_shniaga, false);

    strconcat(sizeof(_path), _path, path, ":shniaga:right_grating");
    m_gratings[1] = UIHelper::CreateStatic(xml_doc, _path, m_shniaga, false);

    strconcat(sizeof(_path), _path, path, ":buttons_region");
    CUIXmlInit::InitScrollView(xml_doc, _path, 0, m_view);
    strconcat(sizeof(_path), _path, path, ":shniaga:magnifire:y_offset");
    m_offset = xml_doc.ReadFlt(_path, 0, 0);

    if (!g_pGameLevel || !g_pGameLevel->bReady)
    {
        cst_reconcile_last_save();
        if (!*g_last_saved_game || !CSavedGameWrapper::valid_saved_game(g_last_saved_game))
            CreateList(m_buttons, xml_doc, "menu_main");
        else
            CreateList(m_buttons, xml_doc, "menu_main_last_save");

        CreateList(m_buttons_new, xml_doc, "menu_new_game");
    }
    else
    {
        if (GameID() == eGameIDSingle)
        {
            VERIFY(Actor());
            if (Actor() && !Actor()->g_Alive())
                CreateList(m_buttons, xml_doc, "menu_main_single_dead");
            else
                CreateList(m_buttons, xml_doc, "menu_main_single");
        }
        else
            CreateList(m_buttons, xml_doc, "menu_main_mm");
    }
    CreateList(m_buttons_new_network, xml_doc, "menu_network_game", false);

    ShowMain();

    m_sound->Init(xml_doc, "menu_sound");
    m_sound->music_Play();
}

void CUIMMShniaga::OnDeviceReset() {}

void CUIMMShniaga::CreateList(xr_vector<CUIStatic*>& lst, CUIXml& xml_doc, LPCSTR path, bool required /*= true*/)
{
    u32 color;
    CGameFont* pF;

    float button_height = xml_doc.ReadAttribFlt("button", 0, "h");
    const float btn_height = xml_doc.ReadAttribFlt(path, 0, "btn_height");

    if (button_height == 0.0f && btn_height > button_height)
        button_height = btn_height;

    R_ASSERT(button_height > 0 || !required);

    CUIXmlInit::InitFont(xml_doc, path, 0, color, pF);
    if (!pF)
    {
        R_ASSERT(!required);
        return;
    }

    int nodes_num = xml_doc.GetNodesNum(path, 0, "btn");

    XML_NODE tab_node = xml_doc.NavigateToNode(path, 0);
    xml_doc.SetLocalRoot(tab_node);

    for (int i = 0; i < nodes_num; ++i)
    {
        auto* st = xr_new<CUIStatic>("Button");
        st->SetWndPos(Fvector2().set(0, 0));
        st->SetWndSize(Fvector2().set(m_view->GetDesiredChildWidth(), button_height));
        st->SetFont(pF);
        st->SetTextComplexMode(false);
        st->SetTextST(xml_doc.ReadAttrib("btn", i, "caption"));
        st->SetTextColor(color);
        st->SetTextAlignment(CGameFont::alCenter);
        st->SetVTextAlignment(valCenter);
        st->SetWindowName(xml_doc.ReadAttrib("btn", i, "name"));
        st->SetMessageTarget(this);

        lst.push_back(st);
    }
    xml_doc.SetLocalRoot(xml_doc.GetRoot());
#ifdef _WIN32
    if(&lst==&m_buttons&&!g_pGameLevel&&!GEnv.isDedicatedServer&&
        (!xr_strcmp(path,"menu_main")||!xr_strcmp(path,"menu_main_last_save")||!xr_strcmp(path,"menu_main_logout"))){
        auto* st=xr_new<CUIStatic>("Button");
        st->SetWndPos(Fvector2().set(0,0));
        st->SetWndSize(Fvector2().set(m_view->GetDesiredChildWidth(),button_height));
        st->SetFont(pF);st->SetTextComplexMode(false);
        const auto cst_main_cp=cst_menu_language(lst);
        const auto cst_main_label=cst_menu_encode(L"\u041a\u043e\u043e\u043f\u0435\u0440\u0430\u0442\u0438\u0432",cst_main_cp);
        st->SetText(cst_main_label.empty()?"Cooperative":cst_main_label.c_str());
        st->SetTextColor(color);
        st->SetTextAlignment(CGameFont::alCenter);st->SetVTextAlignment(valCenter);
        st->SetWindowName("btn_cst_coop");st->SetMessageTarget(this);
        auto where=lst.begin();
        while(where!=lst.end()&&xr_strcmp((*where)->WindowName(),"btn_net_game")&&
            xr_strcmp((*where)->WindowName(),"btn_multiplayer")&&xr_strcmp((*where)->WindowName(),"btn_options"))++where;
        lst.insert(where,st);
        if(m_cst_buttons.empty()){
            for(unsigned i=0;i<8;++i){
                auto* item=xr_new<CUIStatic>("Button");
                item->SetWndPos(Fvector2().set(0,0));
                item->SetWndSize(Fvector2().set(m_view->GetDesiredChildWidth(),button_height));
                item->SetFont(pF);item->SetTextComplexMode(false);
                item->SetTextColor(color);item->SetTextAlignment(CGameFont::alCenter);
                item->SetVTextAlignment(valCenter);item->SetMessageTarget(this);
                item->SetWindowName("btn_cst_native");m_cst_buttons.push_back(item);
            }
        }
    }
#endif
}

void CUIMMShniaga::SetPage(enum_page_id page_id, LPCSTR xml_file, LPCSTR xml_path)
{
    VERIFY(m_page != page_id);
    xr_vector<CUIStatic*>* lst = nullptr;
    switch (page_id)
    {
    case epi_main:             lst = &m_buttons;             break;
    case epi_new_game:         lst = &m_buttons_new;         break;
    case epi_new_network_game: lst = &m_buttons_new_network; break;
    }
    if(!lst)return;
    delete_data(*lst);

    CUIXml tmp_xml;
    tmp_xml.Load(CONFIG_PATH, UI_PATH, UI_PATH_DEFAULT, xml_file);
    CreateList(*lst, tmp_xml, xml_path);
}

void CUIMMShniaga::ShowPage(enum_page_id page_id)
{
    switch (page_id)
    {
    case epi_main:
    {
        ShowMain();
        break;
    }
    case epi_new_game:
    {
        ShowNewGame();
        break;
    }
    case epi_new_network_game:
    {
        ShowNetworkGame();
        break;
    }
    }
}

void CUIMMShniaga::ShowMain()
{
#ifdef _WIN32
    CstPanelClose();
#endif
#ifdef _WIN32
    CstRoomStop();
    CstStopProbe();
    m_cst_edit=-1;m_cst_start=false;m_cst_abandoned=true;
#endif
    m_page = epi_main;
    m_view->Clear();
    for (u32 i = 0; i < m_buttons.size(); i++)
        m_view->AddWindow(m_buttons[i], false);

    m_selected=nullptr; m_selected_btn=-1;
    if(!m_buttons.empty())SelectBtn(m_buttons[0]);
}

void CUIMMShniaga::ShowNewGame()
{
#ifdef _WIN32
    CstPanelClose();
#endif
    m_page = epi_new_game;
    m_view->Clear();
    for (u32 i = 0; i < m_buttons_new.size(); i++)
        m_view->AddWindow(m_buttons_new[i], false);

    m_selected=nullptr; m_selected_btn=-1;
    if(!m_buttons_new.empty())SelectBtn(m_buttons_new[0]);
}

void CUIMMShniaga::ShowNetworkGame()
{
#ifdef _WIN32
    CstPanelClose();
#endif
    m_page = epi_new_network_game;
    m_view->Clear();

    for (u32 i = 0, count = m_buttons_new_network.size(); i < count; ++i)
    {
        m_view->AddWindow(m_buttons_new_network[i], false);
    }
    m_selected=nullptr; m_selected_btn=-1;
    if(!m_buttons_new_network.empty())SelectBtn(m_buttons_new_network[0]);
}

bool CUIMMShniaga::IsButton(CUIWindow* st)
{
    for (u32 i = 0; i < m_buttons.size(); ++i)
        if (m_buttons[i] == st)
            return true;

    for (u32 i = 0; i < m_buttons_new.size(); ++i)
        if (m_buttons_new[i] == st)
            return true;

    for (u32 i = 0, count = m_buttons_new_network.size(); i < count; ++i)
        if (m_buttons_new_network[i] == st)
            return true;

#ifdef _WIN32
    for(auto* row:m_cst_buttons)if(row==st)return true;
#endif
    return false;
}

void CUIMMShniaga::SendMessage(CUIWindow* pWnd, s16 msg, void* pData)
{
    CUIWindow::SendMessage(pWnd, msg, pData);
    if (IsButton(pWnd))
    {
        switch (msg)
        {
        case WINDOW_FOCUS_RECEIVED: SelectBtn(pWnd); break;
        }
    }
}

void CUIMMShniaga::SelectBtn(int btn)
{
#ifdef _WIN32
    if(m_page==epi_cst){
        if(btn<0||static_cast<std::size_t>(btn)>=m_cst_rows.size()||static_cast<std::size_t>(btn)>=m_cst_buttons.size())return;
        if(m_selected_btn==btn&&m_selected==m_cst_buttons[btn])return;
        m_selected=m_cst_buttons[btn];m_selected_btn=btn;
        m_view->ForceUpdate();
        Frect view,row;m_view->GetAbsoluteRect(view);m_selected->GetAbsoluteRect(row);
        if(row.y1<view.y1||row.y2>view.y2){
            m_view->ScrollToWindow(m_selected);
            m_view->ForceUpdate();
        }
        // No animated magnifier over the CST text. Selection and click
        // use the same logical row index, independent of XML list direction.
        m_sound->whell_Click();
        CstPanelRefresh();
        return;
    }
#endif
    m_view->Update();

    if(btn<0||btn>=BtnCount())return;
    if (epi_main == m_page)
        m_selected = m_buttons[btn];
    else if (epi_new_game == m_page)
        m_selected = m_buttons_new[btn];
    else if (epi_new_network_game == m_page)
        m_selected = m_buttons_new_network[btn];
#ifdef _WIN32
    else if(m_page==epi_cst)m_selected=m_cst_buttons[btn];
#endif

    m_selected_btn = btn;
    ProcessEvent(E_Begin);
}

void CUIMMShniaga::SelectBtn(CUIWindow* btn)
{
    const xr_vector<CUIStatic*>* list=nullptr;
    if(m_page==epi_main)list=&m_buttons;
    else if(m_page==epi_new_game)list=&m_buttons_new;
    else if(m_page==epi_new_network_game)list=&m_buttons_new_network;
#ifdef _WIN32
    else if(m_page==epi_cst)list=&m_cst_buttons;
#endif
    if(!list)return;
    for(size_t i=0;i<list->size();++i)
        if((*list)[i]==btn){SelectBtn(static_cast<int>(i));return;}
}

void CUIMMShniaga::Draw() { CUIWindow::Draw(); }
void CUIMMShniaga::Update()
{
#ifdef _WIN32
    CstPoll();
    if(m_cst_shutdown_requested)return;
    if(m_page==epi_cst){m_sound->music_Update();CUIWindow::Update();return;}
#endif
    if (m_start_time > Device.dwTimeContinual - m_run_time)
    {
        Fvector2 pos = m_shniaga->GetWndPos();

        if (m_anims[0])
        {
            float l = 2 * PI * m_anims[0]->GetHeight() / 2;
            int n = iFloor(pos.y / l);
            float a = 2 * PI * (pos.y - l * n) / l;
            m_anims[0]->SetHeading(-a);
            if (m_anims[1])
                m_anims[1]->SetHeading(a);
        }

        pos.y = this->pos(m_origin, m_destination, Device.dwTimeContinual - m_start_time);
        m_shniaga->SetWndPos(pos);
    }
    else
        ProcessEvent(E_Stop);

    if (m_start_time > Device.dwTimeContinual - m_run_time * 10 / 100)
        ProcessEvent(E_Finilize);

    ProcessEvent(E_Update);

    CUIWindow::Update();
}

bool CUIMMShniaga::OnMouseAction(float x, float y, EUIMessages mouse_action)
{
#ifdef _WIN32
    if(m_cst_shutdown_requested)return true;
#endif
#ifdef _WIN32
    if(CstPanelMouse(mouse_action))return true;
#endif
    Fvector2 pos = UI().GetUICursor().GetCursorPosition();
    Frect r;
    m_magnifier->GetAbsoluteRect(r);
    if (WINDOW_LBUTTON_DOWN == mouse_action && r.in(pos.x, pos.y))
    {
        OnBtnClick();
    }

    return CUIWindow::OnMouseAction(x, y, mouse_action);
}

void CUIMMShniaga::OnBtnClick()
{
#ifdef _WIN32
    if(m_cst_shutdown_requested)return;
#endif
    if(!m_selected||m_selected_btn<0||m_selected_btn>=BtnCount())return;
#ifdef _WIN32
    if(m_page==epi_cst){CstClick();return;}
    if(m_selected&&!xr_strcmp("btn_cst_coop",m_selected->WindowName())){
        CstShow();return;
    }
#endif
    if (0 == xr_strcmp("btn_new_game", m_selected->WindowName()))
        ShowNewGame();
    else if (0 == xr_strcmp("btn_new_back", m_selected->WindowName()))
        ShowMain();
    else
        GetMessageTarget()->SendMessage(m_selected, BUTTON_CLICKED);
}

bool CUIMMShniaga::OnKeyboardAction(int dik, EUIMessages keyboard_action)
{
#ifdef _WIN32
    if(m_cst_shutdown_requested)return true;
    if(CstKey(dik,keyboard_action))return true;
#endif
    if (CUIWindow::OnKeyboardAction(dik, keyboard_action))
        return true;

    EGameActions action;
    if (IsBinded(kQUIT, dik))
        action = kUI_BACK;
    else
        action = GetBindedAction(dik, EKeyContext::UI);

    // Check here only for key press to fix too fast clicks
    if (WINDOW_KEY_PRESSED == keyboard_action)
    {
        switch (action)
        {
        case kUI_ACCEPT:
            OnBtnClick();
            return true;

        case kUI_BACK:
            if (m_page != epi_main)
            {
                ShowMain();
                return true;
            }
            break;
        case kUI_MOVE_UP:
        case kUI_MOVE_DOWN:
            // CInput sends both 'key hold' and 'key press' during one frame for keyboard (not gamepad)
            // Prevent double scroll for keyboard
            // Prevent focus system triggering for gamepad
            return true;
        } // switch (GetBindedAction(dik))
    }
    else if (WINDOW_KEY_HOLD == keyboard_action)
    {
        switch (action)
        {
        case kUI_MOVE_UP:
            if (WINDOW_KEY_HOLD == keyboard_action && !m_flags.test(fl_MovingStoped))
                return true;

            if (m_selected_btn > 0)
                SelectBtn(m_selected_btn - 1);
            else
                SelectBtn(BtnCount() - 1);
            return true;

        case kUI_MOVE_DOWN:
            if (WINDOW_KEY_HOLD == keyboard_action && !m_flags.test(fl_MovingStoped))
                return true;

            if (m_selected_btn < BtnCount() - 1)
                SelectBtn(m_selected_btn + 1);
            else
                SelectBtn(0);
            return true;
        } // switch (GetBindedAction(dik))
    }

    return false;
}

bool CUIMMShniaga::OnControllerAction(int axis, const ControllerAxisState& state, EUIMessages controller_action)
{
    if (WINDOW_KEY_PRESSED == controller_action || WINDOW_KEY_HOLD == controller_action)
    {
        if (IsBinded(kUI_MOVE, axis, EKeyContext::UI) && !fis_zero(state.y))
        {
            if (!m_flags.test(fl_MovingStoped))
                return true;

            if (state.y < 0) // scroll up
            {
                if (m_selected_btn > 0)
                    SelectBtn(m_selected_btn - 1);
                else
                    SelectBtn(BtnCount() - 1);
            }
            else // scroll down
            {
                if (m_selected_btn < BtnCount() - 1)
                    SelectBtn(m_selected_btn + 1);
                else
                    SelectBtn(0);
            }
            return true;
        }
    }
    return CUIWindow::OnControllerAction(axis, state, controller_action);
}

int CUIMMShniaga::BtnCount()
{
    R_ASSERT(-1);
    if (m_page == 0)
        return (int)m_buttons.size();
    else if (m_page == 1)
        return (int)m_buttons_new.size();
    else if (m_page == 2)
        return (int)m_buttons_new_network.size();
#ifdef _WIN32
    else if(m_page==epi_cst)return static_cast<int>(m_cst_rows.size());
#endif
    else
        return -1;
}

float CUIMMShniaga::pos(float x1, float x2, u32 t)
{
    float x = 0;

    if (t <= m_run_time)
        x = log(1 + (t * 10.0f) / m_run_time) / log(11.0f);
    else if (t > m_run_time)
        x = 1;

    x *= abs(x2 - x1);

    if (x2 - x1 < 0)
        return x1 - x;
    else
        return x1 + x;
}

bool b_shniaganeed_pp = true;
void CUIMMShniaga::SetVisibleMagnifier(bool f)
{
    b_shniaganeed_pp = f;
    Fvector2 pos = m_magnifier->GetWndPos();
    if (f)
        pos.x = m_mag_pos;
    else
        pos.x = 1025;
    m_magnifier->SetWndPos(pos);
}

void CUIMMShniaga::ProcessEvent(EVENT ev)
{
    switch (ev)
    {
    case E_Begin:
    {
        // init whell sound
        m_sound->whell_Play();

        // calculate moving params
        m_start_time = Device.dwTimeContinual;
        m_origin = m_shniaga->GetWndPos().y;
        m_destination = m_selected->GetWndPos().y - m_magnifier->GetWndPos().y;
        m_destination += m_offset;
        m_run_time = u32((log(1 + abs(m_origin - m_destination)) / log(GetHeight())) * 300);
        if (m_run_time < 100)
            m_run_time = 100;

        // reset flags
        m_flags.set(fl_SoundFinalized, FALSE);
        m_flags.set(fl_MovingStoped, FALSE);
    }
    break;
    case E_Finilize:
        if (!m_flags.test(fl_SoundFinalized))
        {
            m_sound->whell_Click();

            m_flags.set(fl_SoundFinalized, TRUE);
        }
        break;
    case E_Stop:
        if (!m_flags.test(fl_MovingStoped))
        {
            m_sound->whell_Stop();

            Fvector2 pos = m_shniaga->GetWndPos();
            pos.y = m_destination;
            m_shniaga->SetWndPos(pos);

            m_flags.set(fl_MovingStoped, TRUE);
        }
        break;
    case E_Update: m_sound->music_Update(); break;
    }
}

#ifdef _WIN32
#include <fstream>
#include "csce_native_storage.inc"
#endif
#include "../csce_runtime_win.hpp"
bool cst_runtime_deactivate();
bool cst_profile_verified();
const char* cst_boot_status();
#include "csce_native_page.inc"
#include "csce_pre_menu.inc"
#include "xrCore/csce_shutdown_trace.hpp"
#include "csce_native_panel.inc"
