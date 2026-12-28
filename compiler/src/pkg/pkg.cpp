// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "pkg/pkg.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <unordered_set>

namespace fs = std::filesystem;

namespace ulang::pkg {
namespace {

struct CmdResult {
    int exitCode{0};
    std::string output;
};

struct PackageManifest {
    std::string name;
    std::string version{"0.1.0"};
    std::string description;
    std::string author;
    std::string repoUrl;
    std::vector<std::string> dependencies;
};

struct LockEntry {
    std::string name;
    std::string version;
    std::string source;
    std::string commit;
    std::vector<std::string> deps;
};

std::string trim(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    size_t e = s.size();
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::string unquote(const std::string& s) {
    std::string t = trim(s);
    if (t.size() >= 2 && ((t.front() == '"' && t.back() == '"') || (t.front() == '\'' && t.back() == '\''))) {
        return t.substr(1, t.size() - 2);
    }
    return t;
}

std::string shellEscape(const std::string& s) {
#ifdef _WIN32
    std::string out = "\"";
    for (char c : s) {
        if (c == '"') out += "\\\"";
        else out += c;
    }
    out += "\"";
    return out;
#else
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    out += "'";
    return out;
#endif
}

CmdResult runShell(const std::string& cmd) {
    CmdResult res;
#ifdef _WIN32
    FILE* pipe = _popen((cmd + " 2>&1").c_str(), "r");
#else
    FILE* pipe = popen((cmd + " 2>&1").c_str(), "r");
#endif
    if (!pipe) {
        res.exitCode = -1;
        return res;
    }
    std::array<char, 512> buf{};
    while (fgets(buf.data(), static_cast<int>(buf.size()), pipe) != nullptr) {
        res.output += buf.data();
    }
#ifdef _WIN32
    res.exitCode = _pclose(pipe);
#else
    int status = pclose(pipe);
    res.exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : status;
#endif
    return res;
}

fs::path getCacheRoot() {
    if (const char* custom = std::getenv("ULANG_CACHE_DIR")) {
        if (*custom) return fs::path(custom);
    }
#ifdef _WIN32
    const char* home = std::getenv("USERPROFILE");
#else
    const char* home = std::getenv("HOME");
#endif
    if (home && *home) {
        return fs::path(home) / ".ulang" / "cache";
    }
    return fs::temp_directory_path() / "ulang_cache";
}

fs::path defaultInstallDir() {
    fs::path localPkgs = fs::current_path() / ".ulang_packages";
    std::error_code ec;
    if (fs::exists(fs::current_path() / "ulang.toml", ec) ||
        fs::exists(fs::current_path() / "ulang.lock", ec) ||
        fs::exists(localPkgs, ec)) {
        return localPkgs;
    }
#ifdef _WIN32
    if (const char* localApp = std::getenv("LOCALAPPDATA"); localApp && *localApp) {
        return fs::path(localApp) / "ULangLibs" / "libs";
    }
    if (const char* userProf = std::getenv("USERPROFILE"); userProf && *userProf) {
        return fs::path(userProf) / ".ulang" / "libs";
    }
#else
    if (const char* home = std::getenv("HOME"); home && *home) {
        return fs::path(home) / ".ulang" / "libs";
    }
#endif
    return localPkgs;
}

fs::path lockFilePath(const fs::path& installDir) {
    if (installDir.filename() == ".ulang_packages") {
        return installDir.parent_path() / "ulang.lock";
    }
    return installDir / "ulang.lock";
}

void splitNameVersion(const std::string& spec, std::string& outName, std::string& outVer) {
    size_t at = spec.rfind('@');
    size_t colon = spec.find(':');
    size_t slash = spec.find('/');
    if (at != std::string::npos && (colon == std::string::npos || at > colon) &&
        (slash == std::string::npos || at > slash)) {
        outName = spec.substr(0, at);
        outVer = spec.substr(at + 1);
    } else {
        outName = spec;
        outVer.clear();
    }
}

bool isFullGitUrl(const std::string& s) {
    return s.rfind("https://", 0) == 0 || s.rfind("http://", 0) == 0 ||
           s.rfind("git@", 0) == 0 || s.rfind("ssh://", 0) == 0 || s.rfind("file://", 0) == 0;
}

std::string deriveShortName(const std::string& nameOrUrl) {
    std::string s = nameOrUrl;
    while (!s.empty() && s.back() == '/') s.pop_back();
    if (s.size() > 4 && s.substr(s.size() - 4) == ".git") s.erase(s.size() - 4);
    size_t pos = s.find_last_of("/:");
    if (pos != std::string::npos && pos + 1 < s.size()) {
        s = s.substr(pos + 1);
    }
    if (s.rfind("ulang-", 0) == 0 && s.size() > 6) {
        s = s.substr(6);
    }
    return s;
}

std::string buildRawManifestUrl(const std::string& repoUrl, const std::string& ref) {
    std::string u = repoUrl;
    while (!u.empty() && u.back() == '/') u.pop_back();
    if (u.size() > 4 && u.substr(u.size() - 4) == ".git") u.erase(u.size() - 4);
    std::string branch = ref.empty() ? "HEAD" : ref;

    if (u.rfind("https://github.com", 0) == 0) {
        std::string slug = u.substr(19);
        return "https://raw.githubusercontent.com" + slug + "/" + branch + "/ulang.toml";
    }
    if (u.rfind("https://gitlab.com", 0) == 0) {
        std::string slug = u.substr(19);
        return "https://gitlab.com" + slug + "/-/raw/" + branch + "/ulang.toml";
    }
    if (u.rfind("https://codeberg.org", 0) == 0) {
        std::string slug = u.substr(21);
        return "https://codeberg.org" + slug + "/raw/branch/" + branch + "/ulang.toml";
    }
    return "";
}

bool httpGet(const std::string& url, std::string& outBody) {
    CmdResult r = runShell("curl -fsSL -H 'User-Agent: ULang++-Pkg/2.5' " + shellEscape(url));
    if (r.exitCode == 0 && !r.output.empty()) {
        outBody = std::move(r.output);
        return true;
    }
    return false;
}

PackageManifest parseManifestText(const std::string& text, const std::string& fallbackName) {
    PackageManifest m;
    m.name = fallbackName;
    std::istringstream iss(text);
    std::string line;
    std::string section;
    while (std::getline(iss, line)) {
        size_t hash = line.find('#');
        if (hash != std::string::npos) line.erase(hash);
        line = trim(line);
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') {
            section = trim(line.substr(1, line.size() - 2));
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trim(line.substr(0, eq));
        std::string val = unquote(line.substr(eq + 1));

        if (section == "package" || section.empty()) {
            if (key == "name" && !val.empty()) m.name = val;
            else if (key == "version" && !val.empty()) m.version = val;
            else if (key == "description") m.description = val;
            else if (key == "author") m.author = val;
            else if (key == "repository" || key == "repo") m.repoUrl = val;
        } else if (section == "dependencies") {
            if (val.empty() || val == "*") m.dependencies.push_back(key);
            else m.dependencies.push_back(key + "@" + val);
        }
    }
    return m;
}

bool fetchRemoteManifest(const std::string& repoUrl, const std::string& ref, PackageManifest& outManifest) {
    std::string rawUrl = buildRawManifestUrl(repoUrl, ref);
    std::string body;
    if (!rawUrl.empty() && httpGet(rawUrl, body)) {
        outManifest = parseManifestText(body, deriveShortName(repoUrl));
        outManifest.repoUrl = repoUrl;
        return true;
    }

    fs::path tmpDir = fs::temp_directory_path() / ("ulang_meta_" + std::to_string(std::rand()));
    std::error_code ec;
    fs::remove_all(tmpDir, ec);
    std::string branchArg = ref.empty() ? "" : ("--branch " + shellEscape(ref) + " ");
    CmdResult cloneRes = runShell("git clone --depth 1 --filter=blob:none --no-checkout " +
                                  branchArg + shellEscape(repoUrl) + " " + shellEscape(tmpDir.string()));
    if (cloneRes.exitCode != 0) {
        fs::remove_all(tmpDir, ec);
        return false;
    }
    CmdResult showRes = runShell("git -C " + shellEscape(tmpDir.string()) + " show HEAD:ulang.toml");
    fs::remove_all(tmpDir, ec);
    if (showRes.exitCode != 0 || showRes.output.empty()) {
        return false;
    }
    outManifest = parseManifestText(showRes.output, deriveShortName(repoUrl));
    outManifest.repoUrl = repoUrl;
    return true;
}

std::string extractJsonString(const std::string& json, size_t startPos, const std::string& key, size_t endLimit = std::string::npos) {
    std::string needle = "\"" + key + "\":";
    size_t p = json.find(needle, startPos);
    if (p == std::string::npos || (endLimit != std::string::npos && p >= endLimit)) return "";
    p += needle.size();
    while (p < json.size() && std::isspace(static_cast<unsigned char>(json[p]))) ++p;
    if (p >= json.size() || json[p] != '"') return "";
    ++p;
    std::string out;
    while (p < json.size() && json[p] != '"') {
        if (json[p] == '\\' && p + 1 < json.size()) {
            ++p;
            if (json[p] == 'n') out += '\n';
            else out += json[p];
        } else {
            out += json[p];
        }
        ++p;
    }
    return out;
}

bool resolvePackageRepo(const std::string& rawName, const std::string& customRepo,
                        std::string& outRepoUrl, std::string& outError) {
    if (!customRepo.empty()) {
        if (isFullGitUrl(customRepo)) {
            outRepoUrl = customRepo;
            return true;
        }
        outRepoUrl = "https://github.com/" + customRepo;
        return true;
    }

    if (isFullGitUrl(rawName)) {
        outRepoUrl = rawName;
        return true;
    }

    if (rawName.find('/') != std::string::npos) {
        std::string apiUrl = std::string("https://api.github.com/repos/") + rawName;
        std::string json;
        if (!httpGet(apiUrl, json) || json.find("\"ulang-package\"") == std::string::npos) {
            outError = "package '" + rawName + "' does not exist or lacks the 'ulang-package' topic.\n"
                       "If you are the package author, please read the package publishing documentation.";
            return false;
        }
        outRepoUrl = "https://github.com/" + rawName + ".git";
        return true;
    }

    std::string searchUrl = std::string("https://api.github.com/search/repositories?q=" + rawName +
                        "+in:name+topic:ulang-package&sort=stars&order=desc&per_page=10");
    std::string json;
    if (httpGet(searchUrl, json)) {
        size_t pos = 0;
        while ((pos = json.find("\"full_name\":", pos)) != std::string::npos) {
            std::string fullName = extractJsonString(json, pos, "full_name");
            std::string repoShort = deriveShortName(fullName);
            size_t sl = fullName.find('/');
            std::string tail = (sl != std::string::npos) ? fullName.substr(sl + 1) : fullName;
            if (!fullName.empty() && (repoShort == rawName || tail == rawName)) {
                outRepoUrl = "https://github.com/" + fullName + ".git";
                return true;
            }
            pos += 12;
        }
    }

    outError = "package '" + rawName + "' does not exist on GitHub (topic 'ulang-package').\n"
               "If you are the package author, please read the package publishing documentation.";
    return false;
}

std::vector<std::string> fetchRemoteTags(const std::string& repoUrl) {
    std::vector<std::string> tags;
    CmdResult r = runShell("git ls-remote --tags --refs " + shellEscape(repoUrl));
    if (r.exitCode != 0) return tags;
    std::istringstream iss(r.output);
    std::string line;
    while (std::getline(iss, line)) {
        size_t refPos = line.find("refs/tags/");
        if (refPos != std::string::npos) {
            tags.push_back(trim(line.substr(refPos + 10)));
        }
    }
    return tags;
}

std::string getRemoteHeadCommit(const std::string& repoUrl, const std::string& ref) {
    std::string target = ref.empty() ? "HEAD" : ("refs/tags/" + ref);
    CmdResult r = runShell("git ls-remote " + shellEscape(repoUrl) + " " + shellEscape(target));
    if (r.exitCode == 0 && r.output.size() >= 7) {
        std::istringstream iss(r.output);
        std::string sha;
        iss >> sha;
        return sha;
    }
    return "";
}

std::vector<LockEntry> readLockFile(const fs::path& lockPath) {
    std::vector<LockEntry> entries;
    std::ifstream in(lockPath);
    if (!in) return entries;
    LockEntry cur;
    bool inPkg = false;
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line.front() == '#') continue;
        if (line == "[[package]]") {
            if (inPkg && !cur.name.empty()) entries.push_back(cur);
            cur = LockEntry{};
            inPkg = true;
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos || !inPkg) continue;
        std::string k = trim(line.substr(0, eq));
        std::string v = unquote(line.substr(eq + 1));
        if (k == "name") cur.name = v;
        else if (k == "version") cur.version = v;
        else if (k == "source") cur.source = v;
        else if (k == "commit") cur.commit = v;
        else if (k == "deps" && !v.empty()) {
            std::istringstream ds(v);
            std::string d;
            while (std::getline(ds, d, ',')) {
                d = trim(d);
                if (!d.empty()) cur.deps.push_back(d);
            }
        }
    }
    if (inPkg && !cur.name.empty()) entries.push_back(cur);
    return entries;
}

void writeLockFile(const fs::path& lockPath, const std::vector<LockEntry>& entries) {
    std::error_code ec;
    fs::create_directories(lockPath.parent_path(), ec);
    std::ofstream out(lockPath);
    out << "# Auto-generated by ULang++ package manager. Do not edit manually.\n";
    for (const auto& e : entries) {
        out << "\n[[package]]\n";
        out << "name = \"" << e.name << "\"\n";
        out << "version = \"" << e.version << "\"\n";
        out << "source = \"" << e.source << "\"\n";
        out << "commit = \"" << e.commit << "\"\n";
        out << "deps = \"";
        for (size_t i = 0; i < e.deps.size(); ++i) {
            if (i > 0) out << ", ";
            out << e.deps[i];
        }
        out << "\"\n";
    }
}

void copyDirectoryClean(const fs::path& src, const fs::path& dst) {
    std::error_code ec;
    fs::remove_all(dst, ec);
    fs::create_directories(dst, ec);
    for (const auto& entry : fs::recursive_directory_iterator(src, ec)) {
        auto rel = fs::relative(entry.path(), src, ec);
        if (rel.empty()) continue;
        std::string top = rel.begin()->string();
        if (top == ".git") continue;
        fs::path target = dst / rel;
        if (entry.is_directory(ec)) {
            fs::create_directories(target, ec);
        } else if (entry.is_regular_file(ec)) {
            fs::create_directories(target.parent_path(), ec);
            fs::copy_file(entry.path(), target, fs::copy_options::overwrite_existing, ec);
        }
    }
}

bool installSinglePackage(const std::string& spec,
                          const std::string& customRepo,
                          const fs::path& installDir,
                          bool cleanCacheAfter,
                          std::vector<LockEntry>& lockEntries,
                          std::unordered_set<std::string>& visited) {
    std::string rawName, reqVer;
    splitNameVersion(spec, rawName, reqVer);
    size_t protoAt = rawName.find('@');
    if (protoAt != std::string::npos && isFullGitUrl(rawName.substr(protoAt + 1))) {
        rawName = rawName.substr(protoAt + 1);
    }
    if (rawName.empty()) return false;

    std::string repoUrl, resolveErr;
    if (!resolvePackageRepo(rawName, customRepo, repoUrl, resolveErr)) {
        std::cerr << "error: " << resolveErr << "\n";
        return false;
    }

    std::string chosenTag = reqVer;
    if (chosenTag.empty()) {
        auto tags = fetchRemoteTags(repoUrl);
        if (!tags.empty()) chosenTag = tags.back();
    }

    PackageManifest manifest;
    if (!fetchRemoteManifest(repoUrl, chosenTag, manifest)) {
        std::cerr << "error: package '" << rawName << "' does not contain a valid 'ulang.toml' manifest.\n"
                  << "If you are the package author, please read the package publishing documentation.\n";
        return false;
    }

    std::string pkgName = manifest.name.empty() ? deriveShortName(rawName) : manifest.name;
    if (!visited.insert(pkgName).second) {
        return true;
    }

    std::string verLabel = chosenTag.empty() ? manifest.version : chosenTag;
    fs::path cacheRoot = getCacheRoot();
    fs::path cachedPkgDir = cacheRoot / (pkgName + "-" + verLabel);
    std::error_code ec;

    if (!fs::exists(cachedPkgDir / "ulang.toml", ec)) {
        fs::remove_all(cachedPkgDir, ec);
        fs::create_directories(cacheRoot, ec);
        std::string branchFlag = chosenTag.empty() ? "" : ("--branch " + shellEscape(chosenTag) + " ");
        std::cout << "Fetching " << pkgName << "@" << verLabel << " from " << repoUrl << "...\n";
        CmdResult cloneRes = runShell("git clone --depth 1 " + branchFlag +
                                      shellEscape(repoUrl) + " " + shellEscape(cachedPkgDir.string()));
        if (cloneRes.exitCode != 0) {
            std::cerr << "error: failed to clone repository '" << repoUrl << "':\n" << cloneRes.output;
            fs::remove_all(cachedPkgDir, ec);
            return false;
        }
    } else {
        std::cout << "Using cached " << pkgName << "@" << verLabel << "...\n";
    }

    std::string commitSha;
    CmdResult revRes = runShell("git -C " + shellEscape(cachedPkgDir.string()) + " rev-parse HEAD");
    if (revRes.exitCode == 0) commitSha = trim(revRes.output);

    fs::path targetPkgDir = installDir / pkgName;
    copyDirectoryClean(cachedPkgDir, targetPkgDir);

    if (cleanCacheAfter) {
        fs::remove_all(cachedPkgDir, ec);
    }

    LockEntry entry{pkgName, verLabel, repoUrl, commitSha, manifest.dependencies};
    bool updated = false;
    for (auto& existing : lockEntries) {
        if (existing.name == pkgName) {
            existing = entry;
            updated = true;
            break;
        }
    }
    if (!updated) lockEntries.push_back(entry);

    std::cout << "[OK] installed " << pkgName << "@" << verLabel << " -> " << targetPkgDir.string() << "\n";

    for (const auto& depSpec : manifest.dependencies) {
        if (!installSinglePackage(depSpec, "", installDir, cleanCacheAfter, lockEntries, visited)) {
            return false;
        }
    }
    return true;
}

int cmdInit(const std::vector<std::string>& args) {
    std::error_code ec;
    fs::path cwd = fs::current_path(ec);
    if (ec) {
        std::cerr << "ulang++ init: cannot determine current directory\n";
        return 1;
    }

    std::string pkgName = cwd.filename().string();
    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if ((a == "-n" || a == "--name") && i + 1 < args.size()) {
            pkgName = args[++i];
        } else if (!a.empty() && a[0] != '-') {
            pkgName = a;
        } else {
            std::cerr << "ulang++ init: unknown option '" << a << "'\n";
            return 2;
        }
    }
    if (pkgName.empty()) pkgName = "my_package";

