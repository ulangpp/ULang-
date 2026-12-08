// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "mod/dll_mod.h"

#include "typecheck/builtins_table.h"

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_set>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace ulang::mod {

namespace {

std::filesystem::path exeDirPath() {
#ifdef _WIN32
    char buf[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, buf, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        return std::filesystem::path(buf).parent_path();
    }
#elif defined(__linux__)
    char buf[4096];
    ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (len > 0) {
        buf[len] = '\0';
        return std::filesystem::path(buf).parent_path();
    }
#endif
    return std::filesystem::current_path();
}

std::string annotToStr(const std::shared_ptr<ast::TypeAnnotation>& ta) {
    if (!ta || ta->types.empty()) return "any";
    std::string out;
    for (size_t i = 0; i < ta->types.size(); ++i) {
        if (i > 0) out += "|";
        out += ta->types[i];
    }
    return out;
}

std::shared_ptr<ast::TypeAnnotation> makeAnnot(const std::string& typeStr) {
    auto ta = std::make_shared<ast::TypeAnnotation>();
    if (typeStr.empty() || typeStr == "void") {
        ta->types.push_back("void");
        return ta;
    }
    size_t start = 0;
    while (start <= typeStr.size()) {
        size_t pos = typeStr.find('|', start);
        if (pos == std::string::npos) {
            ta->types.push_back(typeStr.substr(start));
            break;
        }
        ta->types.push_back(typeStr.substr(start, pos - start));
        start = pos + 1;
    }
    return ta;
}

std::vector<std::string> splitTab(const std::string& line) {
    std::vector<std::string> parts;
    size_t start = 0;
    while (start <= line.size()) {
        size_t pos = line.find('\t', start);
        if (pos == std::string::npos) {
            parts.push_back(line.substr(start));
            break;
        }
        parts.push_back(line.substr(start, pos - start));
        start = pos + 1;
    }
    return parts;
}

bool shouldExportFunc(const ast::FuncDeclaration* fn, bool hasAnyPub) {
    if (!fn || !fn->moduleName.empty() || fn->isExternDll) return false;
    if (!fn->typeParams.empty() || fn->isDestructor || fn->isOperator) return false;
    if (hasAnyPub) return fn->isPublic;
    return fn->name != "main" && fn->name != "kernel_main" && fn->name != "efi_main";
}

} // namespace

std::vector<link::pe::DLLExport> collectModuleExports(const ast::Program& prog, size_t rootStmtCount) {
    size_t limit = std::min(rootStmtCount, prog.statements.size());
    bool hasAnyPub = false;
    for (size_t i = 0; i < limit; ++i) {
        if (auto* fn = dynamic_cast<const ast::FuncDeclaration*>(prog.statements[i].get())) {
            if (fn->isPublic && fn->moduleName.empty()) {
                hasAnyPub = true;
                break;
            }
        }
    }
    std::vector<link::pe::DLLExport> out;
    for (size_t i = 0; i < limit; ++i) {
        if (auto* fn = dynamic_cast<const ast::FuncDeclaration*>(prog.statements[i].get())) {
            if (shouldExportFunc(fn, hasAnyPub)) {
                out.push_back({fn->name, fn->name});
            }
        }
    }
    return out;
}

std::string serializeModuleMetadata(const ast::Program& prog,
                                    size_t rootStmtCount,
                                    const std::string& dllFileName) {
    size_t limit = std::min(rootStmtCount, prog.statements.size());
    bool hasAnyPub = false;
    for (size_t i = 0; i < limit; ++i) {
        if (auto* fn = dynamic_cast<const ast::FuncDeclaration*>(prog.statements[i].get())) {
            if (fn->isPublic && fn->moduleName.empty()) {
                hasAnyPub = true;
                break;
            }
        }
    }

    std::ostringstream os;
    os << "ULMD1\n";
    os << "DLL\t" << dllFileName << "\n";

    for (size_t i = 0; i < limit; ++i) {
        if (auto* sd = dynamic_cast<const ast::StructDeclaration*>(prog.statements[i].get())) {
            os << "STRUCT\t" << sd->name;
            for (const auto& f : sd->fields) {
                if (!f) continue;
                os << "\t" << f->name << ":" << annotToStr(f->typeAnnotation);
            }
            os << "\n";
        } else if (auto* ed = dynamic_cast<const ast::EnumDeclaration*>(prog.statements[i].get())) {
            os << "ENUM\t" << ed->name;
            int64_t nextVal = 0;
            for (const auto& v : ed->variants) {
                if (!v) continue;
                int64_t val = nextVal;
                if (v->value) {
                    if (auto* il = dynamic_cast<const ast::IntegerLiteral*>(v->value.get())) {
                        val = il->value;
                    }
                }
                os << "\t" << v->name << "=" << val;
                nextVal = val + 1;
            }
            os << "\n";
        } else if (auto* vd = dynamic_cast<const ast::VarDeclaration*>(prog.statements[i].get())) {
            if (vd->name && vd->value) {
                if (auto* il = dynamic_cast<const ast::IntegerLiteral*>(vd->value.get())) {
                    os << "CONST\t" << vd->name->value << "\tint\t" << il->value << "\n";
                }
            }
        } else if (auto* fn = dynamic_cast<const ast::FuncDeclaration*>(prog.statements[i].get())) {
            if (!shouldExportFunc(fn, hasAnyPub)) continue;
            std::string ret = fn->returnType ? annotToStr(fn->returnType) : "void";
            os << "FUNC\t" << fn->name << "\t" << ret;
            for (const auto& p : fn->params) {
                if (!p) continue;
                os << "\t" << p->name << ":" << annotToStr(p->typeAnnotation);
            }
            os << "\n";
        }
    }
    return os.str();
}

bool extractMetadataFromELF64(const std::vector<uint8_t>& bytes, std::string& outMeta) {
    if (bytes.size() < 64) return false;
    if (bytes[0] != 0x7F || bytes[1] != 'E' || bytes[2] != 'L' || bytes[3] != 'F') return false;
    if (bytes[4] != 2 || bytes[5] != 1) return false; // ELF64, little-endian

    uint64_t shoff = 0;
    uint16_t shentsize = 0, shnum = 0, shstrndx = 0;
    std::memcpy(&shoff, &bytes[40], 8);
    std::memcpy(&shentsize, &bytes[58], 2);
    std::memcpy(&shnum, &bytes[60], 2);
    std::memcpy(&shstrndx, &bytes[62], 2);
    if (shentsize < 64 || shnum == 0 || shstrndx >= shnum) return false;
    if (shoff > bytes.size() || static_cast<uint64_t>(shnum) * shentsize > bytes.size() - shoff) {
        return false;
    }

    size_t strSecOff = static_cast<size_t>(shoff) + static_cast<size_t>(shstrndx) * shentsize;
    uint64_t shstrFileOff = 0, shstrSize = 0;
    std::memcpy(&shstrFileOff, &bytes[strSecOff + 24], 8);
    std::memcpy(&shstrSize, &bytes[strSecOff + 32], 8);
    if (shstrFileOff > bytes.size() || shstrSize > bytes.size() - shstrFileOff) return false;

    for (uint16_t i = 0; i < shnum; ++i) {
        size_t sOff = static_cast<size_t>(shoff) + static_cast<size_t>(i) * shentsize;
        uint32_t nameOff = 0;
        std::memcpy(&nameOff, &bytes[sOff], 4);
        if (nameOff >= shstrSize) continue;
        size_t strStart = static_cast<size_t>(shstrFileOff) + nameOff;
        std::string sName;
        for (size_t k = strStart; k < static_cast<size_t>(shstrFileOff + shstrSize) && bytes[k] != 0; ++k) {
            sName.push_back(static_cast<char>(bytes[k]));
        }
        if (sName == ".ulmeta") {
            uint64_t mOff = 0, mSz = 0;
            std::memcpy(&mOff, &bytes[sOff + 24], 8);
            std::memcpy(&mSz, &bytes[sOff + 32], 8);
            if (mOff > bytes.size() || mSz > bytes.size() - mOff) return false;
            outMeta.assign(reinterpret_cast<const char*>(&bytes[mOff]), static_cast<size_t>(mSz));
            return outMeta.rfind("ULMD1", 0) == 0;
        }
    }
    return false;
}

bool extractMetadataFromPE(const std::string& dllPath, std::string& outMeta) {
    std::ifstream in(dllPath, std::ios::binary);
    if (!in) return false;
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (bytes.size() >= 64 && bytes[0] == 0x7F && bytes[1] == 'E' && bytes[2] == 'L' && bytes[3] == 'F') {
        return extractMetadataFromELF64(bytes, outMeta);
    }
    if (bytes.size() < 0x100 || bytes[0] != 'M' || bytes[1] != 'Z') return false;

    uint32_t peOff = 0;
    std::memcpy(&peOff, &bytes[0x3C], 4);
    if (peOff + 24 >= bytes.size()) return false;
    if (bytes[peOff] != 'P' || bytes[peOff + 1] != 'E' || bytes[peOff + 2] != 0 || bytes[peOff + 3] != 0) {
        return false;
    }

    uint16_t numSections = 0;
    uint16_t optSize = 0;
    std::memcpy(&numSections, &bytes[peOff + 6], 2);
    std::memcpy(&optSize, &bytes[peOff + 20], 2);
    size_t sectTableOff = peOff + 24 + optSize;
    if (sectTableOff + static_cast<size_t>(numSections) * 40 > bytes.size()) return false;

    for (uint16_t i = 0; i < numSections; ++i) {
        size_t sOff = sectTableOff + static_cast<size_t>(i) * 40;
        char sName[9] = {};
        std::memcpy(sName, &bytes[sOff], 8);
        if (std::string(sName) == ".ulmeta") {
            uint32_t vSize = 0;
            uint32_t rawSize = 0;
            uint32_t rawPtr = 0;
            std::memcpy(&vSize, &bytes[sOff + 8], 4);
            std::memcpy(&rawSize, &bytes[sOff + 16], 4);
            std::memcpy(&rawPtr, &bytes[sOff + 20], 4);
            uint32_t len = (vSize > 0 && vSize <= rawSize) ? vSize : rawSize;
            if (static_cast<size_t>(rawPtr) + len > bytes.size()) return false;
            outMeta.assign(reinterpret_cast<const char*>(&bytes[rawPtr]), len);
            return outMeta.rfind("ULMD1", 0) == 0;
        }
    }
    return false;
}

static std::vector<std::filesystem::path> dllSearchDirs(const std::string& fromFile) {
    std::vector<std::filesystem::path> dirs;
    if (!fromFile.empty() && fromFile[0] != '<') {
        std::error_code ec;
        auto p = std::filesystem::absolute(fromFile, ec);
        if (!ec) {
            dirs.push_back(p.parent_path());
            if (p.parent_path().has_parent_path()) {
                dirs.push_back(p.parent_path().parent_path());
                dirs.push_back(p.parent_path().parent_path() / "result" / "std");
            }
        }
    }
    auto cwd = std::filesystem::current_path();
    dirs.push_back(cwd);
    dirs.push_back(cwd / "result" / "std");
    dirs.push_back(cwd / "std");

    auto exeDir = exeDirPath();
    dirs.push_back(exeDir / "std");
    dirs.push_back(exeDir / "libs");
    dirs.push_back(exeDir.parent_path() / "std");
    dirs.push_back(exeDir.parent_path().parent_path() / "result" / "std");
    dirs.push_back(exeDir.parent_path() / "lib" / "ulang" / "std");
    dirs.push_back(exeDir.parent_path() / "lib" / "ulang" / "libs");

    if (const char* libEnv = std::getenv("ULANG_LIB_PATH"); libEnv && *libEnv) {
#ifdef _WIN32
        const char sep = ';';
#else
        const char sep = ':';
#endif
        std::string cur;
        for (const char* q = libEnv; ; ++q) {
            if (*q == '\0' || *q == sep) {
                if (!cur.empty()) dirs.emplace_back(cur);
                cur.clear();
                if (*q == '\0') break;
            } else {
                cur.push_back(*q);
            }
        }
    }

#ifdef _WIN32
    if (const char* localApp = std::getenv("LOCALAPPDATA"); localApp && *localApp) {
        dirs.push_back(std::filesystem::path(localApp) / "ULangLibs" / "libs");
        dirs.push_back(std::filesystem::path(localApp) / "ULangLibs" / "std");
    }
    if (const char* userProf = std::getenv("USERPROFILE"); userProf && *userProf) {
        dirs.push_back(std::filesystem::path(userProf) / ".ulang" / "libs");
    }
#else
    if (const char* xdgData = std::getenv("XDG_DATA_HOME"); xdgData && *xdgData) {
        dirs.push_back(std::filesystem::path(xdgData) / "ULangLibs" / "libs");
    }
    if (const char* home = std::getenv("HOME"); home && *home) {
        dirs.push_back(std::filesystem::path(home) / ".local" / "share" / "ULangLibs" / "libs");
        dirs.push_back(std::filesystem::path(home) / ".ulang" / "libs");
    }
#endif

    const char* progData = std::getenv("ProgramData");
    if (progData && *progData) {
        dirs.push_back(std::filesystem::path(progData) / "ULangLibs" / "std");
        dirs.push_back(std::filesystem::path(progData) / "ULangLibs" / "libs");
    }
#ifdef _WIN32
    dirs.push_back(std::filesystem::path("C:/ProgramData/ULangLibs/std"));
    dirs.push_back(std::filesystem::path("C:/ProgramData/ULangLibs/libs"));
    dirs.push_back(std::filesystem::path("C:/Program Files/ULang++ 2.4.4/std"));
#else
    dirs.push_back(std::filesystem::path("/usr/local/lib/ulang/std"));
    dirs.push_back(std::filesystem::path("/usr/local/lib/ulang/libs"));
    dirs.push_back(std::filesystem::path("/usr/lib/ulang/std"));
    dirs.push_back(std::filesystem::path("/usr/local/share/ULangLibs/std"));
    dirs.push_back(std::filesystem::path("/usr/local/share/ULangLibs/libs"));
    dirs.push_back(std::filesystem::path("/var/lib/ULangLibs/std"));
    dirs.push_back(std::filesystem::path("/var/lib/ULangLibs/libs"));
#endif
    return dirs;
}

std::optional<std::string> resolveDll(const std::string& modulePath,
                                      const std::string& fromFile,
                                      const std::string& ext) {
    std::string p = modulePath;
    while (!p.empty() && std::isspace(static_cast<unsigned char>(p.front()))) p.erase(p.begin());
    while (!p.empty() && std::isspace(static_cast<unsigned char>(p.back()))) p.pop_back();
    if (p.size() >= 2 && p.front() == '"' && p.back() == '"') p = p.substr(1, p.size() - 2);
    if (p.empty()) return std::nullopt;

    std::string rel;
    if ((p.size() >= 4 && p.compare(p.size() - 4, 4, ".dll") == 0) ||
        (p.size() >= 3 && p.compare(p.size() - 3, 3, ".so") == 0)) {
        rel = p;
    } else if (p.rfind("std.", 0) == 0 || p.rfind("std/", 0) == 0) {
        std::string sub = p.substr(4);
        for (char& c : sub) if (c == '.') c = '/';
        rel = sub + ext;
    } else if (p.find('/') == std::string::npos && p.find('\\') == std::string::npos) {
        std::string sub = p;
        for (char& c : sub) if (c == '.') c = '/';
        rel = sub + ext;
    } else {
        return std::nullopt;
    }

    auto dirs = dllSearchDirs(fromFile);
    std::unordered_set<std::string> seen;
    std::vector<std::string> candidates = {rel, "std/" + rel};
    if (rel.find('/') == std::string::npos && rel.find('\\') == std::string::npos &&
        rel.size() > ext.size() && rel.compare(rel.size() - ext.size(), ext.size(), ext) == 0) {
        std::string pkg = rel.substr(0, rel.size() - ext.size());
        candidates.push_back(pkg + "/" + pkg + ext);
        candidates.push_back(pkg + "/lib" + ext);
        candidates.push_back(pkg + "/init" + ext);
        candidates.push_back(pkg + "/__init__" + ext);
    }
    for (const auto& dir : dirs) {
        std::error_code ec;
        for (const auto& relCand : candidates) {
            auto abs = std::filesystem::weakly_canonical(dir / relCand, ec);
            if (ec) continue;
            std::string s = abs.string();
            if (!seen.insert(s).second) continue;
            if (std::filesystem::is_regular_file(abs, ec)) {
                std::string meta;
                if (extractMetadataFromPE(s, meta)) {
                    return s;
                }
            }
        }
    }
    return std::nullopt;
}

std::optional<std::string> findStdDllDir(const std::string& fromFile, const std::string& ext) {
    auto dirs = dllSearchDirs(fromFile);
    for (const auto& dir : dirs) {
        std::error_code ec;
        if (std::filesystem::is_regular_file(dir / ("base64" + ext), ec) ||
            std::filesystem::is_regular_file(dir / ("json" + ext), ec)) {
            return std::filesystem::weakly_canonical(dir, ec).string();
        }
    }
    return std::nullopt;
}

std::vector<std::string> findRuntimeDllDirs(const std::string& fromFile, const std::string& /*ext*/) {
    std::vector<std::string> out;
    std::unordered_set<std::string> seen;
    auto pushDir = [&](const std::filesystem::path& p) {
        std::error_code ec;
        if (!std::filesystem::is_directory(p, ec)) return;
        auto abs = std::filesystem::weakly_canonical(p, ec);
        if (ec) return;
        std::string s = abs.string();
        if (seen.insert(s).second) out.push_back(s);
    };
    auto dirs = dllSearchDirs(fromFile);
    for (const auto& d : dirs) {
        pushDir(d);
        std::error_code ec;
        if (std::filesystem::is_directory(d, ec)) {
            for (const auto& entry : std::filesystem::directory_iterator(d, ec)) {
                if (entry.is_directory(ec)) {
                    pushDir(entry.path());
                }
            }
        }
    }
    return out;
}

bool loadDllModule(const std::shared_ptr<ast::Program>& prog,
                   const std::string& dllPath,
                   const std::string& modBind) {
    if (!prog) return false;
    std::string meta;
    if (!extractMetadataFromPE(dllPath, meta)) return false;

    std::unordered_set<std::string> existingStructs;
    std::unordered_set<std::string> existingEnums;
    for (const auto& st : prog->statements) {
        if (auto* sd = dynamic_cast<const ast::StructDeclaration*>(st.get())) existingStructs.insert(sd->name);
        if (auto* ed = dynamic_cast<const ast::EnumDeclaration*>(st.get())) existingEnums.insert(ed->name);
    }

    std::string dllFileName = std::filesystem::path(dllPath).filename().string();
    std::istringstream is(meta);
    std::string line;
    while (std::getline(is, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        auto cols = splitTab(line);
        if (cols.empty()) continue;

        if (cols[0] == "DLL" && cols.size() >= 2) {
            dllFileName = cols[1];
        } else if (cols[0] == "STRUCT" && cols.size() >= 2) {
            if (!existingStructs.insert(cols[1]).second) continue;
            auto sd = std::make_shared<ast::StructDeclaration>();
            sd->name = cols[1];
            sd->isPublic = true;
            for (size_t i = 2; i < cols.size(); ++i) {
                size_t c = cols[i].find(':');
                if (c == std::string::npos) continue;
                auto sf = std::make_shared<ast::StructField>();
                sf->name = cols[i].substr(0, c);
                sf->typeAnnotation = makeAnnot(cols[i].substr(c + 1));
                sd->fields.push_back(sf);
            }
            prog->statements.push_back(sd);
        } else if (cols[0] == "ENUM" && cols.size() >= 2) {
            if (!existingEnums.insert(cols[1]).second) continue;
            auto ed = std::make_shared<ast::EnumDeclaration>();
            ed->name = cols[1];
            ed->isPublic = true;
            for (size_t i = 2; i < cols.size(); ++i) {
                size_t eq = cols[i].find('=');
                auto ev = std::make_shared<ast::EnumVariant>();
                if (eq == std::string::npos) {
                    ev->name = cols[i];
                } else {
                    ev->name = cols[i].substr(0, eq);
                    auto il = std::make_shared<ast::IntegerLiteral>();
                    il->value = std::stoll(cols[i].substr(eq + 1));
                    il->token.literal = cols[i].substr(eq + 1);
                    ev->value = il;
                }
                ed->variants.push_back(ev);
            }
            prog->statements.push_back(ed);
        } else if (cols[0] == "CONST" && cols.size() >= 4 && cols[2] == "int") {
            auto vd = std::make_shared<ast::VarDeclaration>();
            vd->name = std::make_shared<ast::Identifier>();
            vd->name->value = cols[1];
            vd->isConst = true;
            auto il = std::make_shared<ast::IntegerLiteral>();
            il->value = std::stoll(cols[3]);
            il->token.literal = cols[3];
            vd->value = il;
            prog->statements.push_back(vd);
        } else if (cols[0] == "FUNC" && cols.size() >= 3) {
            auto fn = std::make_shared<ast::FuncDeclaration>();
            fn->name = cols[1];
            fn->moduleName = modBind;
            fn->isPublic = true;
            fn->isExternDll = true;
            fn->externDllName = dllFileName;
            fn->externExportName = cols[1];
            if (cols[2] != "void") {
                fn->returnType = makeAnnot(cols[2]);
            }
            for (size_t i = 3; i < cols.size(); ++i) {
                size_t c = cols[i].find(':');
                if (c == std::string::npos) continue;
                auto p = std::make_shared<ast::FuncParam>();
                p->name = cols[i].substr(0, c);
                p->typeAnnotation = makeAnnot(cols[i].substr(c + 1));
                fn->params.push_back(p);
            }
            prog->statements.push_back(fn);
        }
    }
    return true;
}

namespace {

std::string builtinModuleName(const std::string& modulePath) {
    if (modulePath.rfind("std.", 0) == 0) return modulePath.substr(4);
    if (modulePath.rfind("std/", 0) == 0) return modulePath.substr(4);
    return modulePath;
}

} // namespace

bool isPureBuiltinStdModule(const std::string& modulePath) {
    static const std::unordered_set<std::string> kBuiltins = {
        "std.cpu", "std.mem", "std.math", "std.list",
        "std.env", "std.process", "std.cli"
    };
    return kBuiltins.count(modulePath) > 0;
}

bool isBuiltinStdModule(const std::string& modulePath) {
    const std::string name = builtinModuleName(modulePath);
    if (name.empty()) return false;
    const auto& mods = ulang::typecheck::getModuleMembers();
    return mods.find(name) != mods.end();
}

} // namespace ulang::mod
