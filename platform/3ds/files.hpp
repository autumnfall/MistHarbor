#pragma once
#include "app.hpp"

namespace mh {
// Names refer to one game-specific directory. The previous save remains recoverable
// if power is lost between writing the temp file and promoting it.
class Files {
    const char *mainPath,*backupPath,*tempPath;
    bool validMain=false,fromTemp=false,rotated=false;
    bool write(const Game& game,bool keepExisting=false);
    bool commit(const void* data,size_t length,bool keepExisting);
    void rollback();
    TransferResult read(App& app,const char* path);
public:
    Files(const char* main,const char* backup,const char* temp):
        mainPath(main),backupPath(backup),tempPath(temp) {}
    enum class Status { Fresh, Current, Backup, Damaged };
    Status restore(App& app);
    bool flush(App& app);
    void transfer(App& app,const char* input,Files& exported,Files& recovery,Files* table=nullptr);
};
} // namespace mh
