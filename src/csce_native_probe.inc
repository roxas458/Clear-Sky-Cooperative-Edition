// Separate helper mode, stdout is an anonymous pipe owned by the game.
// No file output, no JOIN, no automatic network discovery.
int native_probe(int argc,wchar_t** argv){
    if(argc<3||argc>10)return 2;
    std::vector<std::string> ips;std::string output;
    for(int i=2;i<argc;++i){
        auto ip=ascii(argv[i]);
        if(!csce_coop_menu::ipv4(ip)||std::find(ips.begin(),ips.end(),ip)!=ips.end())return 2;
        ips.push_back(ip);
    }
    for(const auto& ip:ips){
        const auto r=csce_browser::query(ip);unsigned code=5;
        switch(r.state()){
        case csce_browser::JoinState::Ready:code=0;break;
        case csce_browser::JoinState::InvalidAddress:return 2;
        case csce_browser::JoinState::NoConnection:code=5;break;
        case csce_browser::JoinState::NoProtocol:code=6;break;
        case csce_browser::JoinState::Incompatible:code=7;break;
        case csce_browser::JoinState::Full:code=8;break;
        case csce_browser::JoinState::DiskFault:code=9;break;
        }
        output+="PROBE "+ip+" "+std::to_string(code)+" "+std::to_string(r.ms);
        if(r.reachable)output+=" "+csce_browser::encode(r.info);
        output+='\n';
    }
    if(output.size()>4096)return 1;
    DWORD wrote=0;const HANDLE pipe=GetStdHandle(STD_OUTPUT_HANDLE);
    return pipe&&pipe!=INVALID_HANDLE_VALUE&&WriteFile(pipe,output.data(),static_cast<DWORD>(output.size()),&wrote,nullptr)&&wrote==output.size()?0:1;
}