    fs::path manifestPath = cwd / "ulang.toml";
    if (fs::exists(manifestPath, ec)) {
        std::cerr << "ulang++ init: 'ulang.toml' already exists in " << cwd.string() << "\n";
        return 1;
    }

    std::ofstream out(manifestPath);
    if (!out) {
        std::cerr << "ulang++ init: failed to write 'ulang.toml'\n";
        return 1;
    }
    out << "[package]\n"
        << "name = \"" << pkgName << "\"\n"
        << "version = \"0.1.0\"\n"
        << "description = \"A ULang++ package\"\n"
        << "author = \"\"\n\n"
        << "[dependencies]\n"
        << "# json = \"v1.0.0\"\n";
    out.close();

    fs::path entryFile = cwd / (pkgName + ".upp");
    if (!fs::exists(entryFile, ec) && !fs::exists(cwd / "main.upp", ec)) {
        std::ofstream src(entryFile);
        if (src) {
            src << "func hello() -> string {\n"
                << "    return \"hello from " << pkgName << "\"\n"
                << "}\n";
        }
        std::cout << "[OK] initialized package '" << pkgName << "' (created ulang.toml and " << pkgName << ".upp)\n";
    } else {
        std::cout << "[OK] initialized package '" << pkgName << "' (created ulang.toml)\n";
    }
    return 0;
}

