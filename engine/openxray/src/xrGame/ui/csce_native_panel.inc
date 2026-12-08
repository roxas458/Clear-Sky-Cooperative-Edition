// Clear Sky native cooperative menu. Keep the original XML scroll view,
// magnifier, background, font, layout and wheel sounds. No custom cards.
#ifdef _WIN32
bool CUIMMShniaga::CstPanelOpen(){
    // Returning false deliberately selects the native scroll-list path
    // in CstPage. Do not resize/reparent original menu widgets.
    m_view->Show(true);m_view->Enable(true);
    if(!m_buttons.empty()&&m_buttons.front()){
        m_cst_native_row_size=m_buttons.front()->GetWndSize();
        m_cst_native_row_color=m_buttons.front()->GetTextColor();
        for(auto* item:m_cst_buttons)item->SetFont(m_buttons.front()->GetFont());
    }else if(!m_cst_buttons.empty()&&m_cst_native_row_size.y<=0.f){
        m_cst_native_row_size=m_cst_buttons.front()->GetWndSize();
        m_cst_native_row_color=m_cst_buttons.front()->GetTextColor();
    }
    if(!std::isfinite(m_cst_native_row_size.y)||m_cst_native_row_size.y<12.f)
        m_cst_native_row_size.y=24.f;
    if(!m_cst_native_active){
        m_cst_native_active=true;
        m_cst_native_old_shniaga=m_shniaga->IsShown();
    }
    // The rotating native magnifier is not sized for arbitrary CST pages.
    // Leave the original background/music, but don't draw it over the text.
    m_shniaga->Show(false);
    m_sound->whell_Stop();
    m_flags.set(fl_MovingStoped,TRUE);
    if(auto* parent=GetParent();parent&&!parent->GetKeyboardCapturer()){
        parent->SetKeyboardCapture(this,true);
        m_cst_native_capture=true;
    }
    for(auto* item:m_cst_buttons){
        item->SetAutoDelete(false);
        item->SetWndSize(Fvector2().set(m_view->GetDesiredChildWidth(),m_cst_native_row_size.y));
        item->SetTextComplexMode(false);
        item->SetVTextAlignment(valCenter);
        item->EnableHeading(false);
        item->TextureOff();
        item->SetTextAlignment(CGameFont::alCenter);
        item->SetTextOffset(0,0);
        item->SetTextColor(m_cst_native_row_color);
        item->SetEllipsis(true);
        item->Show(true);
    }
    return false;
}
void CUIMMShniaga::CstPanelClose(){
    if(m_cst_native_active){
        m_shniaga->Show(m_cst_native_old_shniaga);
        m_cst_native_active=false;
    }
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
    csce_shutdown::write("CST menu quiesce begin");
    CstRoomStop();CstStopProbe();
    CstPanelClose();
    m_cst_edit=-1;m_cst_start=false;m_cst_abandoned=true;
    m_view->Clear();
    m_selected=nullptr;m_selected_btn=-1;m_page=epi_none;
    Show(false);Enable(false);
    csce_shutdown::write("CST menu quiesce complete");
}
void CUIMMShniaga::CstPanelLayout(){}
void CUIMMShniaga::CstPanelRefresh(){
    if(m_page!=epi_cst)return;
    for(std::size_t i=0;i<m_cst_rows.size()&&i<m_cst_buttons.size();++i){
        auto* item=m_cst_buttons[i];
        const auto* text=item->GetText();
        std::string label=text?text:"";
        if(label.compare(0,2,"> ")==0)label.erase(0,2);
        const bool selected=m_selected_btn==static_cast<int>(i);
        if(selected)label="> "+label;
        if(!text||label!=text)item->SetText(label.c_str());
        item->SetTextColor(m_cst_native_row_color);
    }
}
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
