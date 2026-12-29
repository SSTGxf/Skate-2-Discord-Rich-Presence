#define NOMINMAX
#include "skate.hpp"
#include <tlhelp32.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <chrono>
#include <memory>
#ifdef SOCIAL
#define DISCORDPP_IMPLEMENTATION
#include <discordpp.h>
#endif
namespace fs = std::filesystem;
using namespace std;
constexpr unsigned long long app = 1587514582119882785ULL;
struct Handle {
    HANDLE h;
    ~Handle(){ if(h && h!=INVALID_HANDLE_VALUE) CloseHandle(h); }
};
unsigned snapshot(DWORD pid) {
    Handle m{OpenFileMappingW(FILE_MAP_READ,FALSE,skate::name(pid).c_str())};
    if(!m.h) return 0;
    auto p=static_cast<unsigned*>(MapViewOfFile(m.h,FILE_MAP_READ,0,0,4));
    if(!p) return 0;
    unsigned v=atomic_ref<unsigned>(*p).load();
    UnmapViewOfFile(p);
    return v;
}
string describe(unsigned v,unsigned fallback) {
    const char* phases[]={"Skate 2 Recomp","Main Menu","Loading","Skating","Paused"};
    unsigned p=v&255,m=(v>>8)&255,r=(v>>16)&255;
    string s=phases[p<=4?p:0];
    if(p==3||p==4) {
        if(m==1) s+=" - Free Skate";
        if(m==2) s+=" - Career";
    }
    if(!r) r=fallback;
    if(r==1) s+=" | DX11";
    if(r==2) s+=" | DX12";
    return s;
}
unsigned renderer(const string& text) {
    if(text.find("GPU plugin 'xenos': graphics backend 'd3d11'")!=string::npos) return 1;
    if(text.find("GPU plugin 'xenos': graphics backend 'd3d12'")!=string::npos) return 2;
    return 0;
}
uint64_t ticks(FILETIME t){ return (uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime; }
unsigned detect(fs::path dir,uint64_t birth) {
    // Only use a log created during this startup. Recycled logs may be stale.
    WIN32_FIND_DATAW info{};
    HANDLE search=FindFirstFileW((dir/L"logs/skate2*.log").c_str(),&info);
    if(search==INVALID_HANDLE_VALUE) return 0;
    unsigned result=0;
    do {
        auto t=ticks(info.ftCreationTime);
        if(t<birth || t-birth>300000000ULL) continue;
        ifstream in(dir/L"logs"/info.cFileName,ios::binary);
        string data(131072,0);
        in.read(data.data(),data.size());
        unsigned r=renderer(data);
        if(r && result && r!=result){result=0;break;}
        if(r) result=r;
    } while(FindNextFileW(search,&info));
    FindClose(search);
    return result;
}
#ifdef SOCIAL
struct Discord {
    discordpp::Client client;
    Discord(){client.SetApplicationId(app);}
    void pump(){discordpp::RunCallbacks();}
    bool send(DWORD,string s,uint64_t start,bool art){
        discordpp::Activity a;
        a.SetType(discordpp::ActivityTypes::Playing);
        a.SetName("Skate 2 Recomp");
        a.SetDetails(s);
        discordpp::ActivityTimestamps ts;
        ts.SetStart(start);
        a.SetTimestamps(ts);
        if(art){discordpp::ActivityAssets assets; assets.SetLargeImage("skate2"); a.SetAssets(assets);}
        client.UpdateRichPresence(a,[](discordpp::ClientResult r){
            cout<<(r.Successful()?"Discord acknowledged":"Discord unavailable")<<endl;
        });
        return true;
    }
    ~Discord(){client.ClearRichPresence();pump();}
};
#else
struct Discord {
    HANDLE pipe=INVALID_HANDLE_VALUE;
    unsigned nonce=0;
    bool active=false;
    void reset(){
        if(pipe!=INVALID_HANDLE_VALUE) CloseHandle(pipe);
        pipe=INVALID_HANDLE_VALUE;
        active=false;
    }
    bool writeFrame(DWORD op,const string& s){
        DWORD header[]={op,DWORD(s.size())},n;
        string buf(reinterpret_cast<char*>(header),8);
        buf+=s;
        return WriteFile(pipe,buf.data(),DWORD(buf.size()),&n,nullptr)&&n==buf.size();
    }
    string pending;
    void pump(){
        if(pipe==INVALID_HANDLE_VALUE) return;
        DWORD size=0;
        if(!PeekNamedPipe(pipe,nullptr,0,nullptr,&size,nullptr)){reset();return;}
        if(!size) return;
        char buf[8192];
        DWORD n=0;
        if(!ReadFile(pipe,buf,min<DWORD>(size,sizeof buf),&n,nullptr)){reset();return;}
        pending.append(buf,n);
        while(pending.size()>=8){
            DWORD h[2]; memcpy(h,pending.data(),8);
            if(h[1]>1048576 || h[0]==2){reset();return;}
            if(pending.size()<8+h[1]) return;
            string body=pending.substr(8,h[1]);
            pending.erase(0,8+h[1]);
            if(h[0]==3 && !writeFrame(4,body)){reset();return;}
            if(h[0]==1){
                if(body.find("\"ERROR\"")!=string::npos){cerr<<"Discord rejected activity\n"; reset();return;}
                if(body.find("\"READY\"")!=string::npos) active=true;
                if(body.find("\"SET_ACTIVITY\"")!=string::npos) cout<<"Discord acknowledged"<<endl;
            }
        }
    }
    bool publish(string data){
        return writeFrame(1,R"({"cmd":"SET_ACTIVITY","args":{"pid":)"+to_string(GetCurrentProcessId())+
            R"(,"activity":)"+data+R"(},"nonce":")"+to_string(++nonce)+"\"}");
    }
    bool send(DWORD,string s,uint64_t start,bool art){
        if(pipe==INVALID_HANDLE_VALUE){
            pending.clear();
            for(int i=0;i<10 && pipe==INVALID_HANDLE_VALUE;++i)
                pipe=CreateFileW((L"\\\\.\\pipe\\discord-ipc-"+to_wstring(i)).c_str(),
                   GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION,nullptr);
            if(pipe==INVALID_HANDLE_VALUE) return false;
            if(!writeFrame(0,R"({"v":1,"client_id":")"+to_string(app)+"\"}")){reset();return false;}
            for(int i=0;i<40&&!active;++i){Sleep(25);pump();}
            if(!active){reset();return false;}
        }
        // All text comes from the fixed vocabulary in describe().
        if(!publish(R"({"details":")"+s+R"(","timestamps":{"start":)"+to_string(start)+"}"+
            (art?R"(,"assets":{"large_image":"skate2"})":"")+"}")){reset();return false;}
        return true;
    }
    ~Discord(){if(active) publish("null");reset();}
};
#endif