int cmdInstall(const std::vector<std::string>& args) {
    std::vector<std::string> specs;
    std::string reqFile;
    std::string customRepo;
    fs::path installDir = defaultInstallDir();
    bool noCacheClean = false;

    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if ((a == "-r" || a == "--requirements") && i + 1 < args.size()) {
            reqFile = args[++i];
        } else if ((a == "-c" || a == "--custom-repository") && i + 1 < args.size()) {
            customRepo = args[++i];
        } else if ((a == "-p" || a == "--install-path") && i + 1 < args.size()) {
            installDir = fs::path(args[++i]);
        } else if (a == "--no-cache-clean") {
            noCacheClean = true;
        } else if (!a.empty() && a[0] == '-') {
            std::cerr << "ulang++ install: unknown option '" << a << "'\n";
            return 2;
        } else {
            specs.push_back(a);
        }
    }

    if (!reqFile.empty()) {
        std::ifstream in(reqFile);
        if (!in) {
            std::cerr << "ulang++ install: cannot open requirements file '" << reqFile << "'\n";
            return 1;
        }
        std::string line;
        while (std::getline(in, line)) {
            size_t hash = line.find('#');
            if (hash != std::string::npos) line.erase(hash);
            line = trim(line);
            if (!line.empty()) specs.push_back(line);
        }
    }

    if (specs.empty()) {
        std::error_code ec;
        fs::path localManifest = fs::current_path(ec) / "ulang.toml";
        if (!ec && fs::exists(localManifest, ec)) {
            std::ifstream mf(localManifest);
            std::stringstream buf;
            buf << mf.rdbuf();
            PackageManifest pm = parseManifestText(buf.str(), "");
            if (pm.dependencies.empty()) {
                std::cout << "No dependencies listed in ulang.toml.\n";
                return 0;
            }
            std::cout << "Installing " << pm.dependencies.size() << " dependencies from ulang.toml...\n";
            specs = std::move(pm.dependencies);
            // If -p wasn't explicitly overridden, install into project-local .ulang_packages
            if (installDir != fs::current_path(ec) / ".ulang_packages") {
                installDir = fs::current_path(ec) / ".ulang_packages";
            }
        } else {
            std::cerr << "ulang++ install: specify packages, -r <requirements_file>, or run inside a directory with 'ulang.toml'\n";
            return 2;
        }
    }

    fs::path lockPath = lockFilePath(installDir);
    auto lockEntries = readLockFile(lockPath);
    std::unordered_set<std::string> visited;

    for (const auto& sp : specs) {
        if (!installSinglePackage(sp, customRepo, installDir, !noCacheClean, lockEntries, visited)) {
            return 1;
        }
    }

    writeLockFile(lockPath, lockEntries);
    return 0;
}

