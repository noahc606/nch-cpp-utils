#pragma once
#include <string>

/**
 * @brief The Recycle Bin half of FsUtils::moveToTrash.
 *
 * The real one needs ole32, shell32 and uuid linked, which nothing else in this library does, so it only exists
 * when the project linking them also defines NCH_WIN_RECYCLE_BIN (CMake: target_compile_definitions(... NCH_WIN_RECYCLE_BIN=1)).
 * Without it - or on any other OS - moveToRecycleBin is a stub that logs an error and moves nothing.
 */
namespace nch { class FsWinRecycleBin {
public:
    /**
     * @brief Recycle 'path' through IFileOperation, aborting if the shell would destroy it instead (too big for the
     *        Recycle Bin, a drive it doesn't cover).
     * @return Whether it was recycled. Never deletes anything.
     */
    static bool moveToRecycleBin(const std::string& path);
private:
    //The IFileOperation progress sink that aborts any delete the Recycle Bin wouldn't take.
    struct Sink;
};}
