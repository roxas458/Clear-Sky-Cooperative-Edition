// Clear Sky native cooperative menu. Keep the original XML scroll view,
// magnifier, background, font, layout and wheel sounds. No custom cards.
#ifdef _WIN32
bool CUIMMShniaga::CstPanelOpen(){
    // Returning false deliberately selects the native scroll-list path
    // in CstPage. Do not resize/reparent original menu widgets.
    m_view->Show(true);m_view->Enable(true);
    m_shniaga->Show(true);
    if(auto* parent=GetParent();parent&&!parent->GetKeyboardCapturer()){
        parent->SetKeyboardCapture(this,true);
        m_cst_native_capture=true;
    }
    for(auto* item:m_cst_buttons){
        item->SetAutoDelete(false);
        item->SetWndSize(Fvector2().set(m_view->GetDesiredChildWidth(),m_cst_native_row_size.y));
        item->SetTextAlignment(CGameFont::alCenter);
        item->SetTextOffset(0,0);
        item->SetTextColor(m_cst_native_row_color);
        item->SetEllipsis(true);
        item->Show(true);
    }
    return false;
}
void CUIMMShniaga::CstPanelClose(){
    if(m_cst_native_capture){
        if(auto* parent=GetParent();parent&&parent->GetKeyboardCapturer()==this)
            parent->SetKeyboardCapture(this,false);
        m_cst_native_capture=false;
    }
    if(m_page==epi_cst){
        m_sound->whell_Stop();
        m_flags.set(fl_MovingStoped,TRUE);
        CstTableReset();m_view->Clear();
        m_selected=nullptr;m_selected_btn=-1;
    }
}
// Only called for an explicit committed profile transition, on the UI
// thread. Keep the normal engine shutdown; never terminate the process.
void CUIMMShniaga::CstPrepareShutdown(){
    if(m_cst_shutdown_requested)return;
    m_cst_shutdown_requested=true;
    cst_shutdown::write("CST menu quiesce begin");
    CstRoomStop();CstStopProbe();
    CstPanelClose();
    m_cst_edit=-1;m_cst_start=false;m_cst_abandoned=true;
    m_view->Clear();
    m_selected=nullptr;m_selected_btn=-1;m_page=epi_none;
    Show(false);Enable(false);
    cst_shutdown::write("CST menu quiesce complete");
}
void CUIMMShniaga::CstPanelLayout(){}
void CUIMMShniaga::CstPanelRefresh(){}
bool CUIMMShniaga::CstPanelMouse(EUIMessages action){
    if(m_page!=epi_cst)return false;
    const auto cursor=UI().GetUICursor().GetCursorPosition();
    Frect view;m_view->GetAbsoluteRect(view);
    if(action==WINDOW_LBUTTON_DOWN||action==WINDOW_MOUSE_MOVE){
        if(view.in(cursor.x,cursor.y)){
            for(std::size_t i=0;i<m_cst_rows.size()&&i<m_cst_buttons.size();++i){
                auto* button=m_cst_buttons[i];
                Frect r;button->GetAbsoluteRect(r);
                if(button->IsShown()&&r.in(cursor.x,cursor.y)){
                    // Hover must not interrupt text editing. Click retains
                    // existing action/field logic, never bypasses lobby checks.
                    if(action==WINDOW_LBUTTON_DOWN){
                        SelectBtn(static_cast<int>(i));CstClick();return true;
                    }
                    if(m_cst_edit<0&&m_selected_btn!=static_cast<int>(i))
                        SelectBtn(static_cast<int>(i));
                    break;
                }
            }
        }
        if(action==WINDOW_LBUTTON_DOWN)return true;
    }
    return false; // native scrolling and other UI handling
}
#endif