int cmdUpdate(const std::vector<std::string>& args) {
    std::vector<std::string> targets;
    std::string customRepo;
    bool dryRun = false;

    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if ((a == "-c" || a == "--custom-repository") && i + 1 < args.size()) {
            customRepo = args[++i];
        } else if (a == "--dry-run") {
            dryRun = true;
        } else if (!a.empty() && a[0] == '-') {
            std::cerr << "ulang++ update: unknown option '" << a << "'\n";
            return 2;
        } else {
            targets.push_back(a);
        }
    }

    fs::path installDir = defaultInstallDir();
    fs::path lockPath = lockFilePath(installDir);
    auto lockEntries = readLockFile(lockPath);
    if (lockEntries.empty()) {
        std::cout << "No installed packages found in " << lockPath.string() << ".\n";
        return 0;
    }

    std::unordered_set<std::string> filter(targets.begin(), targets.end());
    std::unordered_set<std::string> visited;
    int updatedCount = 0;

    for (const auto& entry : lockEntries) {
        if (!filter.empty() && filter.find(entry.name) == filter.end()) continue;
        std::string repoUrl = customRepo.empty() ? entry.source : customRepo;
        auto tags = fetchRemoteTags(repoUrl);
        std::string latestTag = tags.empty() ? "" : tags.back();
        std::string remoteSha = getRemoteHeadCommit(repoUrl, latestTag);

        bool hasUpdate = (!latestTag.empty() && latestTag != entry.version) ||
                         (!remoteSha.empty() && remoteSha != entry.commit);
        if (!hasUpdate) {
            std::cout << entry.name << "@" << entry.version << " is already up to date.\n";
            continue;
        }

        std::string nextVer = latestTag.empty() ? entry.version : latestTag;
        if (dryRun) {
            std::cout << "[dry-run] " << entry.name << ": " << entry.version << " -> " << nextVer << "\n";
            ++updatedCount;
            continue;
        }

        std::error_code ec;
        fs::remove_all(getCacheRoot() / (entry.name + "-" + nextVer), ec);
        std::string spec = entry.name + (nextVer.empty() ? "" : ("@" + nextVer));
        if (!installSinglePackage(spec, repoUrl, installDir, false, lockEntries, visited)) {
            return 1;
        }
        ++updatedCount;
    }

    if (!dryRun && updatedCount > 0) {
        writeLockFile(lockPath, lockEntries);
    }
    return 0;
}

