// Included inside the setup window's anonymous namespace, after refresh().
// Worker accesses only a copied list; no Win32 controls on the worker thread.
HWND browser_list=nullptr;
std::vector<std::string> browser_ips;
std::vector<cst_browser::Result> browser_rows;
std::future<std::vector<cst_browser::Result>> browser_pending;
std::string browser_selected;
ULONGLONG browser_checked=0;
fs::path browser_path(){return root/L"cst_profiles"/L"server_browser.txt";}
void browser_load(){
    browser_ips={"127.0.0.1"};
    std::error_code ec;
    auto size=fs::file_size(browser_path(),ec);
    if(ec||size>1024)return;
    std::ifstream in(browser_path());std::string line;
    while(browser_ips.size()<cst_browser::max_addresses&&std::getline(in,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(cst_coop_menu::ipv4(line)&&std::find(browser_ips.begin(),browser_ips.end(),line)==browser_ips.end())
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
    browser_checked=0;browser_rows.clear();browser_selected.clear();
    SendMessageW(browser_list,LB_RESETCONTENT,0,0);
    SendMessageW(browser_list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Checking saved addresses..."));
    auto ips=browser_ips;
    browser_pending=std::async(std::launch::async,[ips=std::move(ips)]{
        std::vector<cst_browser::Result> rows;
        for(const auto& ip:ips)rows.push_back(cst_browser::query(ip));
        return rows;
    });
}
void browser_tick(){
    if(!browser_pending.valid()||browser_pending.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return;
    browser_rows=browser_pending.get();browser_checked=GetTickCount64();
    SendMessageW(browser_list,LB_RESETCONTENT,0,0);
    unsigned width=500;
    for(const auto& row:browser_rows){
        std::wstring text=wide(row.ip)+L" | ";
        if(!row.reachable)text+=L"No compatible status response";
        else{
            const auto& v=row.info;
            text+=wide(v.campaign=="-"?v.host:v.campaign)+L" | "+wide(v.map)+L" | "+
              std::to_wstring(v.players)+L"/"+std::to_wstring(v.slots)+L" | "+
              std::to_wstring(row.ms)+L" ms | "+wide(v.build);
            if(!v.compatible())text+=L" | version mismatch";
            else if(v.disk!="ok")text+=L" | disk fault";
            else if(v.players>=v.slots)text+=L" | full";
            else text+=L" | "+wide(v.phase);
            text+=L" | save "+std::to_wstring(v.checkpoint);
        }
        width=(std::max)(width,static_cast<unsigned>(text.size()*10));
        SendMessageW(browser_list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(text.c_str()));
    }
    SendMessageW(browser_list,LB_SETHORIZONTALEXTENT,width,0);
}
void browser_add(){
    if(browser_pending.valid())return;
    const auto ip=ascii(get(address));
    if(!cst_coop_menu::ipv4(ip)){message(L"Enter a valid IPv4 address first.");return;}
    if(std::find(browser_ips.begin(),browser_ips.end(),ip)!=browser_ips.end()){browser_refresh();return;}
    if(browser_ips.size()>=cst_browser::max_addresses){message(L"Server list limit: 8 addresses.");return;}
    if(MessageBoxW(window,L"Add this known server address? Query only your trusted LAN or VPN.",
        L"CST",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
    browser_ips.push_back(ip);browser_save();browser_refresh();
}
void browser_remove(){
    if(browser_pending.valid())return;
    const auto n=SendMessageW(browser_list,LB_GETCURSEL,0,0);
    if(n==LB_ERR||static_cast<size_t>(n)>=browser_rows.size())return;
    const auto ip=browser_rows[n].ip;
    if(ip=="127.0.0.1"){message(L"Loopback is always checked.");return;}
    browser_ips.erase(std::remove(browser_ips.begin(),browser_ips.end(),ip),browser_ips.end());
    browser_save();browser_refresh();
}
void browser_select(){
    const auto n=SendMessageW(browser_list,LB_GETCURSEL,0,0);
    if(n==LB_ERR||static_cast<size_t>(n)>=browser_rows.size())return;
    const auto& r=browser_rows[n];
    if(!r.reachable||!r.info.available()){message(L"Server status unavailable, full, incompatible or disk fault.");return;}
    SendMessageW(mode,CB_SETCURSEL,static_cast<WPARAM>(Mode::Join),0);
    refresh();
    SetWindowTextW(address,wide(r.ip).c_str());browser_selected=r.ip;
    message(L"Server selected. Enter your own name and press Start. Connection is not reserved.");
}
bool browser_join_ok(const std::string& ip){
    if(browser_selected.empty()||browser_selected!=ip)return true; // manual direct IP
    if(!browser_checked||GetTickCount64()-browser_checked>15000){
        message(L"Server status is stale. Refresh servers and select again.");return false;
    }
    for(const auto& r:browser_rows)if(r.ip==ip&&r.reachable&&r.info.available())return true;
    message(L"Server unavailable. Refresh servers.");return false;
}
