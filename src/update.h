#pragma once
// Svn.frame - self-update from GitHub Releases. No other project; repo is 7edhee/Svn.frame.
#include <string>

namespace svnframe {

struct UpdateInfo {
    bool available = false;
    std::string latest;     // version, no 'v'
    std::string downloadUrl;// direct asset
    std::string htmlUrl;    // release page
    std::string changelog;  // release notes / description
};

bool isVersionNewer(const std::string& current, const std::string& latest);

// Check <repo> main/version.json + latest release. No-op (available=false) on any network error.
UpdateInfo checkUpdate(const std::string& repo, const std::string& current, std::string& err);

bool downloadFile(const std::string& url, const std::wstring& dest, std::string& err);

// rename current exe, drop new one in place, relaunch.
bool applyUpdateAndRestart(const std::wstring& downloadedExe, std::string& err);

// version.json parsing helper
std::string extractJsonField(const std::string& json, const std::string& key);

}
