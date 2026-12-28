#include "files.hpp"
#include <cstdio>
#include <cerrno>
#include <cstring>

namespace mh {
namespace {
using Result=TransferResult;
bool eraseIfPresent(const char* path) {
    return std::remove(path)==0 || errno==ENOENT;
}
Result readSlot(const char* path,unsigned char* slot) {
    FILE* f=std::fopen(path,"rb");
    if(!f)return errno==ENOENT?Result::Missing:Result::Failure;
    bool exact=std::fread(slot,1,SaveSize,f)==SaveSize && std::fgetc(f)==EOF;
    bool ok=!std::ferror(f);
    if(std::fclose(f)!=0 || !ok)return Result::Failure;
    return exact?Result::Success:Result::Invalid;
}
}
TransferResult Files::read(App& app,const char* path) {
    unsigned char slot[SaveSize];
    auto status=readSlot(path,slot);
    if(status!=Result::Success)return status;
    return app.load(slot,sizeof slot)?Result::Success:Result::Invalid;
}
Files::Status Files::restore(App& app) {
    fromTemp=false;
    auto main=read(app,mainPath);
    if((validMain=main==Result::Success))return Status::Current;
    auto backup=read(app,backupPath);
    if(backup==Result::Success)return Status::Backup;
    auto temp=read(app,tempPath);
    if((fromTemp=temp==Result::Success))return Status::Backup;
    return main==Result::Missing && backup==Result::Missing && temp==Result::Missing?
        Status::Fresh:Status::Damaged;
}
bool Files::write(const Game& game,bool keepExisting) {
    unsigned char slot[SaveSize];
    if(!encode(game,slot,SaveSize))return false;
    return commit(slot,SaveSize,keepExisting);
}
bool Files::commit(const void* data,size_t length,bool keepExisting) {
    if(!length)return false;
    auto slot=static_cast<const unsigned char*>(data);
    // If the last startup recovered only a .tmp file, protect it from the
    // next fopen("wb") even when the card runs out of space immediately.
    if(fromTemp) {
        if(!eraseIfPresent(backupPath) || std::rename(tempPath,backupPath))return false;
        fromTemp=false;
    }
    if(keepExisting) {
        FILE* prev=std::fopen(mainPath,"rb");
        if(!prev && errno!=ENOENT)return false;
        validMain=prev!=nullptr;
        if(prev)std::fclose(prev);
    }
    FILE* f=std::fopen(tempPath,"wb");
    if(!f)return false;
    bool ok=std::fwrite(slot,1,length,f)==length && std::fflush(f)==0;
    if(std::fclose(f)!=0)ok=false;
    if(ok) {
        FILE* verify=std::fopen(tempPath,"rb");
        if(!verify)ok=false;
        else {
            unsigned char chunk[512];
            for(size_t i=0;ok && i<length;i+=sizeof chunk) {
                size_t n=length-i<sizeof chunk?length-i:sizeof chunk;
                ok=std::fread(chunk,1,n,verify)==n && !std::memcmp(slot+i,chunk,n);
            }
            if(std::fgetc(verify)!=EOF || std::ferror(verify))ok=false;
            if(std::fclose(verify)!=0)ok=false;
        }
    }
    rotated=false;
    if(ok && validMain) {
        ok=eraseIfPresent(backupPath) && std::rename(mainPath,backupPath)==0;
        if(ok){rotated=true;validMain=false;}
    } else if(ok)ok=eraseIfPresent(mainPath);
    if(ok)ok=std::rename(tempPath,mainPath)==0;
    if(!ok) {
        eraseIfPresent(tempPath);
        if(rotated)validMain=std::rename(backupPath,mainPath)==0;
        return false;
    }
    validMain=true;
    return true;
}
void Files::rollback() {
    // Restore the prior undo point if the main slot could not be replaced.
    if(!eraseIfPresent(mainPath))return;
    validMain=rotated && std::rename(backupPath,mainPath)==0;
}
bool Files::flush(App& app) {
    if(!app.dirty)return true;
    const bool ok=write(app.game);
    app.saved(ok);
    return ok;
}
void Files::transfer(App& app,const char* input,Files& exported,Files& recovery,Files* table) {
    switch(app.transfer) {
    case Transfer::None:return;
    case Transfer::Csv: {
        static char csv[CsvCapacity];
        const int n=app.game.csv(csv,CsvCapacity);
        const bool written=table && n && table->commit(csv,size_t(n),true);
        app.transferResult(written?Result::Success:Result::Failure);
        return;
    }
    case Transfer::Export:
        app.transferResult(exported.write(app.game,true)?Result::Success:Result::Failure);
        return;
    case Transfer::Import:case Transfer::Undo: {
        unsigned char slot[SaveSize];
        const bool undo=app.transfer==Transfer::Undo;
        auto status=readSlot(undo?recovery.mainPath:input,slot);
        if(undo && status==Result::Missing)status=readSlot(recovery.backupPath,slot);
        app.transferResult(status,slot,sizeof slot);
        return;
    }
    case Transfer::Apply:
        if(app.page==Page::ConfirmImport && recovery.write(app.game,true)) {
            if(write(app.incoming)) {
                app.transferResult(Result::Success);
                return;
            }
            recovery.rollback();
        }
        app.transferResult(Result::Failure);
        return;
    }
}
} // namespace mh
