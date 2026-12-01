// 7e.motion - tiny terminal interactive installer. Not open source. (c) 2026 7edhee.
// Installs portable 7e.motion.exe + shortcuts + PATH + uninstall. `--uninstall`.
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <tlhelp32.h>
#include <objbase.h>

#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "advapi32.lib")

namespace {
namespace color {
    constexpr const char* reset="\x1b[0m"; constexpr const char* bold="\x1b[1m"; constexpr const char* dim="\x1b[2m";
    constexpr const char* accent="\x1b[38;5;141m"; constexpr const char* cyan="\x1b[38;5;81m";
    constexpr const char* green="\x1b[38;5;114m"; constexpr const char* yellow="\x1b[38;5;221m";
    constexpr const char* red="\x1b[38;5;203m"; constexpr const char* gray="\x1b[38;5;245m"; constexpr const char* faint="\x1b[38;5;240m";
}

void initTerminal() {
    HANDLE h=GetStdHandle(STD_OUTPUT_HANDLE); DWORD m=0; GetConsoleMode(h,&m);
    SetConsoleMode(h, m | ENABLE_VIRTUAL_TERMINAL_PROCESSING | ENABLE_PROCESSED_OUTPUT);
    SetConsoleOutputCP(CP_UTF8); SetConsoleTitleW(L"7e.motion - Terminal Setup");
    CONSOLE_FONT_INFOEX cf{}; cf.cbSize=sizeof(cf); cf.dwFontSize.X=0; cf.dwFontSize.Y=20; cf.FontWeight=FW_NORMAL; wcscpy_s(cf.FaceName,L"Consolas"); SetCurrentConsoleFontEx(h,FALSE,&cf);
}
void clearScreen(){ std::cout<<"\x1b[2J\x1b[3J\x1b[H"; }
void hideCursor(){ std::cout<<"\x1b[?25l"; }
void showCursor(){ std::cout<<"\x1b[?25h"; }

void drawBanner() {
    static const char* art[] = {
        "███████╗███████╗   ███╗   ███╗ ██████╗ ████████╗██╗ ██████╗ ███╗   ██╗",
        "╚════██║██╔════╝   ████╗ ████║██╔═══██╗╚══██╔══╝██║██╔═══██╗████╗  ██║",
        "    ██╔╝█████╗     ██╔████╔██║██║   ██║   ██║   ██║██║   ██║██╔██╗ ██║",
        "   ██╔╝ ██╔══╝     ██║╚██╔╝██║██║   ██║   ██║   ██║██║   ██║██║╚██╗██║",
        "   ██║  ███████╗██╗██║ ╚═╝ ██║╚██████╔╝   ██║   ██║╚██████╔╝██║ ╚████║",
        "   ╚═╝  ╚══════╝╚═╝╚═╝     ╚═╝ ╚═════╝    ╚═╝   ╚═╝ ╚═════╝ ╚═╝  ╚═══╝",
    };
    std::cout << color::accent << color::bold;
    for (const char* l : art) std::cout << "  " << l << "\n";
    std::cout << color::reset << color::gray << "  by 7edhee · terminal live wallpaper · terminal installer\n" << color::reset << "\n";
}

void killRunningProcess(const wchar_t* name) {
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0); if(snap==INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe; pe.dwSize=sizeof(pe);
    if(Process32FirstW(snap,&pe)){ do { if(_wcsicmp(pe.szExeFile,name)==0){ HANDLE p=OpenProcess(PROCESS_TERMINATE,FALSE,pe.th32ProcessID); if(p){TerminateProcess(p,0);WaitForSingleObject(p,1000);CloseHandle(p);} } } while(Process32NextW(snap,&pe)); }
    CloseHandle(snap);
}

std::wstring getSpecialFolder(int csidl){ wchar_t p[MAX_PATH]={0}; if(SUCCEEDED(SHGetFolderPathW(nullptr,csidl,nullptr,0,p))) return p; return L""; }

std::string wideToNarrow(const std::wstring& w){ int n=WideCharToMultiByte(CP_UTF8,0,w.c_str(),-1,nullptr,0,nullptr,nullptr); std::string s(n?n-1:0,0); if(n>1)WideCharToMultiByte(CP_UTF8,0,w.c_str(),-1,&s[0],n,nullptr,nullptr); return s; }
std::wstring narrowToWide(const std::string& s){ int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,nullptr,0); std::wstring w(n?n-1:0,0); if(n>1)MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,&w[0],n); return w; }