int cmdUninstall(const std::vector<std::string>& args) {
    std::vector<std::string> pkgs;
    bool purge = false;
    fs::path installDir = defaultInstallDir();

    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "--purge") {
            purge = true;
        } else if ((a == "-p" || a == "--install-path") && i + 1 < args.size()) {
            installDir = fs::path(args[++i]);
        } else if (!a.empty() && a[0] == '-') {
            std::cerr << "ulang++ uninstall: unknown option '" << a << "'\n";
            return 2;
        } else {
            pkgs.push_back(a);
        }
    }

    if (pkgs.empty()) {
        std::cerr << "ulang++ uninstall: specify at least one package name\n";
        return 2;
    }

    fs::path lockPath = lockFilePath(installDir);
    auto lockEntries = readLockFile(lockPath);
    std::error_code ec;

    for (const auto& name : pkgs) {
        fs::path pkgDir = installDir / name;
        bool existed = fs::exists(pkgDir, ec);
        fs::remove_all(pkgDir, ec);

        if (purge) {
            fs::path cacheRoot = getCacheRoot();
            if (fs::exists(cacheRoot, ec)) {
                for (const auto& ce : fs::directory_iterator(cacheRoot, ec)) {
                    std::string fn = ce.path().filename().string();
                    if (fn == name || fn.rfind(name + "-", 0) == 0) {
                        fs::remove_all(ce.path(), ec);
                    }
                }
            }
        }

        auto oldSize = lockEntries.size();
        lockEntries.erase(
            std::remove_if(lockEntries.begin(), lockEntries.end(),
                           [&](const LockEntry& e) { return e.name == name; }),
            lockEntries.end());

        if (existed || lockEntries.size() != oldSize) {
            std::cout << "[OK] uninstalled " << name << (purge ? " (purged cache)" : "") << "\n";
        } else {
            std::cerr << "warning: package '" << name << "' is not installed\n";
        }
    }

    writeLockFile(lockPath, lockEntries);
    return 0;
}

