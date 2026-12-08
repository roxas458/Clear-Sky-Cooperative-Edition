#pragma once
#include <string>
#ifdef _WIN32
#include "csce_native_model.hpp"
#include "csce_pre_session.hpp"
#endif
#include "xrUICore/Windows/UIWindow.h"

class CUIStatic;
class CUIXml;
class CUIScrollView;
class CMMSound;

class CUIMMMagnifer final : public CUIStatic
{
public:
    CUIMMMagnifer();
    ~CUIMMMagnifer() override;
    void SetPPMode();
    void ResetPPMode();
    bool GetPPMode() const { return m_bPP; };

    pcstr GetDebugType() override { return "CUIMMMagnifer"; }

protected:
    bool m_bPP{};
};

class CUIMMShniaga final : public CUIWindow, public CDeviceResetNotifier
{
public:
    CUIMMShniaga();
    ~CUIMMShniaga() override;

    void InitShniaga(CUIXml& xml_doc, LPCSTR path);
    virtual void Update();
    virtual void Draw();

    virtual bool OnMouseAction(float x, float y, EUIMessages mouse_action);
    virtual bool OnKeyboardAction(int dik, EUIMessages keyboard_action);
    bool OnControllerAction(int axis, const ControllerAxisState& state, EUIMessages controller_action) override;
    virtual void SendMessage(CUIWindow* pWnd, s16 msg, void* pData = 0);
    void SetVisibleMagnifier(bool f);
    virtual void OnDeviceReset();
    enum enum_page_id
    {
        epi_main = 0x00,
        epi_new_game,
        epi_new_network_game,
        epi_cst,
        epi_none
    }; // enum	enum_page_id
    void SetPage(enum_page_id page_id, LPCSTR xml_file, LPCSTR xml_path);
    void ShowPage(enum_page_id page_id);

protected:
    typedef enum { E_Begin = 0, E_Update, E_Finilize, E_Stop } EVENT;

    void SelectBtn(int btn);
    void SelectBtn(CUIWindow* btn);
    int BtnCount();
    void OnBtnClick();

    void ProcessEvent(EVENT ev);

    bool IsButton(CUIWindow* st);
    void CreateList(xr_vector<CUIStatic*>& lst, CUIXml& xml_doc, LPCSTR path, bool required = true);
    void ShowMain();
    void ShowNewGame();
    void ShowNetworkGame();
    float pos(float x1, float x2, u32 t);

    pcstr GetDebugType() override { return "CUIMMShniaga"; }

    CUIStatic* m_shniaga;
    CUIMMMagnifer* m_magnifier;
    CUIStatic* m_anims[2];
    CUIStatic* m_gratings[2];
    CUIScrollView* m_view;

    u32 m_start_time;
    u32 m_run_time;
    float m_origin;
    float m_destination;
    float m_mag_pos;
    float m_offset;

    xr_vector<CUIStatic*> m_buttons;
    xr_vector<CUIStatic*> m_buttons_new;
    xr_vector<CUIStatic*> m_buttons_new_network;
#ifdef _WIN32
    xr_vector<CUIStatic*> m_cst_buttons;
    CUIWindow* m_cst_panel=nullptr;
    CUIStatic *m_cst_backdrop=nullptr,*m_cst_header_bg=nullptr,*m_cst_detail_bg=nullptr,
        *m_cst_title=nullptr,*m_cst_subtitle=nullptr,*m_cst_footer=nullptr;
    CUIStatic* m_cst_cards[8]{};
    CUIStatic* m_cst_details[6]{};
    Fvector2 m_cst_panel_available{},m_cst_old_pos{},m_cst_old_size{},m_cst_old_mag{},m_cst_old_row_size{};
    EWindowAlignment m_cst_old_alignment{};
    u32 m_cst_old_row_color=0;
    bool m_cst_old_view_shown=false,m_cst_old_view_enabled=false;
    bool m_cst_old_shniaga_shown=false,m_cst_old_shniaga_enabled=false;
    CUIStatic* m_cst_table_header=nullptr;
    CUIStatic* m_cst_table_summary=nullptr;
    CUIStatic* m_cst_table_head[4]{};
    CUIStatic* m_cst_table_cells[8][4]{};
    void CstTableReset();
    void CstTableSetup();
    void CstTableRefresh();
    bool m_cst_native_capture=false;
    bool m_cst_native_active=false,m_cst_native_old_shniaga=false;
    Fvector2 m_cst_native_row_size{};
    u32 m_cst_native_row_color=0;
    bool CstPanelOpen();
    void CstPanelClose();
    bool m_cst_shutdown_requested=false;
    void CstPrepareShutdown();
    void CstPanelLayout();
    void CstPanelRefresh();
    bool CstPanelMouse(EUIMessages action);
    std::string m_cst_campaign="story_01",m_cst_name="Host",m_cst_guest_name="Guest",m_cst_ip="127.0.0.1",m_cst_status,m_cst_backup;
    csce_native::Page m_cst_page=csce_native::Page::Home,m_cst_browser_return=csce_native::Page::Home;
    csce_native::Action m_cst_field=csce_native::Action::Name;
    csce_native::Editor m_cst_editor;
    std::vector<csce_native::Row> m_cst_rows;
    std::vector<std::string> m_cst_entries,m_cst_saved;
    std::size_t m_cst_offset=0;
    bool m_cst_abandoned=false;
    void* m_cst_probe=nullptr;
    void* m_cst_probe_pipe=nullptr;
    unsigned long long m_cst_probe_started=0,m_cst_probe_checked=0;
    std::string m_cst_detail,m_cst_browser_message;
    std::vector<csce_native::ServerRow> m_cst_server_rows;
    const csce_native::ServerRow* CstServer(const std::string& ip) const;
    void CstRefresh();
    void CstStopProbe();
    void CstPollProbe();
    void* m_cst_room=nullptr;
    void* m_cst_room_in=nullptr;
    void* m_cst_room_out=nullptr;
    unsigned long long m_cst_room_seen=0;
    bool m_cst_native_npc=true;
    bool m_cst_entity_replication=false;
    bool m_cst_room_pending=false;
    unsigned m_cst_room_phase=0;
    unsigned long long m_cst_room_sent=0;
    std::string m_cst_room_args;
    std::string m_cst_room_buffer,m_cst_room_message;
    csce_pre::View m_cst_room_view;
    void CstRoomStop();
    void CstRoomBegin(const std::string& args);
    void CstRoomSend(const char* op);
    void CstRoomPoll();
    void CstPage(csce_native::Page page);
    void CstBack();
    std::string& CstField();
    unsigned m_cst_mode=0,m_cst_slots=4;
    int m_cst_edit=-1;
    void* m_cst_check=nullptr;
    bool m_cst_start=false;
    void CstShow();
    void CstLabels();
    void CstClick();
    void CstPoll();
    bool CstKey(int dik,EUIMessages action);
    std::string CstArgs() const;
#endif

    int m_selected_btn;
    enum_page_id m_page;
    CUIWindow* m_selected;
    CMMSound* m_sound;

    enum
    {
        fl_SoundFinalized = 1,
        fl_MovingStoped = 2
    };

    Flags32 m_flags;
};
