#include "harbor.hpp"

// Standalone, read-only extractor for the offline log viewer. This target
// has no inputs from browser storage, clocks, networking or the game UI.
namespace {
using namespace mh;
uint8_t slot[SaveSize];
char report[CsvCapacity];
constexpr int MetaFields=12+Buildings+2+Sectors;
uint32_t summary[MetaFields+TideCount*3*3+4];
}
#define RECORD(name) extern "C" __attribute__((export_name(#name)))
RECORD(input) uint8_t* input() {return slot;}
RECORD(data) const char* data() {return report;}
RECORD(capacity) int capacity() {return CsvCapacity;}
RECORD(info) const uint32_t* info() {return summary;}
RECORD(readSave) int readSave(int n) {
    if(n!=SaveSize)return -1;
    Game g{};
    if(!decode(g,slot,n))return -1;
    const auto& m=g.meta;
    summary[0]=slot[4];
    summary[1]=m.voyages;summary[2]=m.wins;
    summary[3]=m.best;summary[4]=m.light;summary[5]=m.flags;
    summary[6]=m.completed();summary[7]=bitCount(m.plans);
    summary[8]=m.seals[0];summary[9]=m.seals[1];summary[10]=m.seals[2];
    summary[11]=m.grand;
    for(int j=0;j<Buildings;++j)summary[12+j]=m.rank(j);
    summary[12+Buildings]=m.heirlooms;
    for(int j=0;j<Sectors;++j)summary[13+Buildings+j]=m.relicWins[j];
    summary[13+Buildings+Sectors]=m.honors;
    const auto totals=m.career();
    int cursor=MetaFields;
    for(const auto& tide:totals.cells)for(const auto& cell:tide) {
        summary[cursor++]=cell.wins;
        summary[cursor++]=cell.sunk;
        summary[cursor++]=cell.retired;
    }
    summary[cursor++]=m.trained;
    for(auto slot:m.forms)summary[cursor++]=slot;
    const int size=g.csv(report,CsvCapacity);
    return g.entries() && !size?-1:size;
}