bool createShortcut(const std::wstring& target,const std::wstring& link,const std::wstring& desc){
    IShellLinkW* psl=nullptr; HRESULT hr=CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_IShellLinkW,(void**)&psl);
    if(SUCCEEDED(hr)){ psl->SetPath(target.c_str()); psl->SetDescription(desc.c_str()); std::wstring wd=target.substr(0,target.find_last_of(L"\\/")); psl->SetWorkingDirectory(wd.c_str()); psl->SetIconLocation(target.c_str(),0);
        IPersistFile* ppf=nullptr; hr=psl->QueryInterface(IID_IPersistFile,(void**)&ppf); if(SUCCEEDED(hr)){ hr=ppf->Save(link.c_str(),TRUE); ppf->Release(); } psl->Release(); }
    return SUCCEEDED(hr);
}

void addToUserPath(const std::wstring& dir){
    HKEY key; if(RegOpenKeyExW(HKEY_CURRENT_USER,L"Environment",0,KEY_READ|KEY_WRITE,&key)!=ERROR_SUCCESS) return;
    wchar_t cur[32768]={0}; DWORD size=sizeof(cur),type=REG_EXPAND_SZ;
    if(RegQueryValueExW(key,L"Path",nullptr,&type,(LPBYTE)cur,&size)==ERROR_SUCCESS){
        std::wstring p(cur); if(p.find(dir)==std::wstring::npos){ if(!p.empty()&&p.back()!=L';')p+=L';'; p+=dir; RegSetValueExW(key,L"Path",0,type,(const BYTE*)p.c_str(),(DWORD)((p.size()+1)*sizeof(wchar_t))); SendMessageTimeoutW(HWND_BROADCAST,WM_SETTINGCHANGE,0,(LPARAM)L"Environment",SMTO_ABORTIFHUNG,1000,nullptr); }
    } else { RegSetValueExW(key,L"Path",0,REG_EXPAND_SZ,(const BYTE*)dir.c_str(),(DWORD)((dir.size()+1)*sizeof(wchar_t))); SendMessageTimeoutW(HWND_BROADCAST,WM_SETTINGCHANGE,0,(LPARAM)L"Environment",SMTO_ABORTIFHUNG,1000,nullptr); }
    RegCloseKey(key);
}

int readKey(){ HANDLE h=GetStdHandle(STD_INPUT_HANDLE); INPUT_RECORD rec; DWORD n=0; while(true){ if(ReadConsoleInputW(h,&rec,1,&n)&&n==1){ if(rec.EventType==KEY_EVENT&&rec.Event.KeyEvent.bKeyDown){ WORD vk=rec.Event.KeyEvent.wVirtualKeyCode; char ch=rec.Event.KeyEvent.uChar.AsciiChar; if(vk==VK_UP)return 1001; if(vk==VK_DOWN)return 1002; if(vk==VK_RETURN)return 1003; if(vk==VK_ESCAPE)return 1004; if(ch=='w'||ch=='W')return 1001; if(ch=='s'||ch=='S')return 1002; if(ch==' ')return 1003; return ch; } } } }

// ---- uninstall ----
int doUninstall(){
    clearScreen(); drawBanner();
    std::cout << color::yellow << "  7e.motion Uninstaller\n" << color::reset;
    std::cout << color::faint << "  ----------------------------------------\n\n" << color::reset;
    std::cout << "  Remove 7e.motion completely? (Y/N): "; char c; std::cin>>c; if(c!='y'&&c!='Y'){ std::cout<<"\n  aborted\n"; return 0; }
    killRunningProcess(L"7e.motion.exe");
    std::wstring local=getSpecialFolder(CSIDL_LOCAL_APPDATA); std::wstring installDir=local+L"\\Programs\\7e.motion";
    HKEY key; if(RegOpenKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\7e.motion",0,KEY_READ,&key)==ERROR_SUCCESS){ wchar_t loc[MAX_PATH]={0}; DWORD sz=sizeof(loc); if(RegQueryValueExW(key,L"InstallLocation",nullptr,nullptr,(LPBYTE)loc,&sz)==ERROR_SUCCESS&&wcslen(loc)>0)installDir=loc; RegCloseKey(key); }
    DeleteFileW((getSpecialFolder(CSIDL_PROGRAMS)+L"\\7e.motion.lnk").c_str()); DeleteFileW((getSpecialFolder(CSIDL_DESKTOP)+L"\\7e.motion.lnk").c_str());
    // remove from PATH
    HKEY ekey; if(RegOpenKeyExW(HKEY_CURRENT_USER,L"Environment",0,KEY_READ|KEY_WRITE,&ekey)==ERROR_SUCCESS){ wchar_t cur[32768]={0};DWORD sz=sizeof(cur),type=REG_EXPAND_SZ; if(RegQueryValueExW(ekey,L"Path",nullptr,&type,(LPBYTE)cur,&sz)==ERROR_SUCCESS){ std::wstring p(cur),d=installDir; size_t pos=p.find(d); if(pos!=std::wstring::npos){ size_t len=d.size(); if(pos+len<p.size()&&p[pos+len]==L';')len++; else if(pos>0&&p[pos-1]==L';'){pos--;len++;} p.erase(pos,len); RegSetValueExW(ekey,L"Path",0,type,(const BYTE*)p.c_str(),(DWORD)((p.size()+1)*sizeof(wchar_t))); SendMessageTimeoutW(HWND_BROADCAST,WM_SETTINGCHANGE,0,(LPARAM)L"Environment",SMTO_ABORTIFHUNG,1000,nullptr);} } RegCloseKey(ekey); }
    DeleteFileW((installDir+L"\\7e.motion.exe").c_str()); DeleteFileW((installDir+L"\\uninstall.exe").c_str()); DeleteFileW((installDir+L"\\LICENSE").c_str()); DeleteFileW((installDir+L"\\README.md").c_str()); DeleteFileW((installDir+L"\\version.json").c_str());
    RegDeleteKeyW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\7e.motion"); RemoveDirectoryW(installDir.c_str());
    std::cout << "\n  " << color::green << "7e.motion removed.\n" << color::reset; return 0;
}

} // namespace

