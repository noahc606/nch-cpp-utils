#include "FsWinRecycleBin.h"
#include "nch/cpp-utils/log.h"

#if ( defined(_WIN32) || defined(WIN32) ) && defined(NCH_WIN_RECYCLE_BIN)
    #include <windows.h>
    #include <shobjidl.h>
    //Vista+ IFileOperation flags, in case the toolchain's headers predate them.
    #ifndef FOFX_RECYCLEONDELETE
        #define FOFX_RECYCLEONDELETE 0x00080000
    #endif
    #ifndef FOFX_EARLYFAILURE
        #define FOFX_EARLYFAILURE 0x00100000
    #endif
#endif

using namespace nch;

#if ( defined(_WIN32) || defined(WIN32) ) && defined(NCH_WIN_RECYCLE_BIN)

//Owned by moveToRecycleBin's stack frame, which outlives the operation, so the refcount is only for show.
struct FsWinRecycleBin::Sink : public IFileOperationProgressSink {
    ULONG refs = 1;
    bool wouldDestroy = false;

    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if(riid==IID_IUnknown || riid==IID_IFileOperationProgressSink) {
            *ppv = static_cast<IFileOperationProgressSink*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    IFACEMETHODIMP_(ULONG) AddRef() override { return ++refs; }
    IFACEMETHODIMP_(ULONG) Release() override { return --refs; }

    //The one that matters. Without TSF_DELETE_RECYCLE_IF_POSSIBLE (0x80) the shell is about to destroy the item
    //(too big for the Recycle Bin, a drive it doesn't cover), so the whole operation is aborted instead.
    IFACEMETHODIMP PreDeleteItem(DWORD dwFlags, IShellItem*) override {
        if((dwFlags & 0x80)==0) { wouldDestroy = true; return E_ABORT; }
        return S_OK;
    }

    IFACEMETHODIMP StartOperations() override { return S_OK; }
    IFACEMETHODIMP FinishOperations(HRESULT) override { return S_OK; }
    IFACEMETHODIMP PreRenameItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    IFACEMETHODIMP PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    IFACEMETHODIMP PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    IFACEMETHODIMP PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    IFACEMETHODIMP PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    IFACEMETHODIMP PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    IFACEMETHODIMP PostDeleteItem(DWORD, IShellItem*, HRESULT, IShellItem*) override { return S_OK; }
    IFACEMETHODIMP PreNewItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    IFACEMETHODIMP PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) override { return S_OK; }
    IFACEMETHODIMP UpdateProgress(UINT, UINT) override { return S_OK; }
    IFACEMETHODIMP ResetTimer() override { return S_OK; }
    IFACEMETHODIMP PauseTimer() override { return S_OK; }
    IFACEMETHODIMP ResumeTimer() override { return S_OK; }
};

bool FsWinRecycleBin::moveToRecycleBin(const std::string& path)
{
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if(wlen<=1) return false;
    std::wstring wpath(wlen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, &wpath[0], wlen);
    //Absolute and backslashed, with no trailing separator: the form SHCreateItemFromParsingName takes.
    DWORD flen = GetFullPathNameW(wpath.c_str(), 0, nullptr, nullptr);
    if(flen==0) return false;
    std::wstring full(flen, L'\0');
    if(GetFullPathNameW(wpath.c_str(), flen, &full[0], nullptr)==0) return false;
    full.resize(wcslen(full.c_str()));
    while(full.size()>3 && full.back()==L'\\') full.pop_back();

    //Fine if this thread already has COM in the other model; only a call that took a reference gives one back.
    HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if(FAILED(hrInit) && hrInit!=RPC_E_CHANGED_MODE) return false;

    bool moved = false;
    Sink sink;
    IFileOperation* op = nullptr;
    IShellItem* item = nullptr;
    DWORD cookie = 0;
    DWORD flags = FOF_SILENT | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_NOCONFIRMMKDIR | FOFX_RECYCLEONDELETE | FOFX_EARLYFAILURE;
    if(SUCCEEDED(CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_ALL, IID_IFileOperation, (void**)&op))
    && SUCCEEDED(op->SetOperationFlags(flags))
    && SUCCEEDED(SHCreateItemFromParsingName(full.c_str(), nullptr, IID_IShellItem, (void**)&item))
    && SUCCEEDED(op->Advise(&sink, &cookie))) {
        if(SUCCEEDED(op->DeleteItem(item, nullptr)) && SUCCEEDED(op->PerformOperations())) {
            BOOL aborted = FALSE;
            moved = SUCCEEDED(op->GetAnyOperationsAborted(&aborted)) && !aborted && !sink.wouldDestroy;
        }
        op->Unadvise(cookie);
    }
    if(item!=nullptr) item->Release();
    if(op!=nullptr) op->Release();
    if(SUCCEEDED(hrInit)) CoUninitialize();

    //A "successful" recycle that left the item where it was didn't happen.
    return moved && GetFileAttributesW(full.c_str())==INVALID_FILE_ATTRIBUTES;
}

#else

bool FsWinRecycleBin::moveToRecycleBin(const std::string& path)
{
    Log::error(__PRETTY_FUNCTION__,
        "Built without the Recycle Bin (needs NCH_WIN_RECYCLE_BIN defined and ole32, shell32 and uuid linked): \"%s\" was left as is",
        path.c_str());
    return false;
}

#endif