int cmdList(const std::vector<std::string>& args) {
    bool tree = false;
    bool outdated = false;
    fs::path installDir = defaultInstallDir();

    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "--tree") tree = true;
        else if (a == "--outdated") outdated = true;
        else if ((a == "-p" || a == "--install-path") && i + 1 < args.size()) {
            installDir = fs::path(args[++i]);
        } else {
            std::cerr << "ulang++ list: unknown option '" << a << "'\n";
            return 2;
        }
    }

    auto lockEntries = readLockFile(lockFilePath(installDir));
    if (lockEntries.empty()) {
        std::cout << "(no packages installed)\n";
        return 0;
    }

    for (const auto& e : lockEntries) {
        if (outdated) {
            auto tags = fetchRemoteTags(e.source);
            std::string latest = tags.empty() ? e.version : tags.back();
            if (latest != e.version) {
                std::cout << e.name << "  installed: " << e.version << "  latest: " << latest << "\n";
            }
        } else if (tree) {
            std::cout << e.name << "@" << e.version << "\n";
            for (size_t d = 0; d < e.deps.size(); ++d) {
                std::cout << (d + 1 == e.deps.size() ? "  └── " : "  ├── ") << e.deps[d] << "\n";
            }
        } else {
            std::cout << e.name << "@" << e.version << " (" << e.source << ")\n";
        }
    }
    return 0;
}