atomic_bool done=false;
BOOL WINAPI stop(DWORD){done=true;return TRUE;}
wstring ini;
bool setting(const wchar_t* key,int def){
    return GetPrivateProfileIntW(L"Discord",key,def,ini.c_str())!=0;
}
void session(DWORD pid,bool probe){
    Handle process{OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid)};
    wchar_t path[32768]; DWORD size=size_t(32768);
    FILETIME birth,x,y,z;
    if(!process.h || !QueryFullProcessImageNameW(process.h,0,path,&size) ||
       !GetProcessTimes(process.h,&birth,&x,&y,&z)) return;
    auto dir=fs::path(path).parent_path();
    if(!fs::exists(dir/L"rexruntime.dll")) return;
    auto start=ticks(birth)/10000000-11644473600ULL;
    unsigned dx=0;
    unique_ptr<Discord> client;
    string last;
    uint64_t next=0,refresh=0;
    for(int i=0;!done && WaitForSingleObject(process.h,0)==WAIT_TIMEOUT;++i){
        if(i%4==0){
            if(!setting(L"Enabled",1)){
                client.reset();last.clear();next=0;
                if(probe) return;
            } else {
                if(!dx && (i<40||i%120==0)) dx=detect(dir,ticks(birth));
                auto s=describe(snapshot(pid),dx);
                if(probe){cout<<s<<endl;return;}
                if(!client) client=make_unique<Discord>();
                auto now=GetTickCount64();
                if(now>=next && (s!=last||now>=refresh)){
                    cout<<s<<endl;
                    bool ok=client->send(pid,s,start,setting(L"Artwork",0));
                    if(ok) last=s;
                    next=now+(ok?5000:10000);
                    refresh=now+(ok?30000:10000);
                }
            }
        }
        if(client) client->pump();
        if(WaitForSingleObject(process.h,250)!=WAIT_TIMEOUT) break;
    }
}
int wmain(int argc,wchar_t** argv) try {
    wstring arg=argc>1?argv[1]:L"";
    if(arg==L"--test"){
        using namespace skate;
        Publisher pub;
        pub.update(Phase::paused,Mode::career,Renderer::dx12);
        if(describe(snapshot(GetCurrentProcessId()),1)!="Paused - Career | DX12") return 1;
        if(describe(259,1)!="Skating - Free Skate | DX11" || describe(513,0)!="Main Menu" ||
           describe(2,0)!="Loading" || renderer("render_target_path_d3d12") ||
           renderer("GPU plugin 'xenos': graphics backend 'd3d11'")!=1 ||
           renderer("GPU plugin 'xenos': graphics backend 'd3d12'")!=2) return 2;
        cout<<"State bridge and renderer tests passed\n";return 0;
    }
    if(arg==L"--log"&&argc==3){
        ifstream in(fs::path(argv[2]),ios::binary);
        string data(131072,0);in.read(data.data(),data.size());
        cout<<describe(0,renderer(data))<<endl;return renderer(data)?0:1;
    }
    wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);
    ini=(fs::path(path).parent_path()/L"presence.ini").wstring();
    bool probe=arg==L"--probe";
    Handle single{CreateMutexW(nullptr,FALSE,L"Local\\SkatePresenceCompanion1")};
    if(!probe && GetLastError()==ERROR_ALREADY_EXISTS) return 0;
    SetConsoleCtrlHandler(stop,TRUE);
    cout<<"Waiting for skate2.exe. Ctrl+C to exit."<<endl;
    while(!done){
        Handle list{CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0)};
        PROCESSENTRY32W e{sizeof(e)};
        if(Process32FirstW(list.h,&e)) do {
            if(!_wcsicmp(e.szExeFile,L"skate2.exe")){session(e.th32ProcessID,probe);break;}
        }while(Process32NextW(list.h,&e));
        if(probe) break;
        Sleep(2000);
    }
    return 0;
} catch(const exception& e){cerr<<e.what()<<endl;return 3;}
