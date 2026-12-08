// Read-only campaign candidates and explicit saved endpoint management.
static std::filesystem::path cst_native_root(){
    std::vector<wchar_t> path(32768);
    const auto n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    if(!n||n>=path.size())return {};
    return std::filesystem::path(std::wstring(path.data(),n)).parent_path().parent_path();
}
static std::string cst_native_new_campaign(){
    const auto root=cst_native_root();if(root.empty())return {};
    return csce_native::suggest_campaign([&](const std::string& id){
        const auto path=root/L"cst_campaigns"/(L"campaign_"+std::wstring(id.begin(),id.end()));
        if(GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES)return false;
        const auto error=GetLastError();
        return error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND;
    });
}
static std::vector<std::string> cst_native_campaigns(){
    namespace fs=std::filesystem;std::vector<std::string> result;
    const auto root=cst_native_root();if(root.empty())return result;
    std::error_code ec;fs::directory_iterator it(root/L"cst_campaigns",ec),end;
    unsigned inspected=0;
    for(;!ec&&it!=end&&inspected<1024&&result.size()<256;it.increment(ec),++inspected){
        std::error_code item_ec;const auto& entry=*it;
        if(entry.is_symlink(item_ec)||item_ec||!entry.is_directory(item_ec)||item_ec)continue;
        const auto w=entry.path().filename().wstring();std::string key;
        if(w.rfind(L"campaign_",0)!=0)continue;
        for(auto c:w.substr(9)){if(c>127){key.clear();break;}key+=static_cast<char>(c);}
        if(!csce_native::campaign_ok(key))continue;
        const auto record=entry.path()/L"campaign.cst";
        if(fs::is_symlink(record,item_ec)||item_ec||!fs::is_regular_file(record,item_ec)||item_ec)continue;
        if(fs::file_size(record,item_ec)>65536||item_ec)continue;
        result.push_back(key);
    }
    std::sort(result.begin(),result.end());return result;
}
static bool cst_native_servers(std::vector<std::string>& out){
    namespace fs=std::filesystem;out={"127.0.0.1"};
    const auto root=cst_native_root();if(root.empty())return false;
    const auto path=root/L"cst_profiles"/L"server_browser.txt";std::error_code ec;
    if(!fs::exists(path,ec))return !ec;
    if(fs::is_symlink(path,ec)||ec||!fs::is_regular_file(path,ec)||ec||fs::file_size(path,ec)>1024||ec)return false;
    std::ifstream in(path);if(!in)return false;
    std::string line;
    while(out.size()<8&&std::getline(in,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(csce_native::ipv4(line)&&std::find(out.begin(),out.end(),line)==out.end())out.push_back(line);
    }
    return !in.bad();
}
static bool cst_native_save_servers(const std::vector<std::string>& entries){
    namespace fs=std::filesystem;const auto root=cst_native_root();if(root.empty())return false;
    const auto path=root/L"cst_profiles"/L"server_browser.txt";
    std::error_code ec;fs::create_directories(path.parent_path(),ec);if(ec)return false;
    auto tmp=path;tmp+=L".native.tmp";
    {std::ofstream out(tmp,std::ios::trunc);if(!out)return false;for(const auto& ip:entries)out<<ip<<'\n';if(!out.flush())return false;}
    if(MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    fs::remove(tmp,ec);return false;
}
static std::string cst_native_paste(){
    if(!SDL_HasClipboardText())return {};
    char* raw=SDL_GetClipboardText();if(!raw)return {};
    struct Free{char* p;~Free(){SDL_free(p);}} free{raw};
    std::string value;
    for(std::size_t i=0;i<49;++i){
        const unsigned char ch=static_cast<unsigned char>(raw[i]);
        if(!ch)return value;
        if(ch>127)return {};
        value+=static_cast<char>(ch);
    }
    return {};
}
