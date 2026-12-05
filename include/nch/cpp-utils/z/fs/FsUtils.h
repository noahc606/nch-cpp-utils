#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace nch { class FsUtils {
public:

    typedef struct ListSettings {
        bool includeDirs = true;            //Normal dirs
        bool includeFiles = true;           //Normal files
        bool includeHiddenEntries = true;   //Hidden dirs and files (filename starts with a ".");

        bool excludeSymlinkDirs = false;    //Directories symlinked to another location
        int maxItemsToList = 1024;
    } ListSettings;

    typedef struct RecursionSettings {
        bool recursiveSearch = false;
        std::vector<std::string> skippedDirPaths;
        int numLayersDown = 0;
        int maxLayersDown = 999;
    } RecursionSettings;

    static bool createDir(std::string path);
    static bool pathExists(std::string path);
    static bool dirExists(std::string dirPath);
    static bool fileExists(std::string rfPath);
    static bool symlinkExists(std::string lnkPath);
    /**
     * @brief When the file or dir at 'path' was last modified (following symlinks).
     * @return Nanoseconds since the Unix epoch, or -1 if 'path' doesn't exist or can't be read. Precision is whatever
     * the filesystem keeps (100ns on Windows), so only compare results with each other.
     */
    static int64_t getLastModifiedTimeNS(std::string path);
    static std::vector<std::string> lsx(std::string dirPath, ListSettings& lise);
    static std::vector<std::string> ls(std::string dirPath, int maxItemsToList);
    static std::vector<std::string> ls(std::string dirPath);
    static std::vector<std::string> getDirContents(std::string dirPath, ListSettings& lise, RecursionSettings& rese);
    static std::vector<std::string> getDirContents(std::string dirPath, ListSettings& lise);
    static std::vector<std::string> getDirContents(std::string dirPath);
    static std::vector<std::string> getManyDirContents(std::vector<std::string> dirPaths, ListSettings& lise, RecursionSettings& rese);
    static std::string getPathWithInferredExtension(std::string path);
    static std::string getPathWithRequiredExtension(std::string path, std::string ext);
    /**
     * @brief Move a file or directory to the OS's trash: the Recycle Bin on Windows (only when built with
     *        NCH_WIN_RECYCLE_BIN, see FsWinRecycleBin), the freedesktop.org trash on Linux and other Unixes (so a file
     *        manager can restore it), ~/.Trash on macOS.
     * @return Whether it was moved. This never deletes anything: when no trash can take it (a filesystem with no
     *         usable trash, a drive the Recycle Bin doesn't cover, an item too big for it) nothing is touched and
     *         false is returned.
     */
    static bool moveToTrash(std::string path);

    static void setLogWarnings(bool lw);
private:
    static bool tryAddToDirentList(std::string dirPath, std::vector<std::string>& vec, std::string ent, ListSettings& lise);
    //moveToTrash's Unix half (the Windows half is FsWinRecycleBin). 'absPath' is the item's absolute path, 'dev' the device it lives on.
    static bool moveToUnixTrash(const std::string& absPath, uint64_t dev);
    //The freedesktop.org trash for an item on device 'dev' (home trash first, then its mount's), with files/ and
    //info/ created. 'outTopDir' is what the .trashinfo Path is relative to, "" for the home trash's absolute one.
    static bool findTrashDir(const std::string& absPath, uint64_t dev, std::string& outTrash, std::string& outTopDir);
    //mkdir -p with each new directory 0700 (a trash is private). True if 'path' ends up a directory.
    static bool makePrivateDirs(const std::string& path);
    //The device of 'path', or of its nearest existing ancestor.
    static bool getNearestDevice(const std::string& path, uint64_t& outDev);
    //"/a/b" -> "/a", "/a" -> "/", "a" -> ".".
    static std::string getParentPath(const std::string& path);
    //A .trashinfo Path value: every byte but unreserved ones and '/' percent-encoded.
    static std::string percentEncodePath(const std::string& path);

    static bool logWarnings;
};}