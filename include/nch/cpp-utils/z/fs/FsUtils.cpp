#include "FsUtils.h"
#include <errno.h>
#include <functional>
#include <set>
#include <sstream>
#include <unistd.h>
#include "FilePath.h"
#include "FsWinRecycleBin.h"
#include "nch/cpp-utils/log.h"
#include "nch/cpp-utils/string-utils.h"


#if ( defined(_WIN32) || defined(WIN32) )
    #include "direct.h"
    #include "fileapi.h"
    #include <windows.h>
#elif ( defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__)) )
    #include <cstdlib>
    #include <ctime>
    #include <dirent.h>
    #include <fcntl.h>
    #include <sys/stat.h>
#endif

using namespace nch;

bool FsUtils::logWarnings = false;

bool FsUtils::createDir(std::string path) {
    //If dir exists, OK
    if(dirExists(path)) {
        return true;
    }

    // Make the directory...
    // ...for Windows
    #if ( defined(_WIN32) || defined(WIN32) )
        BOOL ret = CreateDirectoryA(path.c_str(), NULL);
        if(ret) {
            return true;
        } else {
			Log::error(__PRETTY_FUNCTION__, "windows.h CreateDirectory returned %d", ret);
            return false;
        }
    // ...for Linux and macOS
    #elif ( defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__)) )
		#if defined(_POSIX_VERSION)
			int ret = mkdir(path.c_str(), 0775);
            if(ret==0) {
                return true;
            } else {
			    Log::error(__PRETTY_FUNCTION__, "POSIX mkdir returned %d, errno is %d", ret, errno);
                return false;
            }
		#else
			Log::error(__PRETTY_FUNCTION__, "POSIX version undefined for this Unix OS, could not create directory");
		#endif
    // ...for something else? -> Error
    #else
		Log::error(__PRETTY_FUNCTION__, "Unknown operating system, could not create directory");
    #endif

    return false;
}

bool FsUtils::pathExists(std::string path)
{
    if(path.size()==0) return true;

    //Check if the path at 'path' exists...
    #if ( defined(_WIN32) || defined(WIN32) )
        // ...for Windows
        DWORD attrs = GetFileAttributesA(path.c_str());
        if(attrs!=INVALID_FILE_ATTRIBUTES) {
            return true;
        } else {
            return false;
        }
    #elif ( defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__)) )
        // ...for Unix
		#if ( defined(_POSIX_VERSION) )
            // ...If POSIX supported (unistd.h)
            struct stat sb;
            if(stat(path.c_str(), &sb)==0) {
                if( !((sb.st_mode&S_IFMT)==S_IFDIR) && !(sb.st_mode&S_IFREG) ) {
                    return false;
                }
                return true;
            }
		#else
            // ...Unix but POSIX unsupported
		    nch::Log::error(__PRETTY_FUNCTION__, "POSIX seemingly unsupported for this Unix OS, returning false");
		#endif
    #else
        // ...Not on Windows/Unix -> Error
		nch::Log::error(__PRETTY_FUNCTION__, "Unknown operating system, returning false. Are you on Windows/Unix?");
    #endif
        
    return false;
}

/// @brief Searches for a file at the given 'path' and returns true if it was found, false if not.
/// @param path The path of the potential file to look for.
/// @return Whether or not a file at 'path' exists.
bool FsUtils::fileExists(std::string path)
{
    if(!pathExists(path)) return false;

    #if ( defined(_WIN32) || defined(WIN32) )
        DWORD attrs = GetFileAttributesA(path.c_str());
	    bool isDir = attrs&FILE_ATTRIBUTE_DIRECTORY;
        return (!isDir);
    #elif ( defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__)) )
        struct stat sb;
        if((stat(path.c_str(), &sb)==0)) {
            return (sb.st_mode&S_IFREG);
        }
    #endif

    return false;
}

/// @brief Searches for a directory at the given 'path' and returns true if it was found, false if not.
/// @param path The path of the potential directory to look for.
/// @return Whether or not a directory at 'path' exists.
bool FsUtils::dirExists(std::string path)
{
    if(!pathExists(path)) return false;

    #if ( defined(_WIN32) || defined(WIN32) )
        DWORD attrs = GetFileAttributesA(path.c_str());
        return attrs&FILE_ATTRIBUTE_DIRECTORY;
    #elif ( defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__)) )
        struct stat sb;
        if(stat(path.c_str(), &sb)==0) {
            if((sb.st_mode&S_IFMT)==S_IFDIR)
                return true;
        }
    #endif

    return false;
}

