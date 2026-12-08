"""CST 0.16.4: opt-in isolated LAN profiles, remote NPC reconciliation, readiness."""
from pathlib import Path

def edit(path, old, new):
    p=Path(path)
    text=p.read_text(encoding="utf-8")
    if text.count(old)!=1:
        raise RuntimeError(f"{path}: expected exactly one anchor {old[:100]!r}")
    p.write_text(text.replace(old,new,1),encoding="utf-8")

worker="src/cst_launcher.cpp"
gui="src/cst_gui.cpp"
hook=Path("upstream/src/xrGame/cst_engine_hook.hpp")

# Keep the original local two-client and normal profiles independent.
edit(worker,'if(role!="host" && role!="guest")',
    'if(role!="host" && role!="guest" && role!="lan_host" && role!="lan_guest")')
edit(worker,"bool party_travel=false;","bool party_travel=false, isolated_lan=false;")
edit(worker,'if(arg==L"--party-travel") party_travel=true;',
    'if(arg==L"--isolated-lan") isolated_lan=true;\n            else if(arg==L"--party-travel") party_travel=true;')
edit(worker,"        if(no_world)world=false;",'''        if(no_world)world=false;
        if(isolated_lan&&(local||single))
            throw std::runtime_error("LAN и локальные профили несовместимы");
        if(isolated_lan&&(life_sync||health_sync||host_idle||busy_sync||zone_reconcile||doors||inventory_lab||living))
            throw std::runtime_error("Этот эксперимент пока доступен только на одном компьютере");''')
for flag in ("zone_reconcile","native_npc","interactions"):
    # Zone remains local-only, even on an isolated LAN profile.
    if flag!="zone_reconcile":
        edit(worker,f"if({flag}&&!local)throw",f"if({flag}&&!local&&!isolated_lan)throw")
edit(worker,"if(world && !local)","if(world && !local && !isolated_lan)")
edit(worker,"if(prepare && !local)","if(prepare && !local && !isolated_lan)")
edit(worker,'auto lock_dir=root/L"cst_profiles"/(local?role:L"normal");',
    '''const std::wstring profile_role=isolated_lan?std::wstring(L"lan_")+role:role;
        auto lock_dir=root/L"cst_profiles"/((local||isolated_lan)?profile_role:L"normal");''')
edit(worker,"        if(local) {","        if(local||isolated_lan) {")
edit(worker,'auto filename=std::wstring(L"cst_")+role+L".ltx";',
    'auto filename=std::wstring(L"cst_")+profile_role+L".ltx";')
edit(worker,'profile_config(read(root/L"fsgame.ltx"),host?"host":"guest")',
    'profile_config(read(root/L"fsgame.ltx"),isolated_lan?(host?"lan_host":"lan_guest"):(host?"host":"guest"))')
edit(worker,'if(prepare) return 0;', '''if(prepare) return 0;
        // The isolated LAN switch changes the filesystem profile, not the
        // destination. --local alone still requires loopback.''')

# Verify TCP listener before launching a game, without joining a session.
edit(gui,"#include <windows.h>", "#include <winsock2.h>\n#include <ws2tcpip.h>\n#include <windows.h>")
edit(gui,"bool start_server(const std::wstring& bind,const std::wstring& owner){",'''bool tcp_ready(const std::wstring& address,DWORD timeout_ms){
    WSADATA data{};
    if(WSAStartup(MAKEWORD(2,2),&data)!=0)return false;
    bool ok=false;
    SOCKET s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(s!=INVALID_SOCKET){
        sockaddr_in dest{};dest.sin_family=AF_INET;dest.sin_port=htons(27040);
        u_long nonblocking=1;
        if(InetPtonW(AF_INET,address.c_str(),&dest.sin_addr)==1&&ioctlsocket(s,FIONBIO,&nonblocking)==0){
            if(connect(s,reinterpret_cast<sockaddr*>(&dest),sizeof(dest))==0)ok=true;
            else if(WSAGetLastError()==WSAEWOULDBLOCK){
                fd_set w,e;FD_ZERO(&w);FD_ZERO(&e);FD_SET(s,&w);FD_SET(s,&e);
                timeval tv{long(timeout_ms/1000),long(timeout_ms%1000)*1000};
                if(select(0,nullptr,&w,&e,&tv)>0&&FD_ISSET(s,&w)&&!FD_ISSET(s,&e)){
                    int err=0,len=sizeof(err);
                    ok=getsockopt(s,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&err),&len)==0&&err==0;
                }
            }
        }
        closesocket(s);
    }
    WSACleanup();return ok;
}
bool start_server(const std::wstring& bind,const std::wstring& owner){''')
edit(gui,"    if(server){server_ip=bind;server_name=owner;}\n    return server!=nullptr;",
    '''    if(!server)return false;
    server_ip=bind;server_name=owner;
    for(unsigned attempt=0;attempt<20&&active(server);++attempt){
        if(tcp_ready(bind,100)&&active(server))return true;
        WaitForSingleObject(server,50);
    }
    message(L"Сервер не открыл TCP-порт 27040. Проверьте адрес Radmin и окно сервера.");
    if(active(server))TerminateProcess(server,1);
    WaitForSingleObject(server,1000);CloseHandle(server);server=nullptr;
    return false;''')
edit(gui,"std::wstring options(bool local){","std::wstring options(bool local,bool isolated_lan){")
edit(gui,'    std::wstring s=local?L" --local":L"";',
    '    std::wstring s=local?L" --local":isolated_lan?L" --isolated-lan":L"";')
for flag in ("world","interact","native_npc"):
    edit(gui,f"    if(local&&checked({flag}))",f"    if((local||isolated_lan)&&checked({flag}))")
