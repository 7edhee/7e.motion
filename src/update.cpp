#include "update.h"

#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <shlwapi.h>

#include <fstream>
#include <string>
#include <vector>

namespace svnframe {

// ---- tiny WinHTTP GET -------------------------------------------------------
bool httpGetString(const std::wstring& url, std::string& out, std::string& err) {
    out.clear();
    URL_COMPONENTS uc{}; uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {0}; wchar_t path[4096] = {0};
    uc.lpszHostName = host; uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 4095;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) { err = "bad url"; return false; }

    HINTERNET sess = WinHttpOpen(L"Svn.frame/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!sess) { err = "WinHttpOpen"; return false; }
    HINTERNET conn = WinHttpConnect(sess, host, uc.nPort, 0);
    if (!conn) { WinHttpCloseHandle(sess); err = "connect"; return false; }
    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET req = WinHttpOpenRequest(conn, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!req) { WinHttpCloseHandle(conn); WinHttpCloseHandle(sess); err = "request"; return false; }

    bool ok = false;
    if (WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(req, nullptr)) {
        DWORD status = 0, sz = sizeof(status);
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
        // follow one redirect
        if (status == 301 || status == 302 || status == 307 || status == 308) {
            wchar_t loc[2048] = {0}; DWORD ls = sizeof(loc);
            if (WinHttpQueryHeaders(req, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, loc, &ls, WINHTTP_NO_HEADER_INDEX)) {
                WinHttpCloseHandle(req); WinHttpCloseHandle(conn); WinHttpCloseHandle(sess);
                return httpGetString(loc, out, err);
            }
        }
        if (status == 200) {
            DWORD avail = 0;
            while (WinHttpQueryDataAvailable(req, &avail) && avail > 0) {
                std::vector<char> buf(avail); DWORD got = 0;
                if (WinHttpReadData(req, buf.data(), avail, &got)) out.append(buf.data(), got); else break;
            }
            ok = true;
        } else err = "http " + std::to_string(status);
    } else err = "send/receive";

    WinHttpCloseHandle(req); WinHttpCloseHandle(conn); WinHttpCloseHandle(sess);
    return ok;
}

std::string extractJsonField(const std::string& json, const std::string& key) {
    std::string needle = "\"" + key + "\"";
    size_t p = json.find(needle); if (p == std::string::npos) return "";
    p = json.find(':', p); if (p == std::string::npos) return "";
    p = json.find('"', p); if (p == std::string::npos) return "";
    size_t e = json.find('"', p + 1); if (e == std::string::npos) return "";
    return json.substr(p + 1, e - (p + 1));
}

static std::vector<int> nums(const std::string& v) {
    std::vector<int> n; size_t i = 0;
    while (i < v.size()) {
        while (i < v.size() && (v[i] < '0' || v[i] > '9')) ++i; if (i >= v.size()) break;
        int x = 0; while (i < v.size() && v[i] >= '0' && v[i] <= '9') { x = x * 10 + (v[i] - '0'); ++i; } n.push_back(x);
    }
    while (n.size() < 3) n.push_back(0); return n;
}

bool isVersionNewer(const std::string& current, const std::string& latest) {
    if (current.empty() || latest.empty()) return false;
    std::string c = current, l = latest;
    while (!c.empty() && (c.front() == 'v' || c.front() == 'V' || c.front() == ' ')) c.erase(c.begin());
    while (!l.empty() && (l.front() == 'v' || l.front() == 'V' || l.front() == ' ')) l.erase(l.begin());
    std::vector<int> a = nums(c), b = nums(l);
    for (size_t i = 0; i < 3; ++i) { if (b[i] > a[i]) return true; if (b[i] < a[i]) return false; }
    return false;
}

UpdateInfo checkUpdate(const std::string& repo, const std::string& current, std::string& err) {
    UpdateInfo info;
    std::string r = repo.empty() ? "7edhee/Svn.frame" : repo;
    std::string json;
    std::wstring base = L"https://raw.githubusercontent.com/";
    auto w = [](const std::string& s){ int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,nullptr,0); std::wstring o(n?n-1:0,0); if(n>1)MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,&o[0],n); return o; };

    bool got = httpGetString(base + w(r) + L"/main/version.json", json, err);
    if (!got) got = httpGetString(base + w(r) + L"/refs/heads/main/version.json", json, err);
    // also allow release-published version.json
    if (!got) got = httpGetString(L"https://github.com/" + w(r) + L"/releases/latest/download/version.json", json, err);
    if (!got) return info;

    std::string ver = extractJsonField(json, "version");
    if (ver.empty()) return info;
    while (!ver.empty() && (ver.front()=='v'||ver.front()=='V'||ver.front()==' ')) ver.erase(ver.begin());

    info.latest = ver;
    info.downloadUrl = extractJsonField(json, "download_url");
    if (info.downloadUrl.empty())
        info.downloadUrl = "https://github.com/" + r + "/releases/download/" + ver + "/Svn.frame_portable.exe";

    
    info.changelog = extractJsonField(json, "notes");
    if (info.changelog.empty()) info.changelog = extractJsonField(json, "changelog");
    info.htmlUrl = "https://github.com/" + r + "/releases/tag/" + ver;
    info.available = isVersionNewer(current, ver);
    return info;
}

bool downloadFile(const std::string& url, const std::wstring& dest, std::string& err) {
    int n = MultiByteToWideChar(CP_UTF8, 0, url.c_str(), -1, nullptr, 0);
    std::wstring w(n ? n - 1 : 0, 0); if (n > 1) MultiByteToWideChar(CP_UTF8, 0, url.c_str(), -1, &w[0], n);
    // reuse httpGetString into memory then write (asset is small)
    std::string body;
    if (!httpGetString(w, body, err)) return false;
    std::ofstream out(dest.c_str(), std::ios::binary | std::ios::trunc);
    if (!out) { err = "cannot write"; return false; }
    out.write(body.data(), (std::streamsize)body.size());
    return true;
}

bool applyUpdateAndRestart(const std::wstring& downloadedExe, std::string& err) {
    wchar_t cur[MAX_PATH] = {0}; GetModuleFileNameW(nullptr, cur, MAX_PATH);
    std::wstring current = cur; std::wstring old = current + L".old";
    DeleteFileW(old.c_str());
    if (!MoveFileExW(current.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) { err = "prepare"; return false; }
    if (!MoveFileExW(downloadedExe.c_str(), current.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) {
        MoveFileExW(old.c_str(), current.c_str(), MOVEFILE_REPLACE_EXISTING); err = "place"; return false;
    }
    MoveFileExW(old.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
    SHELLEXECUTEINFOW sei{}; sei.cbSize = sizeof(sei); sei.lpFile = current.c_str(); sei.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&sei)) { err = "relaunch"; return false; }
    return true;
}

}