int64_t FsUtils::getLastModifiedTimeNS(std::string path)
{
    #if ( defined(_WIN32) || defined(WIN32) )
        WIN32_FILE_ATTRIBUTE_DATA fad;
        if(!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &fad)) return -1;
        //FILETIME counts 100ns intervals since 1601-01-01
        uint64_t ft = ((uint64_t)fad.ftLastWriteTime.dwHighDateTime<<32) | fad.ftLastWriteTime.dwLowDateTime;
        return ((int64_t)ft-116444736000000000LL)*100;
    #elif ( defined(__APPLE__) && defined(__MACH__) )
        struct stat sb;
        if(stat(path.c_str(), &sb)!=0) return -1;
        return (int64_t)sb.st_mtimespec.tv_sec*1000000000LL + sb.st_mtimespec.tv_nsec;
    #elif ( defined(__unix__) || defined(__unix) )
        struct stat sb;
        if(stat(path.c_str(), &sb)!=0) return -1;
        return (int64_t)sb.st_mtim.tv_sec*1000000000LL + sb.st_mtim.tv_nsec;
    #else
        nch::Log::error(__PRETTY_FUNCTION__, "Unknown operating system, returning -1. Are you on Windows/Unix?");
        return -1;
    #endif
}

/// @brief Searches for a symlink at the given 'path' and returns true if it was found, false if not.
/// @param path The path of the potential symlink to look for.
/// @return Whether or not a symlink at 'path' exists.
bool FsUtils::symlinkExists(std::string path)
{
    if(!pathExists(path)) return false;

    //Remove all trailing slashes at the end of 'path'
    int count = 0;
    for(int i = path.size()-1; i>=0; i--) {
        if(path[i]=='/' || path[i]=='\\') {
            count++;
        } else {
            break;
        }
    }
    path = path.substr(0, path.size()-count);    

    #if ( defined(_WIN32) || defined(WIN32) )
        DWORD attrs = GetFileAttributesA(path.c_str());
        return attrs&FILE_ATTRIBUTE_REPARSE_POINT;
    #elif ( defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__)) )
        struct stat sb;
        if((lstat(path.c_str(), &sb)==0)) {
            return S_ISLNK(sb.st_mode);
        }
    #endif

    return false;
}

std::vector<std::string> FsUtils::lsx(std::string dirPath, ListSettings& lise)
{
    if(dirPath=="") dirPath = ".";

    //Result to be returned
    std::vector<std::string> res;
    if(!dirExists(dirPath)) return res;

    #if ( defined(_WIN32) || defined(WIN32) )
        HANDLE hFind;
        WIN32_FIND_DATAA winFindData;
	    std::string wildcardPath = dirPath+"/*";
        if( (hFind = FindFirstFileA(wildcardPath.c_str(), &winFindData))!=INVALID_HANDLE_VALUE ) {
            do {
		        std::string entry = winFindData.cFileName;
                tryAddToDirentList(dirPath, res, entry, lise);
            } while(FindNextFileA(hFind, &winFindData)!=0);
            FindClose(hFind);
        }
    #elif ( defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__)) )
        //Open this directory...
        DIR* dir = opendir(dirPath.c_str());
        if(dir!=NULL) {
            //Go through all the entries of this directory...
            struct dirent* ent;
            while((ent = readdir(dir))!=NULL) {
		        std::string entry = ent->d_name;
                tryAddToDirentList(dirPath, res, entry, lise);
            }
            
            if(closedir(dir)==-1) {
                if(logWarnings) Log::warn(__PRETTY_FUNCTION__, "Failed to close directory \"%s\" after operation", dirPath.c_str());
            }
        } else {
            Log::error(__PRETTY_FUNCTION__, "Could not open directory \"%s\", returning empty vector", dirPath.c_str());
        }
    #endif

    return res;
}

std::vector<std::string> FsUtils::ls(std::string dirPath, int maxItemsToList)
{
    ListSettings lise;
    lise.maxItemsToList = maxItemsToList;
    return lsx(dirPath, lise);
}
std::vector<std::string> FsUtils::ls(std::string dirPath)
{
    return ls(dirPath, 1024);
}