edit(gui,"    if(local&&!checked(world))","    if((local||isolated_lan)&&!checked(world))")
edit(gui,"const std::wstring& player,bool local){","const std::wstring& player,bool local,bool isolated_lan=false){")
edit(gui,"player+options(local)","player+options(local,isolated_lan)")
edit(gui,"int m=selected();bool local=m==2;bool multi=m<=2;",
    "int m=selected();bool local=m==2;bool isolated_lan=m==5||m==6;bool multi=m<=2||isolated_lan;")
edit(gui,"EnableWindow(name,m==0||m==1||m==4);EnableWindow(ip,m==0||m==1||m==4);",
    "EnableWindow(name,m==0||m==1||m==4||isolated_lan);EnableWindow(ip,m==0||m==1||m==4||isolated_lan);")
edit(gui,"for(HWND w:{world,npc,inv,interact,doors,native_npc,idle,health,life,busy,zone})EnableWindow(w,local);",
    '''for(HWND w:{world,interact,native_npc})EnableWindow(w,local||isolated_lan);
    for(HWND w:{npc,inv,doors,idle,health,life,busy,zone})EnableWindow(w,local);''')
edit(gui,'else if(m==1)SetWindowTextW(name,L"Guest");',
    'else if(m==1||m==6)SetWindowTextW(name,L"Guest");')
edit(gui,"int m=selected();auto player=get(name),address=get(ip);",
    '''int m=selected();auto player=get(name),address=get(ip);
    const bool isolated_lan=m==5||m==6;
    if(m==5)m=0;else if(m==6)m=1;''')
edit(gui,'    if(launch(m==0?L"host":L"guest",address,player,false))',
    '''    if(m==1&&!tcp_ready(address,800)){
        message(L"Нет соединения с TCP 27040. Проверьте IP хоста, Radmin и запущен ли сервер.");
        return;
    }
    if(launch(m==0?L"host":L"guest",address,player,false,isolated_lan))''')
edit(gui,'L"Только сервер"})','L"Только сервер",L"Создать LAN-тест (отдельный профиль)",L"Подключиться к LAN-тесту (отдельный профиль)"})')
edit("CMakeLists.txt","target_link_libraries(cst_gui PRIVATE user32 gdi32 shell32)",
    "target_link_libraries(cst_gui PRIVATE user32 gdi32 shell32 ws2_32)")

for path in ("CMakeLists.txt","src/server.cpp",worker,gui,hook,*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire")
]):
    edit(path,"0.16.3","0.16.4")
# Versioned copy of checkpoint test, leaving the historical test intact.
p=Path("ci/checkpoint_test.py")
Path("tests/checkpoint_test.py").write_text(p.read_text(encoding="utf-8").replace('b"0.16.3"','b"0.16.4"'),encoding="utf-8")
p=Path("ci/launcher_ru_test.py")
s=p.read_text(encoding="utf-8").replace('"Только сервер")):', '"Только сервер","Создать LAN-тест (отдельный профиль)","Подключиться к LAN-тесту (отдельный профиль)")):')
anchor='    u.SendMessageW(mode,0x14e,3,0)'
assert s.count(anchor)==1
s=s.replace(anchor,'''    for m in (5,6):
        u.SendMessageW(mode,0x14e,m,0)
        u.SendMessageW(window,0x111,100+(1<<16),mode)
        # World/interaction/native position available, high-risk options local only.
        for code in (104,107,109,115):
            assert u.IsWindowEnabled(u.GetDlgItem(window,code)),(m,code)
        for code in (105,106,108,110,111,112,113,114):
            assert not u.IsWindowEnabled(u.GetDlgItem(window,code)),(m,code)
'''+anchor)
Path("tests/launcher_ru_test.py").write_text(s.replace("all five modes","all seven modes"),encoding="utf-8")
readme=Path("ci-runtime/CST_0.16.3_README.txt")
out=readme.with_name("CST_0.16.4_README.txt")
out.write_text(readme.read_text(encoding="utf-8").replace("0.16.3 - Campaign Checkpoints","0.16.4 - Isolated LAN tests",1)+"""

0.16.4 introduces two separate LAN test modes for a trusted private network.
Both use the host's Radmin IPv4 address, not loopback. LAN saves/logs are
isolated under cst_profiles/lan_host or lan_guest and original fsgame.ltx
is unchanged. LAN mode allows clock/weather, read-only interaction telemetry,
and the experimental native NPC position/path reconciliation option. Other
native mutation experiments remain local-only. Native NPC option is off
by default. Set matching options on both PCs and use a matching save copy.
The launcher checks TCP listener readiness, not game/protocol compatibility.
Checkpoint transfer remains an explicit operation; never load saves from
untrusted participants. No authentication or encryption is provided.
""",encoding="utf-8")
readme.unlink()
quick=Path("ci-runtime/CST_README.txt")
quick.write_text(quick.read_text(encoding="utf-8").replace("0.16.3","0.16.4")+"""

Для Radmin: выберите новые режимы «Создать LAN-тест (отдельный профиль)»
и «Подключиться к LAN-тесту (отдельный профиль)». Оба указывают IPv4 хоста
из закрытой сети Radmin. Используются cst_profiles/lan_host и lan_guest,
поэтому старые сохранения автоматически не появятся. Скопируйте подходящее
резервное сохранение в savedgames нужного профиля или начните тестовую игру.
Не включайте изменение NPC при первом подключении. Затем отдельно проверьте
галочку «Позиции игровых NPC вместо копий». Проверка TCP не доказывает
совместимость версий; на всех ПК требуется одинаковая сборка.
""",encoding="utf-8")
print("CST 0.16.4 LAN profiles and readiness overlay applied")