int main(int argc,char* argv[]){
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED); initTerminal();
    for(int i=1;i<argc;++i){ std::string a=argv[i]; if(a=="--uninstall"||a=="-u"||a=="/uninstall"||a=="/u"){ int r=doUninstall(); CoUninitialize(); return r; } }

    std::wstring defaultDir=getSpecialFolder(CSIDL_LOCAL_APPDATA)+L"\\Programs\\7e.motion";
    std::string installPath=wideToNarrow(defaultDir);
    bool createDesktop=true,createStartMenu=true,addToPath=true,launchAfter=true; int selected=0; const int total=7;

    while(true){
        clearScreen(); hideCursor(); drawBanner();
        std::cout << color::bold<<color::accent<<"  Setup\n"<<color::reset;
        std::cout << color::faint<<"  ----------------------------------------\n\n"<<color::reset;
        auto printItem=[&](int idx,const std::string& label,const std::string& value){
            if(selected==idx){ std::cout<<"  "<<color::accent<<color::bold<<"▌ "<<color::reset<<color::accent<<" "<<label<<" "<<color::reset<<"  "<<color::yellow<<value<<color::reset<<"\n"; }
            else std::cout<<"    "<<label<<"  "<<color::gray<<value<<color::reset<<"\n";
        };
        printItem(0,"Install Location   ","["+installPath+"]");
        printItem(1,"Desktop Shortcut   ",createDesktop?"[x] Enabled":"[ ] Disabled");
        printItem(2,"Start Menu Shortcut",createStartMenu?"[x] Enabled":"[ ] Disabled");
        printItem(3,"Add to PATH        ",addToPath?"[x] Enabled (run '7e.motion')":"[ ] Disabled");
        printItem(4,"Launch on finish   ",launchAfter?"[x] Yes":"[ ] No");
        std::cout<<"\n";
        printItem(5,"> START INSTALLATION",""); printItem(6,"Cancel","");
        std::cout<<"\n"<<color::faint<<"  up/down · enter · esc"<<color::reset<<"\n";
        int key=readKey();
        if(key==1001)selected=(selected-1+total)%total; else if(key==1002)selected=(selected+1)%total;
        else if(key==1004){ clearScreen(); showCursor(); std::cout<<"\n  cancelled\n"; CoUninitialize(); return 0; }
        else if(key==1003){
            if(selected==0){ showCursor(); clearScreen(); drawBanner(); std::cout<<color::bold<<color::accent<<"  Edit Install Location\n\n"<<color::reset; std::cout<<"  current: "<<color::yellow<<installPath<<color::reset<<"\n\n  new path (enter keep): "; std::string np; std::getline(std::cin,np); if(!np.empty()){ while(!np.empty()&&(np.back()=='\\'||np.back()=='/'))np.pop_back(); installPath=np; } }
            else if(selected==1)createDesktop=!createDesktop; else if(selected==2)createStartMenu=!createStartMenu; else if(selected==3)addToPath=!addToPath; else if(selected==4)launchAfter=!launchAfter;
            else if(selected==5)break; else if(selected==6){ clearScreen(); showCursor(); std::cout<<"\n  cancelled\n"; CoUninitialize(); return 0; }
        }
    }

    clearScreen(); drawBanner();
    std::cout<<color::bold<<color::accent<<"  Installing 7e.motion\n"<<color::reset; std::cout<<color::faint<<"  ----------------------------------------\n\n"<<color::reset;
    std::cout<<"  "<<color::cyan<<"[1/3] closing running instances..."<<color::reset<<"\n"; killRunningProcess(L"7e.motion.exe");
    std::wstring dir=narrowToWide(installPath); SHCreateDirectoryExW(nullptr,dir.c_str(),nullptr);
    std::wstring destExe=dir+L"\\7e.motion.exe"; std::wstring destUninst=dir+L"\\uninstall.exe";

    std::cout<<"  "<<color::cyan<<"[2/3] copying 7e.motion..."<<color::reset<<"\n";
    wchar_t self[MAX_PATH]={0}; GetModuleFileNameW(nullptr,self,MAX_PATH); std::wstring cur=self; size_t sl=cur.find_last_of(L"\\/"); std::wstring dirSelf=cur.substr(0,sl+1);
    bool ok=CopyFileW((dirSelf+L"7e.motion_portable.exe").c_str(),destExe.c_str(),FALSE) || CopyFileW((dirSelf+L"7e.motion.exe").c_str(),destExe.c_str(),FALSE);
    // copy docs
    CopyFileW((dirSelf+L"LICENSE").c_str(),(dir+L"\\LICENSE").c_str(),FALSE); CopyFileW((dirSelf+L"README.md").c_str(),(dir+L"\\README.md").c_str(),FALSE); CopyFileW((dirSelf+L"version.json").c_str(),(dir+L"\\version.json").c_str(),FALSE);
    if(!ok){ std::cout<<"\n  "<<color::red<<"7e.motion_portable.exe not found next to installer.\n"<<color::reset; readKey(); CoUninitialize(); return 1; }

    std::cout<<"  "<<color::cyan<<"[3/3] shortcuts + PATH..."<<color::reset<<"\n";
    CopyFileW(self,destUninst.c_str(),FALSE);
    if(createStartMenu)createShortcut(destExe,getSpecialFolder(CSIDL_PROGRAMS)+L"\\7e.motion.lnk",L"7e.motion - live wallpaper");
    if(createDesktop)createShortcut(destExe,getSpecialFolder(CSIDL_DESKTOP)+L"\\7e.motion.lnk",L"7e.motion - live wallpaper");
    if(addToPath)addToUserPath(dir);

    HKEY key; if(RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\7e.motion",0,nullptr,0,KEY_WRITE,nullptr,&key,nullptr)==ERROR_SUCCESS){
<<<<<<< HEAD
        const wchar_t* dn=L"7e.motion"; const wchar_t* pub=L"7edhee"; std::wstring un=L"\""+destUninst+L"\" --uninstall"; std::wstring icon=destExe+L",0"; std::wstring ver=L"1.4.0";
=======
<<<<<<< HEAD
        const wchar_t* dn=L"7e.motion"; const wchar_t* pub=L"7edhee"; std::wstring un=L"\""+destUninst+L"\" --uninstall"; std::wstring icon=destExe+L",0"; std::wstring ver=L"1.3.0";
=======
        const wchar_t* dn=L"7e.motion"; const wchar_t* pub=L"7edhee"; std::wstring un=L"\""+destUninst+L"\" --uninstall"; std::wstring icon=destExe+L",0"; std::wstring ver=L"1.2.0";
>>>>>>> origin/test
>>>>>>> origin/test
        RegSetValueExW(key,L"DisplayName",0,REG_SZ,(const BYTE*)dn,(DWORD)((wcslen(dn)+1)*sizeof(wchar_t)));
        RegSetValueExW(key,L"DisplayVersion",0,REG_SZ,(const BYTE*)ver.c_str(),(DWORD)((ver.size()+1)*sizeof(wchar_t)));
        RegSetValueExW(key,L"Publisher",0,REG_SZ,(const BYTE*)pub,(DWORD)((wcslen(pub)+1)*sizeof(wchar_t)));
        RegSetValueExW(key,L"DisplayIcon",0,REG_SZ,(const BYTE*)icon.c_str(),(DWORD)((icon.size()+1)*sizeof(wchar_t)));
        RegSetValueExW(key,L"UninstallString",0,REG_SZ,(const BYTE*)un.c_str(),(DWORD)((un.size()+1)*sizeof(wchar_t)));
        RegSetValueExW(key,L"InstallLocation",0,REG_SZ,(const BYTE*)dir.c_str(),(DWORD)((dir.size()+1)*sizeof(wchar_t)));
        RegCloseKey(key);
    }

    clearScreen(); drawBanner(); std::cout<<color::bold<<color::green<<"  Installed 7e.motion!\n"<<color::reset; std::cout<<color::faint<<"  ----------------------------------------\n\n"<<color::reset;
    std::cout<<"  location: "<<color::yellow<<installPath<<color::reset<<"\n"; if(addToPath)std::cout<<"  run '"<<color::accent<<"7e.motion"<<color::reset<<"' in any terminal\n";
    if(launchAfter){ std::cout<<"\n  launching...\n"; ShellExecuteW(nullptr,L"open",destExe.c_str(),nullptr,nullptr,SW_SHOWNORMAL); } else { std::cout<<"\n  any key..."; readKey(); }
    showCursor(); CoUninitialize(); return 0;
}
