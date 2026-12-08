// Included inside the setup window's anonymous namespace, after refresh().
// Worker accesses only a copied list; no Win32 controls on the worker thread.
HWND browser_list=nullptr;
std::vector<std::string> browser_ips;
std::vector<csce_browser::Result> browser_rows;
std::future<std::vector<csce_browser::Result>> browser_pending;
std::string browser_selected;
bool browser_selection_fresh=false;
bool browser_fresh(const csce_browser::Result& r){
    return r.reachable&&std::chrono::steady_clock::now()-r.checked<=std::chrono::seconds(15);
}
fs::path browser_path(){return root/L"cst_profiles"/L"server_browser.txt";}
void browser_load(){
    browser_ips={"127.0.0.1"};
    std::error_code ec;
    auto size=fs::file_size(browser_path(),ec);
    if(ec||size>1024)return;
    std::ifstream in(browser_path());std::string line;
    while(browser_ips.size()<csce_browser::max_addresses&&std::getline(in,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(csce_coop_menu::ipv4(line)&&std::find(browser_ips.begin(),browser_ips.end(),line)==browser_ips.end())
            browser_ips.push_back(line);
    }
}
void browser_save(){
    fs::create_directories(browser_path().parent_path());
    const auto tmp=browser_path().wstring()+L".tmp";
    {std::ofstream out(fs::path(tmp),std::ios::trunc);
     for(const auto& ip:browser_ips)out<<ip<<'\n';
     if(!out||!out.flush())throw std::runtime_error("Cannot save server list");}
    if(!MoveFileExW(tmp.c_str(),browser_path().c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Cannot replace server list");
}
void browser_refresh(){
    if(browser_pending.valid())return;
    browser_selection_fresh=false;browser_rows.clear();
    SendMessageW(browser_list,LB_RESETCONTENT,0,0);
    SendMessageW(browser_list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"\u041f\u0440\u043e\u0432\u0435\u0440\u043a\u0430 \u0441\u043e\u0445\u0440\u0430\u043d\u0451\u043d\u043d\u044b\u0445 \u0430\u0434\u0440\u0435\u0441\u043e\u0432..."));
    auto ips=browser_ips;
    browser_pending=std::async(std::launch::async,[ips=std::move(ips)]{
        std::vector<csce_browser::Result> rows;
        for(const auto& ip:ips)rows.push_back(csce_browser::query(ip));
        return rows;
    });
}
void browser_tick(){
    if(!browser_pending.valid()||browser_pending.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return;
    browser_rows=browser_pending.get();
    SendMessageW(browser_list,LB_RESETCONTENT,0,0);
    unsigned width=500;
    for(const auto& row:browser_rows){
        std::wstring text=wide(row.ip)+L" | ";
        if(!row.reachable)text+=L"\u041d\u0435\u0442 \u043e\u0442\u0432\u0435\u0442\u0430 \u043e\u0442 \u0441\u043e\u0432\u043c\u0435\u0441\u0442\u0438\u043c\u043e\u0433\u043e \u0441\u0435\u0440\u0432\u0435\u0440\u0430";
        else{
            const auto& v=row.info;
            text+=wide(v.campaign=="-"?v.host:v.campaign)+L" | "+wide(v.map)+L" | "+
              std::to_wstring(v.players)+L"/"+std::to_wstring(v.slots)+L" | "+
              std::to_wstring(row.ms)+L" ms | "+wide(v.build);
            if(!v.compatible())text+=L" | \u0414\u0440\u0443\u0433\u0430\u044f \u0432\u0435\u0440\u0441\u0438\u044f";
            else if(v.disk!="ok")text+=L" | \u041e\u0448\u0438\u0431\u043a\u0430 \u0445\u0440\u0430\u043d\u0438\u043b\u0438\u0449\u0430";
            else if(v.players>=v.slots)text+=L" | \u0421\u0435\u0440\u0432\u0435\u0440 \u0437\u0430\u043f\u043e\u043b\u043d\u0435\u043d";
            else text+=L" | "+wide(v.phase);
            text+=L" | \u0421\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u0435 "+std::to_wstring(v.checkpoint);
        }
        width=(std::max)(width,static_cast<unsigned>(text.size()*10));
        SendMessageW(browser_list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(text.c_str()));
    }
    SendMessageW(browser_list,LB_SETHORIZONTALEXTENT,width,0);
}
void browser_add(){
    if(browser_pending.valid())return;
    const auto ip=ascii(get(address));
    if(!csce_coop_menu::ipv4(ip)){message(L"\u0421\u043d\u0430\u0447\u0430\u043b\u0430 \u0432\u0432\u0435\u0434\u0438\u0442\u0435 \u043a\u043e\u0440\u0440\u0435\u043a\u0442\u043d\u044b\u0439 IPv4-\u0430\u0434\u0440\u0435\u0441.");return;}
    if(std::find(browser_ips.begin(),browser_ips.end(),ip)!=browser_ips.end()){browser_refresh();return;}
    if(browser_ips.size()>=csce_browser::max_addresses){message(L"\u041b\u0438\u043c\u0438\u0442 \u0441\u043f\u0438\u0441\u043a\u0430: 8 \u0430\u0434\u0440\u0435\u0441\u043e\u0432.");return;}
    if(MessageBoxW(window,L"\u0414\u043e\u0431\u0430\u0432\u0438\u0442\u044c \u0438\u0437\u0432\u0435\u0441\u0442\u043d\u044b\u0439 \u0430\u0434\u0440\u0435\u0441 \u0441\u0435\u0440\u0432\u0435\u0440\u0430? \u0418\u0441\u043f\u043e\u043b\u044c\u0437\u0443\u0439\u0442\u0435 \u0434\u043e\u0432\u0435\u0440\u0435\u043d\u043d\u0443\u044e LAN \u0438\u043b\u0438 VPN.",
        L"CST",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
    browser_ips.push_back(ip);browser_save();browser_refresh();
}
void browser_remove(){
    if(browser_pending.valid())return;
    const auto n=SendMessageW(browser_list,LB_GETCURSEL,0,0);
    if(n==LB_ERR||static_cast<size_t>(n)>=browser_rows.size())return;
    const auto ip=browser_rows[n].ip;
    if(ip=="127.0.0.1"){message(L"\u041b\u043e\u043a\u0430\u043b\u044c\u043d\u044b\u0439 \u0430\u0434\u0440\u0435\u0441 \u043f\u0440\u043e\u0432\u0435\u0440\u044f\u0435\u0442\u0441\u044f \u0432\u0441\u0435\u0433\u0434\u0430.");return;}
    browser_ips.erase(std::remove(browser_ips.begin(),browser_ips.end(),ip),browser_ips.end());
    browser_save();browser_refresh();
}
void browser_select(){
    const auto n=SendMessageW(browser_list,LB_GETCURSEL,0,0);
    if(n==LB_ERR||static_cast<size_t>(n)>=browser_rows.size())return;
    const auto& r=browser_rows[n];
    if(!browser_fresh(r)||!r.info.available()){message(L"\u0421\u0435\u0440\u0432\u0435\u0440 \u043d\u0435\u0434\u043e\u0441\u0442\u0443\u043f\u0435\u043d, \u0437\u0430\u043f\u043e\u043b\u043d\u0435\u043d, \u0443\u0441\u0442\u0430\u0440\u0435\u043b \u0438\u043b\u0438 \u0438\u043c\u0435\u0435\u0442 \u043e\u0448\u0438\u0431\u043a\u0443 \u0445\u0440\u0430\u043d\u0438\u043b\u0438\u0449\u0430.");return;}
    SendMessageW(mode,CB_SETCURSEL,static_cast<WPARAM>(Mode::Join),0);
    refresh();
    SetWindowTextW(address,wide(r.ip).c_str());browser_selected=r.ip;browser_selection_fresh=true;
    message(L"\u0421\u0435\u0440\u0432\u0435\u0440 \u0432\u044b\u0431\u0440\u0430\u043d. \u0412\u0432\u0435\u0434\u0438\u0442\u0435 \u0441\u0432\u043e\u0451 \u0438\u043c\u044f \u0438 \u043d\u0430\u0436\u043c\u0438\u0442\u0435 \u00ab\u0417\u0430\u043f\u0443\u0441\u0442\u0438\u0442\u044c\u00bb. \u041c\u0435\u0441\u0442\u043e \u043d\u0435 \u0437\u0430\u0440\u0435\u0437\u0435\u0440\u0432\u0438\u0440\u043e\u0432\u0430\u043d\u043e.");
}
bool browser_join_ok(const std::string& ip){
    if(browser_selected.empty()||browser_selected!=ip)return true; // manual direct IP
    if(!browser_selection_fresh||browser_pending.valid()){
        message(L"\u0421\u0442\u0430\u0442\u0443\u0441 \u0443\u0441\u0442\u0430\u0440\u0435\u043b. \u041e\u0431\u043d\u043e\u0432\u0438\u0442\u0435 \u0441\u043f\u0438\u0441\u043e\u043a \u0438 \u0432\u044b\u0431\u0435\u0440\u0438\u0442\u0435 \u0441\u0435\u0440\u0432\u0435\u0440 \u0441\u043d\u043e\u0432\u0430.");return false;
    }
    for(const auto& r:browser_rows)if(r.ip==ip&&browser_fresh(r)&&r.info.available())return true;
    message(L"\u0421\u0435\u0440\u0432\u0435\u0440 \u043d\u0435\u0434\u043e\u0441\u0442\u0443\u043f\u0435\u043d \u0438\u043b\u0438 \u0441\u0442\u0430\u0442\u0443\u0441 \u0443\u0441\u0442\u0430\u0440\u0435\u043b. \u041e\u0431\u043d\u043e\u0432\u0438\u0442\u0435 \u0441\u043f\u0438\u0441\u043e\u043a.");return false;
}