std::vector<std::string> FsUtils::getDirContents(std::string dirPath, ListSettings& lise, RecursionSettings& rese)
{
    //Result to be returned
    std::vector<std::string> res;

    //Go through all the entries of this directory...
    std::vector<std::string> lsRes;
    lsRes = lsx(dirPath, lise);
    for(int i = 0; i<lsRes.size(); i++) {
        std::string entpath;
        if(dirPath.size()>0) {
            entpath = dirPath+"/"+lsRes[i];
        } else {
            entpath = lsRes[i];
        }

        //If doing recursive listing, add everything within any dir we come across.
        std::vector<std::string> subDirContents;
        if(rese.recursiveSearch && dirExists(entpath) && rese.numLayersDown<rese.maxLayersDown) {
            bool shouldSkip = false;
            for(int j = 0; j<rese.skippedDirPaths.size() && !shouldSkip; j++) {
                if(dirPath==rese.skippedDirPaths[j]) { shouldSkip = true; }
            }

            if(!shouldSkip) {
                ListSettings liseNew = lise; liseNew.maxItemsToList = lise.maxItemsToList-res.size();
                RecursionSettings reseNew = rese; reseNew.numLayersDown++;

                subDirContents = getDirContents(entpath, liseNew, reseNew);
            }
        }

        //Add this entry
        if(res.size()<lise.maxItemsToList) {
            res.push_back(entpath);
	    }
        //Add everything in subDirContents.
        for(int i = 0; i<subDirContents.size(); i++) {
            if(res.size()<lise.maxItemsToList) {
                res.push_back(subDirContents[i]);
            }
        }
    }

    return res;
}

std::vector<std::string> FsUtils::getDirContents(std::string dirPath, ListSettings& lise) { RecursionSettings rese; return getDirContents(dirPath, lise, rese); }
std::vector<std::string> FsUtils::getDirContents(std::string dirPath) { ListSettings lise; return getDirContents(dirPath, lise); }

std::vector<std::string> FsUtils::getManyDirContents(std::vector<std::string> dirPaths, ListSettings& lise, RecursionSettings& rese)
{
    std::set<std::string> res;
    
    //Loop through all dirPaths
    for(int i = 0; i<dirPaths.size(); i++) {
        //Loop through this dirPath's list of strings.
        auto gdc = getDirContents(dirPaths[i], lise, rese);
        for(std::string s : gdc) {
            res.insert(s);
        }
    }

    //Return the final list
    std::vector<std::string> ret; ret.reserve(res.size());
    for(auto s : res) ret.push_back(s);
    return ret;
}

std::string FsUtils::getPathWithInferredExtension(std::string path) {
    FilePath pfp(path);
    path = pfp.get();
    
    int i = -1;
    for(i = path.size()-1; i>=0; i--) {
        if(path[i]=='/') { break; }
    }

    std::vector<std::string> dirFileList;
    ListSettings lise;      lise.includeDirs = false;
    RecursionSettings rese; rese.recursiveSearch = false;
    if(i==-1) { dirFileList = getDirContents("", lise, rese); }
    else      { dirFileList = getDirContents(path.substr(0, i), lise, rese);}

    std::string res = "?null?";
    int count = 0;
    for(std::string f : dirFileList) {
        FilePath fp(f);
        std::string ext = fp.getExtension();
        std::string potentialFile = path+"."+ext;
        if(ext=="") potentialFile = path;
        if(path==fp.getWithoutExtension() && fileExists(potentialFile)) {
            res = potentialFile;
            count++;
        }
    }

    if(count==0) {
        res = "?null?";
    }

    if(logWarnings && count>1) Log::warnv(__PRETTY_FUNCTION__, "returning "+res, "Found %d possible matches for \"%s\"", count, path.c_str());
    if(res=="?null?") {
        throw std::logic_error(StringUtils::cat("Found no files matching the provided path \"", path, "\""));
    }
    return res;
}
std::string FsUtils::getPathWithRequiredExtension(std::string path, std::string ext) {
    FilePath pfp(path);
    path = pfp.get();

    std::string potentialFile = path;
    if(ext!="") { potentialFile = path+"."+ext; }
    if(!fileExists(potentialFile)) {
        throw std::logic_error(StringUtils::cat("Found no file matching the provided path \"", path, "\" with extension \"", ext, "\""));
    }
    return potentialFile;
}
bool FsUtils::moveToTrash(std::string path)
{
    #if ( defined(_WIN32) || defined(WIN32) )
        return FsWinRecycleBin::moveToRecycleBin(path);
    #elif ( defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__)) )
        //"dir/" must trash "dir" itself.
        while(path.size()>1 && path.back()=='/') path.pop_back();
        struct stat itemSt;
        if(path.empty() || lstat(path.c_str(), &itemSt)!=0) return false;

        //Absolute, through the parent's real path but not the item's own: a symlink is trashed as the link.
        size_t slash = path.rfind('/');
        std::string base = (slash==std::string::npos) ? path : path.substr(slash+1);
        if(base=="." || base==".." || path=="/") return false;
        char* rp = realpath(getParentPath(path).c_str(), nullptr);
        if(rp==nullptr) return false;
        std::string parent = rp;
        free(rp);
        std::string absPath = (parent=="/") ? "/"+base : parent+"/"+base;

        return moveToUnixTrash(absPath, (uint64_t)itemSt.st_dev);
    #else
        Log::error(__PRETTY_FUNCTION__, "Unknown operating system, nothing was moved");
        return false;
    #endif
}