int cmdFreeze(const std::vector<std::string>& args) {
    std::string outFile;
    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if ((a == "-o" || a == "--output") && i + 1 < args.size()) {
            outFile = args[++i];
        } else {
            std::cerr << "ulang++ freeze: unknown option '" << a << "'\n";
            return 2;
        }
    }

    auto lockEntries = readLockFile(lockFilePath(defaultInstallDir()));
    std::ostringstream oss;
    for (const auto& e : lockEntries) {
        oss << e.name << "@" << e.version << "\n";
    }

    if (!outFile.empty()) {
        std::ofstream out(outFile);
        if (!out) {
            std::cerr << "ulang++ freeze: cannot write to '" << outFile << "'\n";
            return 1;
        }
        out << oss.str();
        std::cout << "[OK] wrote " << lockEntries.size() << " packages to " << outFile << "\n";
    } else {
        std::cout << oss.str();
    }
    return 0;
}

int cmdInfo(const std::vector<std::string>& args) {
    std::string spec;
    std::string customRepo;
    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if ((a == "-c" || a == "--custom-repository") && i + 1 < args.size()) {
            customRepo = args[++i];
        } else if (!a.empty() && a[0] == '-') {
            std::cerr << "ulang++ info: unknown option '" << a << "'\n";
            return 2;
        } else {
            spec = a;
        }
    }

    if (spec.empty()) {
        std::cerr << "ulang++ info: specify a package name\n";
        return 2;
    }

    std::string rawName, reqVer;
    splitNameVersion(spec, rawName, reqVer);
    std::string repoUrl, err;
    if (!resolvePackageRepo(rawName, customRepo, repoUrl, err)) {
        std::cerr << "error: " << err << "\n";
        return 1;
    }

    PackageManifest m;
    if (!fetchRemoteManifest(repoUrl, reqVer, m)) {
        std::cerr << "error: package '" << rawName << "' does not exist or lacks 'ulang.toml'.\n"
                  << "If you are the package author, please read the package publishing documentation.\n";
        return 1;
    }

    auto tags = fetchRemoteTags(repoUrl);
    std::cout << "Name:        " << m.name << "\n";
    std::cout << "Version:     " << (reqVer.empty() ? m.version : reqVer) << "\n";
    if (!m.description.empty()) std::cout << "Description: " << m.description << "\n";
    if (!m.author.empty()) std::cout << "Author:      " << m.author << "\n";
    std::cout << "Repository:  " << repoUrl << "\n";
    if (!tags.empty()) {
        std::cout << "Tags:        ";
        for (size_t i = 0; i < tags.size(); ++i) {
            if (i > 0) std::cout << ", ";
            std::cout << tags[i];
        }
        std::cout << "\n";
    }
    if (!m.dependencies.empty()) {
        std::cout << "Depends on:  ";
        for (size_t i = 0; i < m.dependencies.size(); ++i) {
            if (i > 0) std::cout << ", ";
            std::cout << m.dependencies[i];
        }
        std::cout << "\n";
    }
    return 0;
}

