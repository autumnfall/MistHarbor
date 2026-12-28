#pragma once
#include "harbor.hpp"
#include <cassert>
#include <cstdio>

inline void practiceHex(const unsigned char* bytes) {
    static constexpr char digits[]="0123456789abcdef";
    char buffer[mh::SaveSize*2+1]{};
    for(int i=0;i<mh::SaveSize;++i) {
        buffer[2*i]=digits[bytes[i]>>4];
        buffer[2*i+1]=digits[bytes[i]&15];
    }
    std::fputs(buffer,stdout);
}

// Write an extra line to the study stream, without altering the ship, the
// board, or the RNG. The game build and the normal pilots omit this header.
inline void capturePractice(const mh::Game& g,int seed,int mode) {
    using namespace mh;
    const auto& r=g.run;
    bool gate=r.sector()==1 && r.node()==Gate;
    if(!r.dark() || (!gate && !(r.sector()==2 && r.node()==Elite)))return;
    assert(r.stage==Fight && !r.round && r.tideRules() && !g.audio);
    int lane=r.choice[r.day];
    assert(r.life==r.encounterLife(lane));
    for(int i=0;i<3;++i)if(!r.has(branchItem(r.captain,mode,i)))return;
    // Show the pilot's real opening through normal cursor input. Leave out
    // entries where it shuffled first, so the board matches what the player sees.
    Path move;
    assert(r.hint(move,14));
    if(r.shuffle && r.preview(move).hurt>=r.hp)return;
    unsigned char bytes[SaveSize];
    assert(check(g) && encode(g,bytes,SaveSize));
    Game restored{};
    assert(decode(restored,bytes,SaveSize));
    assert(restored.run.life==r.life && restored.run.damage()==r.damage());
    std::printf("@%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,",seed,r.day+1,
        2*r.captain+mode,r.enemy,r.elitesCleared()+!gate,r.hp,r.maxhp,r.gold,
        r.life,r.alertArmor(),r.openingAttack(lane,0),r.openingAttack(lane,1),
        r.openingAttack(lane,2),r.count(),r.openingShield());
    for(int i=0;i<3;++i)std::printf("%s,",perks[branchItem(r.captain,mode,i)].name);
    practiceHex(bytes);
    std::putchar(',');
    for(int i=0;i<move.len;++i)std::printf("%d%c",move.cell[i],i+1==move.len?',':' ');
    Forecast forecast;
    assert(restored.run.resolve(move,restored.meta,forecast));
    assert(encode(restored,bytes,SaveSize));
    practiceHex(bytes);
    std::putchar('\n');
}
