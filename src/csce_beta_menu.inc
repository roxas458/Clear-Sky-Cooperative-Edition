// Included after csce_browser_menu.inc; no background access to controls.
std::future<csce_browser::Result> beta_pending;
csce_browser::Result beta_result;
bool beta_has_result=false;
std::string beta_address;
void beta_probe(const std::string& ip){
    if(beta_pending.valid()){message(L"Connection check already in progress.");return;}
    if(!csce_coop_menu::ipv4(ip)){message(L"Invalid IPv4 address.");return;}
    beta_address=ip;beta_has_result=false;
    message(L"Checking server compatibility (no JOIN)...");
    beta_pending=std::async(std::launch::async,[ip]{return csce_browser::query(ip);});
}
void beta_show(const csce_browser::Result& r){
    using csce_browser::JoinState;
    std::wstring text;
    switch(r.state()){
    case JoinState::Ready:
        text=L"Compatible server | "+std::to_wstring(r.ms)+L" ms | "+
            std::to_wstring(r.info.players)+L"/"+std::to_wstring(r.info.slots)+
            L". Press Start to join. Slot not reserved.";break;
    case JoinState::InvalidAddress:text=L"Invalid IPv4 address.";break;
    case JoinState::NoConnection:text=L"No TCP connection. Check host, port 27040 and private network.";break;
    case JoinState::NoProtocol:text=L"TCP connected, but no valid CST SERVERINFO reply.";break;
    case JoinState::Incompatible:text=L"Version mismatch. Server: "+wide(r.info.build)+L"; client: "+wide(csce_browser::version);break;
    case JoinState::DiskFault:text=L"Server persistence fault. Ask the host to check the console.";break;
    case JoinState::Full:text=L"Server full. No slot reserved.";break;
    }
    message(text.c_str());
}
void beta_tick(){
    if(!beta_pending.valid()||beta_pending.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return;
    try{beta_result=beta_pending.get();beta_has_result=true;
        if(ascii(get(address))==beta_address&&selected()==Mode::Join)beta_show(beta_result);
    }catch(...){beta_has_result=false;message(L"Connection check failed.");}
}
bool beta_join_ok(const std::string& ip){
    if(beta_pending.valid()){message(L"Connection check already in progress.");return false;}
    if(beta_has_result&&beta_result.ip==ip&&beta_result.reachable&&
       std::chrono::steady_clock::now()-beta_result.checked<=std::chrono::seconds(15)){
        beta_show(beta_result);return beta_result.state()==csce_browser::JoinState::Ready;
    }
    // A fresh explicit browser selection can supply the same evidence.
    for(const auto& row:browser_rows)if(row.ip==ip&&browser_fresh(row)){
        beta_show(row);return row.state()==csce_browser::JoinState::Ready;
    }
    beta_probe(ip);return false;
}