int cmdCache(const std::vector<std::string>& args) {
    if (args.size() < 2) {
        std::cerr << "ulang++ cache: expected subcommand (clean | path | verify)\n";
        return 2;
    }
    const std::string& sub = args[1];
    fs::path cacheRoot = getCacheRoot();
    std::error_code ec;

    if (sub == "path") {
        std::cout << cacheRoot.string() << "\n";
        return 0;
    }
    if (sub == "clean") {
        uintmax_t removed = fs::remove_all(cacheRoot, ec);
        std::cout << "[OK] cleaned cache (" << removed << " entries removed) at " << cacheRoot.string() << "\n";
        return 0;
    }
    if (sub == "verify") {
        if (!fs::exists(cacheRoot, ec)) {
            std::cout << "Cache is empty (" << cacheRoot.string() << ").\n";
            return 0;
        }
        int total = 0, valid = 0;
        for (const auto& entry : fs::directory_iterator(cacheRoot, ec)) {
            if (!entry.is_directory(ec)) continue;
            ++total;
            if (fs::exists(entry.path() / "ulang.toml", ec)) {
                ++valid;
            } else {
                std::cerr << "corrupt cache entry (missing ulang.toml): " << entry.path().filename().string() << "\n";
            }
        }
        std::cout << "Cache verified: " << valid << "/" << total << " entries valid.\n";
        return (valid == total) ? 0 : 1;
    }

    std::cerr << "ulang++ cache: unknown subcommand '" << sub << "' (expected clean | path | verify)\n";
    return 2;
}

int cmdSearch(const std::vector<std::string>& args) {
    std::string query;
    int offset = 0;
    int limit = 20;

    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if ((a == "-o" || a == "--offset") && i + 1 < args.size()) {
            offset = std::max(0, std::stoi(args[++i]));
        } else if ((a == "-l" || a == "--limit") && i + 1 < args.size()) {
            limit = std::clamp(std::stoi(args[++i]), 1, 100);
        } else if (!a.empty() && a[0] == '-') {
            std::cerr << "ulang++ search: unknown option '" << a << "'\n";
            return 2;
        } else {
            query = a;
        }
    }

    if (query.empty()) {
        std::cerr << "ulang++ search: provide a search query\n";
        return 2;
    }

    int page = (offset / limit) + 1;
    int skipInPage = offset % limit;
    std::string apiUrl = std::string("https://api.github.com/search/repositories?q=" + query +
                     "+topic:ulang-package&sort=stars&order=desc&per_page=" +
                     std::to_string(limit) + "&page=" + std::to_string(page));

    std::string json;
    if (!httpGet(apiUrl, json)) {
        std::cerr << "error: failed to query GitHub package index\n";
        return 1;
    }

    size_t pos = 0;
    int idx = 0;
    int shown = 0;
    while ((pos = json.find("\"full_name\":", pos)) != std::string::npos) {
        size_t nextItem = json.find("\"full_name\":", pos + 12);
        std::string fullName = extractJsonString(json, pos, "full_name", nextItem);
        std::string desc = extractJsonString(json, pos, "description", nextItem);
        std::string htmlUrl = extractJsonString(json, pos, "html_url", nextItem);
        if (!fullName.empty()) {
            if (idx >= skipInPage && shown < limit) {
                std::cout << fullName;
                if (!desc.empty()) std::cout << " - " << desc;
                if (!htmlUrl.empty()) std::cout << " (" << htmlUrl << ")";
                std::cout << "\n";
                ++shown;
            }
            ++idx;
        }
        pos += 12;
    }
    if (shown == 0) {
        std::cout << "No packages found for '" << query << "' (topic: ulang-package).\n";
    }
    return 0;
}

} // namespace
int handleCommand(const std::string& command, const std::vector<std::string>& args) {
    if (command == "init")      return cmdInit(args);
    if (command == "install")   return cmdInstall(args);
    if (command == "update")    return cmdUpdate(args);
    if (command == "uninstall") return cmdUninstall(args);
    if (command == "list")      return cmdList(args);
    if (command == "freeze")    return cmdFreeze(args);
    if (command == "info")      return cmdInfo(args);
    if (command == "cache")     return cmdCache(args);
    if (command == "search")    return cmdSearch(args);
    return 1;
}
} // namespace ulang::pkg