void FsUtils::setLogWarnings(bool lw) {
    logWarnings = lw;
}

bool FsUtils::tryAddToDirentList(std::string dirPath, std::vector<std::string>& vec, std::string ent, ListSettings& lise)
{
    /* Prelims */
    //If we are about to exceed the maxItemsToList, stop.
    if(vec.size()>=lise.maxItemsToList) return false;
    //If this is the "." or ".." directory, stop.
    if(ent=="." || ent=="..") return false;

    /* Default ls behavior */
    //Simply list dirs and files without checking their type
    if(lise.includeDirs && lise.includeFiles && lise.includeHiddenEntries && !lise.excludeSymlinkDirs) {
        vec.push_back(ent);
        return true;
    }

    /* Custom ls behavior */
    //Build full path of dir entry
    std::string entpath = dirPath+"/"+ent;
    //Exclude hidden entries if necessary
    if(!lise.includeHiddenEntries && ent[0]=='.') {
        return false;
    }

    //If including dirs...
    if(lise.includeDirs && dirExists(entpath)) {
        if(lise.excludeSymlinkDirs) {
            if(!symlinkExists(entpath)) {
                vec.push_back(ent);
                return true;
            }
        } else {
            vec.push_back(ent);
            return true;    
        }
    }
    //If including files...
    if(lise.includeFiles && fileExists(entpath)) {
        vec.push_back(ent);
        return true;
    }

    //If neither...?
    return false;
}
bool FsUtils::moveToUnixTrash(const std::string& absPath, uint64_t dev)
{
    #if ( defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__)) )
        std::string base = absPath.substr(absPath.rfind('/')+1);

        #if ( defined(__APPLE__) && defined(__MACH__) )
            //Finder's trash keeps no info files: just a free name in ~/.Trash, on the item's own volume.
            const char* home = getenv("HOME");
            if(home==nullptr || home[0]!='/') return false;
            std::string trash = std::string(home)+"/.Trash";
            struct stat ts;
            if(stat(trash.c_str(), &ts)!=0 || !S_ISDIR(ts.st_mode) || (uint64_t)ts.st_dev!=dev) return false;
            for(int i = 1; i<10000; i++) {
                std::string dest = trash+"/"+((i==1) ? base : StringUtils::cat(base, " ", i));
                struct stat ds;
                if(lstat(dest.c_str(), &ds)==0) continue;
                return rename(absPath.c_str(), dest.c_str())==0;
            }
            return false;
        #else
            std::string trash, topDir;
            if(!findTrashDir(absPath, dev, trash, topDir)) return false;

            //Path= is relative to the mount for a mount's own trash, absolute for the home trash.
            std::string infoPath = absPath;
            if(!topDir.empty()) infoPath = absPath.substr((topDir=="/") ? 1 : topDir.size()+1);
            char date[32];
            time_t now = time(nullptr);
            struct tm lt;
            localtime_r(&now, &lt);
            strftime(date, sizeof(date), "%Y-%m-%dT%H:%M:%S", &lt);
            std::string info = StringUtils::cat("[Trash Info]\nPath=", percentEncodePath(infoPath), "\nDeletionDate=", date, "\n");

            //A name is claimed by creating its .trashinfo exclusively, before anything moves (the spec's rule).
            for(int i = 1; i<10000; i++) {
                std::string name = (i==1) ? base : StringUtils::cat(base, ".", i);
                std::string infoFile = trash+"/info/"+name+".trashinfo";
                std::string dest = trash+"/files/"+name;
                int fd = open(infoFile.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
                if(fd<0) {
                    if(errno==EEXIST) continue;
                    return false;
                }
                struct stat ds;
                bool taken = lstat(dest.c_str(), &ds)==0;
                bool written = !taken && write(fd, info.data(), info.size())==(ssize_t)info.size();
                close(fd);
                if(taken) { unlink(infoFile.c_str()); continue; }
                //rename() never copies: across filesystems it fails (EXDEV) and the item stays put.
                if(!written || rename(absPath.c_str(), dest.c_str())!=0) {
                    unlink(infoFile.c_str());
                    return false;
                }
                return true;
            }
            return false;
        #endif
    #else
        return false;
    #endif
}
bool FsUtils::findTrashDir(const std::string& absPath, uint64_t dev, std::string& outTrash, std::string& outTopDir)
{
    #if ( defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__)) )
        //The home trash ($XDG_DATA_HOME/Trash), when the item shares its device.
        std::string dataHome = "";
        const char* xdg = getenv("XDG_DATA_HOME");
        const char* home = getenv("HOME");
        if(xdg!=nullptr && xdg[0]=='/')        dataHome = xdg;
        else if(home!=nullptr && home[0]=='/') dataHome = std::string(home)+"/.local/share";
        uint64_t homeDev = 0;
        if(!dataHome.empty() && getNearestDevice(dataHome+"/Trash", homeDev) && homeDev==dev) {
            std::string trash = dataHome+"/Trash";
            if(!makePrivateDirs(trash+"/files") || !makePrivateDirs(trash+"/info")) return false;
            outTrash = trash;
            outTopDir = "";
            return true;
        }

        //Otherwise its mount's: the topmost directory still on the item's device.
        std::string topDir = getParentPath(absPath);
        while(topDir!="/") {
            std::string up = getParentPath(topDir);
            struct stat st;
            if(stat(up.c_str(), &st)!=0 || (uint64_t)st.st_dev!=dev) break;
            topDir = up;
        }
        std::string root = (topDir=="/") ? "" : topDir;
        std::string uid = StringUtils::cat((unsigned long)getuid());

        //An admin's $topdir/.Trash counts only as a real, sticky directory; failing that, $topdir/.Trash-$uid.
        std::vector<std::string> candidates;
        struct stat ats;
        std::string admin = root+"/.Trash";
        if(lstat(admin.c_str(), &ats)==0 && S_ISDIR(ats.st_mode) && (ats.st_mode & S_ISVTX)) candidates.push_back(admin+"/"+uid);
        candidates.push_back(root+"/.Trash-"+uid);
        for(const std::string& trash : candidates) {
            if(!makePrivateDirs(trash+"/files") || !makePrivateDirs(trash+"/info")) continue;
            struct stat ts;
            if(lstat(trash.c_str(), &ts)!=0 || !S_ISDIR(ts.st_mode) || ts.st_uid!=getuid() || (uint64_t)ts.st_dev!=dev) continue;
            outTrash = trash;
            outTopDir = topDir;
            return true;
        }
        return false;
    #else
        return false;
    #endif
}
bool FsUtils::makePrivateDirs(const std::string& path)
{
    #if ( defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__)) )
        struct stat st;
        for(size_t i = 1; i<=path.size(); i++) {
            if(i<path.size() && path[i]!='/') continue;
            std::string prefix = path.substr(0, i);
            if(mkdir(prefix.c_str(), 0700)==0 || errno==EEXIST) continue;
            //A directory we may not write in can still exist.
            if(stat(prefix.c_str(), &st)!=0 || !S_ISDIR(st.st_mode)) return false;
        }
        return stat(path.c_str(), &st)==0 && S_ISDIR(st.st_mode);
    #else
        return false;
    #endif
}
bool FsUtils::getNearestDevice(const std::string& path, uint64_t& outDev)
{
    #if ( defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__)) )
        std::string cur = path;
        while(true) {
            struct stat st;
            if(stat(cur.c_str(), &st)==0) {
                outDev = (uint64_t)st.st_dev;
                return true;
            }
            if(cur=="/" || cur==".") return false;
            cur = getParentPath(cur);
        }
    #else
        return false;
    #endif
}
std::string FsUtils::getParentPath(const std::string& path)
{
    size_t slash = path.rfind('/');
    if(slash==std::string::npos) return ".";
    if(slash==0) return "/";
    return path.substr(0, slash);
}
std::string FsUtils::percentEncodePath(const std::string& path)
{
    static const char* HEX = "0123456789ABCDEF";
    std::string ret;
    for(unsigned char c : path) {
        bool keep = (c>='A' && c<='Z') || (c>='a' && c<='z') || (c>='0' && c<='9') || c=='-' || c=='.' || c=='_' || c=='~' || c=='/';
        if(keep) { ret += (char)c; continue; }
        ret += '%';
        ret += HEX[c>>4];
        ret += HEX[c&15];
    }
    return ret;
}