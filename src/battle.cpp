#include "view.hpp"

namespace mh {
namespace {
void meter(Canvas c,int x,int y,int w,const char* title,Ink ink,int n,int max,int future,int shield=-1) {
    c.text(x,y,title,Paper);
    Text num;
    num<<n;
    if(future>=0)num<<" → "<<future;
    else num<<"/"<<max;
    c.right(x+w,y,num,future==0?Coral:ink);
    if(shield>=0) {
        // Both tracks share a hull-sized scale; the exact shield is uncapped.
        const int center=x+(w+textWidth(title)-textWidth(num))/2;
        const Ink blue=rgb(0x459fff);
        Text label("护盾 ");
        label<<shield;
        const int left=center-(textWidth(label)+18)/2;
        if(shield)c.plate({left-3,y-1,textWidth(label)+24,14},rgb(0x153e67),3);
        c.icon(Ward,left+7,y+6,15);
        c.text(left+18,y,label,shield?Sky:Fog);
        c.box({x,y+14,w,7},rgb(0x10243e),rgb(0x25547d),2);
        const int fill=(w-4)*lo(shield,max)/hi(1,max);
        if(fill) {
            c.fill(x+2,y+15,fill,5,blue);
            c.fill(x+2,y+15,fill,1,rgb(0xb3f5ff));
            c.fill(x+2,y+19,fill,1,rgb(0x2376ce));
        }
        for(int i=1;i<5;++i)c.fill(x+1+(w-3)*i/5,y+15,1,2,Deep);
        y+=6;
    }else y+=3;
    c.box({x,y+16,w,9},Deep,Edge,2);
    int cur=(w-4)*n/hi(1,max);
    int end=future<0?cur:(w-4)*future/hi(1,max);
    c.fill(x+2,y+18,hi(cur,end),5,cur<end?Gold:rgb(0xae4e49));
    c.fill(x+2,y+18,lo(cur,end),5,ink);
    c.fill(x+2,y+18,lo(cur,end),1,rgb(0xe5ffef));
    if(end!=cur) {
        for(int i=lo(cur,end);i<hi(cur,end);i+=4)c.fill(x+2+i,y+18,1,5,Paper);
    }
    for(int i=1;i<5;++i)c.fill(x+1+(w-3)*i/5,y+18,1,2,Deep);
}
Text outcome(const Forecast& f,int start) {
    Text line;
    if(f.instant)return Text("船体 +")<<f.heal<<"   本回合仍可出手";
    const int net=f.hull-start;
    if(!f.hull)line<<"船体沉没";
    else if(f.insured)line<<"海险救起";
    else if(f.rescued)line<<"返魂钟救起";
    else if(!f.foe)line<<(f.incoming?"反击击沉":"击沉敌方");
    else if(net>0)line<<"船体净增 "<<net;
    else if(net<0)line<<"船体净减 "<<-net;
    else line<<(f.hurt?"船体持平":"无伤");
    if(f.heal && (!f.kinds[Fix] || f.kinds[Shot]))line<<"  修复 +"<<f.heal;
    if(f.coinDelta && (!f.kinds[Coin] || f.kinds[Shot] || f.stolen || f.insured))
        line<<"  金币 "<<(f.coinDelta>0?"+":"")<<f.coinDelta;
    if(f.insured)line<<"  海险 -10";
    else if(f.stolen)line<<"  被夺 "<<f.stolen;
    else if(f.recovered)line<<"  追回 "<<f.recovered;
    if(f.reserve)line<<"  留盾 "<<f.reserve;
    if(f.spawn && textWidth(line)<259)line<<"  新蟹 +1";
    return line;
}
// Use the snapshot in the forecast. The live wallet, shield or board may
// already have changed by the time this stroke appears in a receipt.
Text castEffect(const Run& r,const Forecast& f) {
    Text note;
    if(!f.cost || !r.form)return note;
    if(f.relief)note<<"下笔盾 +"<<f.relief;
    else if(f.artRefund)note<<"技能返蓝 +"<<f.artRefund;
    else if(f.salvoCut)note<<"减攻 "<<f.salvoCut;
    else if(f.pincer)note<<"夹击 +"<<f.pincer;
    else if(r.art()==ShockArmor && f.blocked>=BraceThreshold)
        note<<"含震甲 "<<r.spell().bonus[f.spellTier()];
    else if(f.foe && f.hull) {
        if(r.art()==ShockArmor)note<<"未挡满 "<<BraceThreshold;
        else if(r.art()==Reflux)note<<"未满 "<<RefluxGold<<" 金";
        else if(r.art()==ChainFire)note<<"未续连";
        else if(r.art()==Suppression && f.kinds[Shot]<4)note<<"不足四炮";
        else if(r.art()==Crossfire && f.kinds[Coin]<3)note<<"不足三金";
    }
    return note;
}
Text effects(const Run& r,const Forecast& f,bool recap) {
    Text line;
    if(f.instant)return Text("急修沙漏   实修 +")<<f.heal<<"   不耗回合";
    const bool support=!f.kinds[Shot];
    if(support && f.kinds[Fix]) {
        line<<"修理 "<<f.heal+f.overflow<<"  实修 +"<<f.heal<<"  ";
        if(f.convertedShield)line<<"溢出转盾 +"<<f.convertedShield<<"  ";
        else if(f.overflow)line<<"溢出 "<<f.overflow<<"  ";
        if(f.newShield>f.convertedShield)line<<"额外盾 +"<<f.newShield-f.convertedShield<<"  ";
    }else if(support && f.kinds[Coin]) {
        if(f.magic&ManaRules)line<<"法力 +"<<f.charge<<"  ";
        else line<<"拾金 +"<<f.gain-f.recovered<<"  ";
        if(f.newShield)line<<"护盾 +"<<f.newShield<<"  ";
    }else if(support && f.kinds[Ward]) {
        if(f.shield>f.newShield)line<<"已有盾 "<<f.shield-f.newShield<<"  ";
        line<<"新盾 +"<<f.newShield<<"  ";
    }
    if(f.skill)line<<"战术  ";
    if(f.surgeCut)line<<"退潮 -"<<f.surgeCut<<"  ";
    if(f.raidCut && recap) {
        line<<"退敌 -"<<f.raidCut;
        if(f.raidCost)line<<"  耗 "<<f.raidCost<<" 蓝";
        line<<"  ";
    }
    if(f.buoy)line<<"浮舱 -"<<f.buoy<<"  ";
    if(f.precise)line<<"精准格挡  ";
    if(f.mate)line<<"补炮 +1  ";
    if(f.boarded)line<<"跳帮 -"<<f.boarded<<" 蓝  ";
    if(f.dived)line<<"潜水  ";
    if(f.pearl)line<<"采珠 +"<<f.pearl<<" 蓝  ";
    if(f.salvo)line<<"熔弹 "<<f.salvo<<" 发  ";
    if(f.melted)line<<"熔 "<<f.melted<<((f.magic&ManaRules)?" 蓝  ":" 金  ");
    if(f.piercedArmor)line<<"穿甲 "<<f.piercedArmor<<"  ";
    if(f.stolenAttack)line<<"夺攻 "<<f.stolenAttack<<"  ";
    if(f.deflected)line<<"减伤 "<<f.deflected<<"  ";
    if(f.drained)line<<"敌回血 +"<<f.drained<<"  ";
    if(f.suppressed)line<<"压制 -"<<f.suppressed<<"  ";
    if(f.pierced)line<<"贯穿  ";
    if(f.used)line<<"破蟹 -"<<f.used<<"  ";
    if(f.unload)line<<"卸甲  ";
    if(f.bypassed)line<<"绕过增援甲  ";
    if(f.plating>f.absorbed)line<<"敌甲 -"<<f.plating-f.absorbed<<"  ";
    if(f.absorbed)line<<"增援甲 -"<<f.absorbed<<"  ";
    if(f.hit)line<<"直伤 "<<f.hit<<"  ";
    if(f.parried)line<<"反弹 "<<f.parried<<"  ";
    if(f.counter>f.parried)line<<"反击 "<<f.counter-f.parried<<"  ";
    if(f.counter && (f.hit || f.parried))line<<"合计 "<<f.hit+f.counter<<"  ";
    if(recap && f.blocked)line<<"挡 "<<f.blocked<<"  ";
    if(recap && f.hurt)line<<"受伤 "<<f.hurt;
    // Keep this visible when the second line is occupied by boss advice.
    const Text effect=castEffect(r,f);
    if(effect[0])line<<"  "<<effect;
    if(textWidth(line)>300) {
        // Reserve enough room for the previous-turn prefix on a 360 px LCD.
        line=Text("直伤 ")<<f.hit<<"  反击 "<<f.counter<<"  格挡 "<<f.blocked<<"  受伤 "<<f.hurt;
        if(effect[0])line<<"  "<<effect;
        else if(f.drained)line<<"  敌回 "<<f.drained;
        else if(f.bypassed)line<<"  已绕甲";
        else if(f.absorbed)line<<"  甲 -"<<f.absorbed;
    }
    return line;
}
// A response tip replaces the usual second line. Keep mixed paths legible,
// especially when a repair follows a direct hit that stops a dive.
Text responseTip(Text tip,const Forecast& f) {
    if(f.kinds[Shot]) {
        Text rewards;
        if(f.heal)rewards<<"  修复 +"<<f.heal;
        if(f.gain>f.recovered)rewards<<"  拾金 +"<<f.gain-f.recovered;
        if(textWidth(rewards)+textWidth(tip)<=340)tip<<rewards;
    }
    return tip;
}
// Red is the attack that would actually land after the current path. Keep
// shields separate from that number, so a blocked attack never looks like a miss.
void threat(Canvas c,int y,int h,const Run& r,const Forecast* plan,bool settling) {
    if(plan && plan->instant) {
        c.fill(0,y,c.w,h,rgb(0x103c40));
        c.center(c.w/2,y+(h-12)/2,"免费修理    敌人不行动，来袭保留至出手",Mint);
        return;
    }
    const int claws=r.clawDamage()*(r.crabs()-(plan?plan->kills:0));
    const int before=r.damage()+r.clawDamage()*r.crabs();
    const int attack=plan?plan->incoming:before;
    const int blocked=plan?plan->blocked:lo(attack,r.openingShield());
    const int buoy=plan?plan->buoy:r.absorb(r.hp,attack-blocked);
    const int loss=attack-blocked-buoy,cy=y+h/2;
    const bool safe=!loss;
    const int span=c.w/4;
    const Ink strong=safe?Mint:rgb(0xffb19a);
    c.fill(0,y,c.w,h,safe?rgb(0x103c40):rgb(0x492236));
    c.fill(0,y,span,h,safe?rgb(0x146061):rgb(0x8d3333));
    c.fill(0,y,4,h,strong);
    c.text(12,cy-6,settling?"下轮":"来袭",Paper);
    c.right(span-10,cy-12,Text()<<attack,Paper,2);
    Text source;
    if(!attack)source<<(plan && plan->foe?"来袭已抵消":"敌方被击沉");
    else {
        source<<(r.enemy==GhostShip?"敌船 ":"海兽 ")<<attack-claws;
        if(claws)source<<" + 蟹 "<<claws;
    }
    Text detail;
    if(before!=attack)detail<<before<<" → "<<attack<<"  ";
    if(!attack)detail<<(plan && plan->foe?"已化解":"免受反击");
    else if(r.anchorBonus()) {
        if(plan && plan->deflected)detail<<"解锚";
        else detail<<"落锚 +"<<r.anchorBonus();
    }
    else if(r.raid()) {
        if(plan && plan->raidCut)detail<<"退敌";
        else detail<<"夜袭 +"<<r.raid();
    }
    else if(r.wind() && !r.flood()) {
        if(plan && plan->changedLead)detail<<"避风 -6";
        else detail<<"含逆风 6";
    }
    else if(r.flood())detail<<(plan && plan->surgeCut?"退潮":"涌潮");
    else if(r.action()==Needles)detail<<(plan && plan->deflected?"避开刺雨":"刺雨");
    else if(r.action()==Siphon)detail<<(plan && !plan->hurt?"已全挡":"吸潮");
    else if(r.action()==FollowUp)detail<<(plan && plan->deflected?"已闪开":"追拳");
    else if(r.action()==FogVolley)detail<<(plan && plan->unload?"破雾 -8":plan && plan->deflected?"驱雾 -4":"雾甲 6");
    else if(r.pryShell() && plan && plan->unload)detail<<"凿壳 +2";
    else if(plan && plan->unload)detail<<"已卸甲";
    else if(r.action()==Fury)detail<<(plan && plan->rageBroken?"已打断":"重压");
    else if(r.action()==Slam)detail<<(plan && plan->parried?"已反弹":"重钳");
    else if(r.action()==Pincer)detail<<"巨钳";
    else if(r.action()==Bite)detail<<(plan && plan->deflected?"已逼退":"猛咬");
    else if(r.action()==InkClaw)detail<<"墨爪";
    else if(r.action()==Crash)detail<<(plan && plan->deflected?"已加固":"冲撞");
    else if(r.action()==Pursuit)detail<<(plan && plan->deflected?"已引开":"追金");
    else if(r.diveBonus()) {
        if(plan && plan->deflected)detail<<"已拦截";
        else detail<<"俯冲 +"<<r.diveBonus();
    }else if(r.enemy==2 && r.shoalRules() && r.action()==Plunder) {
        if(plan && !plan->stolen)detail<<"未失金";
        else if(plan)detail<<"夺 "<<plan->stolen<<" 金";
        else detail<<"掠夺";
    }else if(r.enemy==1 && r.shoalRules() && r.round%3==1)
        detail<<(r.interrupted || (plan && plan->longChain)?"断电":"蓄电 +4");
    else if(r.enemy==1)detail<<(r.interrupted || (plan && plan->longChain && r.round%3!=2)?"已打断":r.round%3==2?"放电":"蓄电");
    else if(r.action()==Plunder && (!plan || plan->stolen))detail<<"掠夺";
    else if(r.guard() || r.crabArmor(r.crabs()))detail<<"护甲 "<<r.guard()+r.crabArmor(r.crabs());
    if(attack && !r.wind() && !r.flood() && !r.raid() && !r.anchorBonus() && r.action()!=Slam && (plan?plan->spawn:(r.summons() && r.crabs()<2)))detail<<"  召蟹";
    if(!textWidth(detail))detail<<(r.pressure()?"攻击成长 +":"第 ")<<(r.pressure()?r.pressure():r.round%3+1)
        <<(r.pressure()?"":" 击");
    const int left=span+10;
    c.text(left,cy-13,source,Paper);
    c.text(left,cy+1,detail,Gold);
    c.right(c.w-80,cy-(buoy?14:6),Text("格挡 ")<<blocked,Sky);
    if(buoy)c.right(c.w-80,cy+1,Text("浮舱 ")<<buoy,Mint);
    c.fill(c.w-72,y+5,1,h-10,safe?rgb(0x347571):rgb(0x874552));
    const bool rescued=plan && (plan->insured || plan->rescued);
    const bool lethal=plan?!plan->hull:loss>=r.hp;
    if(rescued || lethal) {
        // Before a stroke only show danger. After preview, include current
        // repairs, armor and both kinds of last-chance protection.
        c.fill(c.w-71,y+1,70,h-2,rescued?rgb(0x654226):rgb(0xa3293c));
        c.center(c.w-36,cy-14,Text("受伤 ")<<loss,Paper);
        c.center(c.w-36,cy+2,!plan?"高危":plan->insured?"海险 -10":
            plan->rescued?"返魂钟":"将沉没",rescued?Gold:Paper);
    }else if(loss)c.center(c.w-36,cy-6,Text("受伤 ")<<loss,strong);
    else c.center(c.w-36,cy-6,attack?"全挡":"无伤",strong);
}
Text preparation(const Run& r) {
    Text t;
    if(r.anchorBonus())return r.readyGlass()?Text("沙漏三修不出手，四修或四盾解锚"):
        r.wind()?Text("三修或四盾解锚，换色再减 6 点逆风"):Text("从亮框连 3 修或 4 盾，抵消落锚伤害");
    if(r.raid()) {
        t<<"出手后留 "<<r.raidNeed()<<" 蓝退敌，";
        if(r.raidCost())t<<"成功耗 "<<r.raidCost()<<" 蓝";
        else t<<"不耗蓝";
        return t;
    }
    if(r.flood() && r.raid(r.enemy,1))return Text("三金或施法退潮，下击留 ")<<r.raidNeed()<<" 蓝防夜袭";
    if(r.flood())return Text("连 3 金或施法，抵消涌潮的 ")<<r.flood()<<" 点攻击";
    if(r.primedPowder())t<<"火药 首炮 +"<<r.primedPowder()<<"  ";
    if(r.supplyShield())t<<"盾板 +"<<r.supplyShield()<<"  ";
    if(r.kit==PowderKit)t<<"首段炮 +6  ";
    if(r.kit==ShieldKit)t<<"战前盾 +8  ";
    if(r.delayedShield())t<<"轮班盾 +"<<r.delayedShield()<<"  ";
    if(r.bank)t<<"上轮留盾 "<<r.bank<<"  ";
    if(r.prepared)t<<"战备护盾 +6  ";
    if(r.heldShot && r.captain==Gunner)t<<"引信 首炮段 +6  ";
    else if(r.heldShot)t<<"逆浪 +"<<r.heldShot<<"  ";
    if(r.sighted)t<<"蓄力 +5  ";
    if(r.magic&PrizeShot)t<<"夺炮 下笔首炮 +4  ";
    if(r.triggers&Marked)t<<(r.manaRules()?r.trialRules()?"悬赏 连炮 +5 伤  ":"悬赏 连炮 +6 伤  ":"悬赏 连炮 +6 伤 +3 金  ");
    if(r.triggers&ReturnShield)t<<"连炮 +"<<r.rivetShield()<<" 盾  ";
    if(r.triggers&ConsecutiveWard)t<<(r.trialRules()?"再连盾反击 +3 或 +5  ":"再连盾反击 +3  ");
    if(r.diveBonus())return Text("这笔直伤减 ")<<r.diveBonus()<<" 并夺回 "<<r.recoverable<<" 金，反击只夺金";
    if(r.recoverable)t<<"本笔命中夺回 "<<r.recoverable<<" 金";
    if(r.enemy==2 && r.shoalRules() && r.action()==Plunder)
        return Text("全挡可守住金币，受伤最多丢 3 金");
    if(r.enemy==1 && r.shoalRules() && r.interrupted)
        return Text("已断电，本击来袭已扣 ")<<(r.round%3==1?ChargeBonus:BoltReduction);
    if(r.charging() && r.shoalRules() && r.round%3==1)
        return Text("最后机会！同色连满四枚可打断");
    if(r.action()==FollowUp && r.lastLead()>=0) {
        t=Text("上笔起手 ")<<names[r.lastLead()]<<"，这笔换色起手可闪开";
    }else if(r.action()==Siphon && !textWidth(t))t<<"用盾全挡或先击沉，不让水母回血";
    else if(r.action()==Needles && !textWidth(t))t<<"只连三炮，可再破蟹续连其他颜色";
    else if(r.pryShell() && !textWidth(t))t<<"四盾也能凿壳，三炮加蟹不算同色";
    else if(r.action()==FogVolley && r.shoalRules() && !textWidth(t))t<<"雾甲 6，先破蟹再接任一颜色三枚以上";
    else if(r.action()==FogVolley && !textWidth(t))t<<"雾甲 6，连炮破蟹后再接同色三枚以上";
    else if(r.action()==Bite) {
        if(!textWidth(t))t<<"从亮框起手，连四炮进攻或四盾防守";
    }else if(r.action()==InkClaw) {
        if(!textWidth(t))t<<"点蟹看炮路，破蟹后可停或续连";
    }else if(r.action()==Slam)t<<"从亮框连 3 盾，先反弹 16 再格挡";
    else if(r.action()==Crash)t<<"从亮框连修理，兼顾减伤和修复";
    else if(r.action()==Pursuit)t<<"从亮框连金币，引开金须鳐";
    else if(r.warnsFury())t<<(r.classic?"下击蓄势，留好续连":"下回合重压，留好盾或续连");
    else if(r.action()==Fury && r.classic)t<<"本次续连可降低 6 点来袭";
    else if(r.action()==Fury && r.priorFinale())t<<"连 4 盾，或破蟹后再续一段";
    else if(r.action()==Fury)t<<"从亮框连 4 盾，或破蟹后再续一段";
    else if(r.secondPhase())t<<"狂潮  /  半血后海兽攻击 +"<<r.frenzyBonus();
    else if(!r.classic && r.enemy==10 && !textWidth(t))t<<"半血后攻击 +"<<r.frenzyBonus()<<"，留意下击";
    return t;
}
void nextAttack(Canvas c,int top,int bottom,const Run& r,const Forecast* f) {
    const Intent next=r.nextHit(f);
    if(!next.total())return;
    const bool small=bottom-top<37;
    const int x=c.w/2,cy=(bottom+top)/2,h=small?18:33;
    Text detail;
    const bool dive=r.enemy==2 && r.shoalRules() && r.action()==Plunder;
    const bool upper=(dive && !f) || (r.challenge(Headwind) && !(f && f->instant));
    if(f && f->instant)detail<<"行动不变";
    else if(r.anchorBonus(r.enemy,(r.round+1)%3))detail<<"留修或盾";
    else if(r.raid(r.enemy,(r.round+1)%3))detail<<"夜袭 留"<<r.raidNeed()<<"蓝";
    else if(dive) {
        if(!f)detail<<"含俯冲 +6";
        else if(f->stolen)detail<<"俯冲 +"<<f->stolen*DivePerCoin;
        else detail<<"未失金";
    }else if(r.enemy==2 && r.shoalRules() && next.action==Plunder)detail<<"留盾护金";
    else if(r.enemy==1 && r.shoalRules() && r.round%3!=2) {
        const bool cut=r.interrupted || (f && f->longChain);
        if(r.round%3==1)detail<<(cut?"放电 -5":"放电");
        else detail<<(cut?"断电 -4":"蓄电 +4");
    }else if(next.action==Arrival && r.flood(r.enemy,0))detail<<"留蓝退潮";
    else if(next.action==Fury)detail<<"重压";
    else if(next.action==Slam)detail<<"留盾反弹";
    else if(next.action==Pincer)detail<<"巨钳";
    else if(next.action==Needles)detail<<"恰好三炮";
    else if(next.action==Siphon)detail<<"吸潮回血";
    else if(next.action==FollowUp)detail<<"换色起手";
    else if(next.action==FogVolley)detail<<"续连破雾";
    else if(next.action==Bite)detail<<"猛咬";
    else if(next.action==InkClaw)detail<<"每蟹 +"<<r.clawDamage();
    else if(r.pryShell())detail<<"四连凿壳";
    else if(next.action==Crash)detail<<"留修理";
    else if(next.action==Pursuit)detail<<"留金币";
    else if(next.plating)detail<<"护甲 "<<next.plating;
    else if(next.action==Plunder)detail<<"掠夺";
    else if(next.action==Arrival)detail<<"召蟹";
    else if(r.enemy==1 && r.round%3==1)detail<<"放电";
    else if(next.second)detail<<"狂潮 +"<<r.frenzyBonus();
    else detail<<"海兽 "<<next.attack<<"  蟹 "<<next.claws;
    const bool danger=(dive && (!f || f->stolen)) || next.total()>=(f?f->hull:r.hp) || next.action==Fury || next.action==Pincer || next.action==Slam ||
                      next.action==Crash || next.action==Pursuit || next.action==Bite ||
                      next.action==Siphon || next.action==Needles || next.action==FollowUp || next.action==FogVolley ||
                      (next.action==InkClaw && next.claws>r.clawDamage());
    const Ink ink=danger?Coral:Gold;
    c.box({x-47,cy-h/2,94,h},Deep,danger?rgb(0xa64b40):Brass,4);
    c.center(x,cy-(small?6:13),Text(upper?"下击至多 ":"下击 ")<<next.total(),ink);
    if(!small)c.center(x,cy+1,detail,Paper);
}
// The three reserved cards have room for one short state each, outside
// the intent panel. Light up only what the current preview will consume.
void deepStatus(Canvas c,int y,const Run& r,const Forecast& f) {
    int slot=0;
    for(int id=DeepStart;id<ItemCount && slot<3;++id)if(r.has(id)) {
        const int x=slot==0?5:slot==1?67:c.w-65;
        ++slot;
        bool on=false,available=true;
        const char* label="";
        switch(id) {
        case Calibrator:on=f.converted>=0;available=r.readyShot();label=on?"改装炮弹":available?"隔格改炮":"停炮恢复";break;
        case Sentinel:on=f.precise;label=on?"反击 +6":"精准格挡";break;
        case Keeper:on=f.shell;available=r.loaded() || f.kills;
            label=on?"蟹壳强化":r.loaded()?r.captain==Gunner?"炮起用壳":r.captain==Warden?"盾起用壳":"金起用壳":
                f.kills?"存壳 +1":"破蟹存壳";break;
        case Engineer:on=f.cycled;label=on?"轮机发动":"";break;
        case Helm:on=f.steered;available=r.readyHelm();label=available?"盾接炮":"舵已用";break;
        case Smelter:
            on=f.melted || f.cost || f.salvo;
            label=f.melted?"熔金开炮":"四金转伤";break;
        case Hourglass:on=f.instant;available=r.readyGlass();label=(r.triggers&GlassSpent)?"沙漏已用":"三修免费";break;
        case FoldMap:on=f.folded;label=on?"已跨边":"可跨边";break;
        }
        const Ink color=on?Gold:available?Mint:Fog;
        c.box({x,y,60,18},on?rgb(0x5b3619):Deep,on?Gold:available?rgb(0x307a77):Edge,4);
        if(id==Smelter && r.linkRules()) {
            const int n=f.salvo?f.salvo:f.cost?f.ammo:r.ammo();
            c.center(x+30,y+3,Text(f.salvo?"齐射 ":"熔弹 ")<<n<<"/3",color);
        }else if(id==Engineer && !on) {
            c.text(x+3,y+3,"起色",Fog);
            for(int i=0;i<2;++i) {
                const int tile=i?r.recent():r.earlier();
                if(tile<0)c.diamond(x+35+15*i,y+9,3,Edge);
                else c.icon(tile,x+35+15*i,y+9,14);
            }
        }else c.center(x+30,y+3,label,color);
    }
}
// Keep the charge preview, purse and spell button visible. Shorten the
// mission hint first if a refund makes the charge line unusually long.
void orderHint(Canvas c,const Run& r,const Text& mana,int left,int right,Ink color,const Forecast* f,int length){
    const auto& job=missions[r.task()];
    Text badge(job.title);badge<<" ";
    Ink ink=Sky;
    const char* brief="";
    const bool planned=f && !f->instant;
    const bool qualifies=planned && r.taskStroke(*f,length);
    if(r.tasks.ready(r.sector())) {
        badge<<(r.atGate()?"待交付":"已达标");ink=Mint;brief="达标";
    }else if(r.atGate()) {
        badge<<"未达标";ink=Fog;brief="未达";
    }else if(planned && !f->hull) {
        badge<<"不计";ink=Coral;brief="不计";
    }else if(qualifies && !f->foe) {
        badge<<"+1 场";ink=Mint;brief="+1 场";
    }else if(r.taskWitness || qualifies) {
        badge<<"胜后计";ink=Mint;brief="已满足";
    }else if(r.round>=r.taskDeadline()) {
        badge<<"已超时";ink=Fog;brief="超时";
    }else if(r.task()==SpellTask) {
        // The current cast can use coins from this gesture. A pearl and
        // skill refunds are only available for the following gesture.
        const int need=2*ManaStep;
        const int now=r.mana+(planned?f->charge+f->melted:0);
        if(now>=need) {
            badge<<(planned?"可施法":"可放中高档");brief="可施法";ink=Gold;
        }else if(planned && (!f->foe || r.round+1==r.taskDeadline())) {
            if(!f->foe)badge<<"不计";
            else badge<<"差 "<<need-now<<" 蓝";
            brief="不计";ink=Coral;
        }else if(planned && f->nextMana>=need) {
            badge<<"下笔可放";brief="下笔放";ink=Mint;
        }else {
            badge<<(planned?"下笔差 ":r.round?"末笔差 ":"差 ")<<need-(planned?f->nextMana:now)<<" 蓝";
            brief="引潮";
        }
    }else if(planned && (!f->foe || r.round+1==r.taskDeadline())) {
        badge<<"不计";ink=Coral;brief="不计";
    }else if(r.task()==SwiftTask) {
        badge<<"余 "<<r.taskDeadline()-r.round<<" 回合";brief="疾航";
    }else {
        badge<<ShellLength<<" 格破蟹";brief="破甲";
    }
    const int width=right-left,main=textWidth(mana);
    const char* hint=main+textWidth(badge)+10<=width?static_cast<const char*>(badge):brief;
    const int gap=width-main-textWidth(hint);
    if(gap>=6) {
        c.text(left+gap/3,6,mana,color);
        c.right(right-gap/3,6,hint,ink);
    }else c.center(c.w/2+10,6,mana,color);
}
void corners(Canvas c,int x,int y,int pitch,Ink color) {
    int d=pitch/2-2;
    for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2){
        c.line(x+i*d,y+j*d,x+i*(d-7),y+j*d,color,2);
        c.line(x+i*d,y+j*d,x+i*d,y+j*(d-7),color,2);
    }
}
}

void View::combat(bool receipt) const {
    const int w=top.w,h=top.h,mid=w/2;
    const bool tall=h>=288;
    const auto& s=a.strike;
    const bool hasPath=!receipt && a.path.len;
    const bool history=receipt && s.shown;
    const bool settling=!receipt && s.active(a.now) && !hasPath;
    const auto& guide=a.crabGuide;
    const bool guiding=!receipt && guide.path.len>a.path.len && !a.outside;
    const int extra=guiding?guide.path.len-1-a.path.len:0;
    // A trace is a fixed target. Its legal prefixes (e.g. three shells)
    // are never fired, so quoting their damage or death would mislead.
    const Forecast f=history?s.result:a.tracing()?r.preview(a.example):hasPath?r.preview(a.path):Forecast{};
    const bool valid=history || a.tracing() || (hasPath && f.valid() && a.rejected==None && !a.outside);
    Text heading;
    if(settling && s.result.instant)heading<<"急修沙漏   第 "<<r.round+1<<" 回合继续";
    else if(settling)heading<<"第 "<<r.round<<" 回合    结算";
    else if(a.tracing())heading<<(a.completeTrace()?"已连完  ":"跟连  ")<<a.path.len<<"/"<<a.example.len<<"  整笔预告";
    else if(!receipt && a.suggested && a.options.count>1) {
        int i=a.comparing?a.focus:a.selectedPlan;
        heading<<a.options.move[i].name()<<"  "<<i+1<<"/"<<a.options.count<<"   第 "<<r.round+1<<" 回合";
    }else if(a.testingArt())heading<<"免费试用  第 "<<r.round+(receipt?0:1)<<" 回合";
    else if(a.duel())heading<<tides[a.practiceHigh]<<"对练  第 "<<r.round+(receipt?0:1)<<" 回合";
    else if(a.training)heading<<a.exercise+1<<"/3  "<<exerciseName[a.exercise];
    else heading<<(r.dark()?"黑潮 ":"")<<r.water()<<"  第 "<<r.round+(receipt?0:1)<<" 回合";
    if(r.manaRules()) {
        const bool show=valid || settling;
        const auto& move=settling?s.result:f;
        const bool armed=show?move.cost || (!history && !settling && a.path.cast):a.path.cast;
        const int start=history || settling?s.mana:r.mana;
        top.fill(0,0,w,26,Deep);
        top.image(faces[r.captain],4,3,20,20);
        top.text(28,6,r.spell().name,armed?Gold:Sky);
        Text purse;purse<<r.gold<<" 金";
        top.right(w-7,6,purse,Gold);
        if(!a.message() && !a.saveError) {
            Text line;
            if(show && move.raidCost) {
                line<<"蓝 "<<start;
                if(move.charge)line<<"+"<<move.charge;
                if(move.cost)line<<"  施法-"<<move.cost;
                if(move.refund)line<<"+"<<move.refund;
                line<<"  退敌-"<<move.raidCost;
                if(move.pearl)line<<"+"<<move.pearl;
                if(!move.hull || !move.foe)line<<"  清空";
                else line<<"  余 "<<move.nextMana;
            }else if(show && !move.instant && (move.cost || move.charge || armed || move.melted || move.pearl)) {
                line<<"法力 "<<start<<" +"<<move.charge<<"  ";
                if(move.cost)line<<spellTiers[move.spellTier()]<<" -"<<move.cost;
                else line<<(armed?"只充能":move.melted?"熔金":"蓄力");
                if(move.refund || move.pearl)line<<" 返"<<move.refund+move.pearl;
                if(!move.hull || !move.foe)line<<"  战毕清空";
                else line<<"  余 "<<move.nextMana;
            }else {
                line<<"法力 "<<start<<"/9   ";
                if(armed)line<<"本笔预备  3 / 6 / 9";
                else if(a.tracing())line<<"跟连 "<<a.path.len<<"/"<<a.example.len;
                else if(a.suggested && a.options.count>1)
                    line<<a.options.move[a.comparing?a.focus:a.selectedPlan].name()<<"  "<<(a.comparing?a.focus:a.selectedPlan)+1<<"/"<<a.options.count;
                else if(receipt)line<<"战后清空";
                else if(!r.round && r.flask())line<<r.supplyName()<<" +"<<r.flask();
                else if(r.buoyLeft())line<<"浮舱 "<<r.buoyLeft()<<"  第 "<<r.round+1<<" 回合";
                else line<<"第 "<<r.round+(settling && !move.instant?0:1)<<" 回合";
            }
            if(r.task() && !receipt && !settling)orderHint(top,r,line,36+textWidth(r.spell().name),w-15-textWidth(purse),
                armed?Gold:Paper,valid?&f:nullptr,a.tracing()?a.example.len:a.path.len);
            else top.center(mid+10,6,line,armed?Gold:Paper);
        }
        top.fill(0,25,w,1,Edge);
        for(int j=0;j<ManaCap;++j)
            top.fill(28+j*5+(j/3)*2,20,4,3,j<start?Sky:show && j<start+move.charge?Mint:Edge);
    }else strip(heading,!a.training && !a.tracing() && !(a.suggested && a.options.count>1));
    const int sea=attributes(top,26,r.stats(),r.hp,&r);
    const bool compact=h<220 && sea>48;
    const int details=tall?67:compact?43:49,intent=receipt?(tall?26:22):(tall?42:34),meterH=tall?43:compact?34:39;
    const int info=h-details,bar=info-intent-meterH;
    ocean(sea,bar-sea,sky(),true,r.enemy,!a.training || !receipt || history);
    if(!receipt && (!a.training || a.duel()) && (hasPath || !s.active(a.now)))
        nextAttack(top,sea,bar,r,valid?&f:nullptr);
    if(!receipt && !settling && (r.unique&deepMask))deepStatus(top,sea+1,r,f);
    top.fill(0,bar,w,meterH,Deep);
    const int py=bar+(meterH-31)/2;
    const int shield=valid && !f.instant?f.shield:receipt?0:r.openingShield();
    meter(top,11,py,mid-22,"雾燕号",Mint,history?s.hp:r.hp,r.maxhp,valid?f.hull:-1,shield);
    meter(top,mid+11,py,mid-22,r.enemy==10 && r.life*2<=r.maxLife && r.life?"夜潮之主 II":foes[r.enemy].name,Coral,
        history?s.life:r.life,r.maxLife,valid?f.foe:-1);
    top.fill(0,info-intent,w,intent,rgb(0x372438));
    int row=info-(intent+12)/2;
    if(receipt) {
        Text text;
        if(a.duel())text<<foes[r.enemy].name<<(r.hp?"   /   对练胜利":"   /   船体沉没");
        else if(a.training)text<<"本次演练  "<<(s.result.foe==0?"敌方被击沉":s.result.hull?"已出手":"船体沉没");
        else if(!r.hp)text<<"船体沉没";
        else if(s.marks) {
            text<<"获研习印 ";
            for(int i=0;i<Courses;++i)if(s.marks&(1u<<i))text<<" "<<syllabus[classId(r.captain,i)].title;
            text<<"   灯火 +"<<r.battleLights(g.meta);
        }else text<<"击沉 "<<foes[r.enemy].name<<"  灯火 +"<<r.battleLights(g.meta);
        top.center(mid,row,text,Gold);
    } else threat(top,info-intent,intent,r,valid?&f:nullptr,settling);
    top.fill(0,info,w,details,Panel);
    const int row1=info+(tall?13:8),row2=info+(tall?39:28);
    if(a.page==Page::DeckChoice) {
        top.center(mid,row1,Text("潮汐罗盘   /   ")<<(a.sheet?"原盘":"新盘")<<"   剩余洗牌 "<<r.shuffle,Gold);
        top.center(mid,row2,ds?"Y 切换   A 选定   B 留原盘   已扣 1 次":"可切换预览，保留任一棋盘均扣 1 次",Mint);
    }else if(settling) {
        top.center(mid,row1,Text("本轮  ")<<effects(r,s.result,true),Paper);
        top.center(mid,row2,outcome(s.result,s.hp),Mint);
    }else if(!receipt && a.tracing()) {
        if(a.completeTrace()) {
            if(a.studying(Basic) && f.combo && r.shuffle==1) {
                Text recap;
                if(r.captain==Gunner)recap<<"续炮翻倍    3 炮打出 "<<f.hit<<" 点伤害";
                else if(r.captain==Warden)recap<<"续盾挡 "<<f.blocked<<" 点    反击 "<<f.counter<<" 点";
                else if(r.manaRules())recap<<"续金回蓝 +"<<f.charge<<"  护盾 +"<<f.newShield<<"  直伤 "<<f.hit;
                else recap<<"续金翻倍    收入 +"<<f.gain<<"  护盾 +"<<f.newShield<<"  直伤 "<<f.hit;
                top.center(mid,row1,recap,Gold);
            }else top.center(mid,row1,effects(r,f,false),Paper);
            top.center(mid,row2,a.keyboard?"跟连完成，按 A 出手或 B 退一格":"跟连完成，确认来袭与船体后点出手",Mint);
        }else {
            const int next=a.nextTraceCell();
            const Piece wanted=r.board[next].type;
            const auto partial=r.preview(a.path);
            const bool fromCrab=hasPath && partial.last==Crab;
            Text task;
            task<<"第 "<<a.path.len+1<<" 格   ";
            if(wanted==Crab)task<<"击破 "<<r.board[next].hp<<" 血甲板蟹";
            else if(fromCrab)task<<"从"<<names[wanted]<<"续连，另起一段";
            else if(!hasPath)task<<"从"<<names[wanted]<<"起手";
            else task<<"再连 1 枚"<<names[wanted];
            top.center(mid,row1,task,wanted==Crab?Mint:Accent[wanted]);
            if(a.rejected!=None)top.center(mid,row2,"请按青色编号继续，松手可重新选格",Coral);
            else if(a.outside)top.center(mid,row2,"已保留进度，松手后可分次点选",Sky);
            else if(r.across(a.path.last(),next))top.center(mid,row2,"折叠海图  抬笔点对边的青色编号",Mint);
            else if(r.bridge(a.path.last(),next)>=0)top.center(mid,row2,"校炮手  直连远端炮，中间一格改为炮",Mint);
            else if(r.helmStep(a.path,next))top.center(mid,row2,"逆潮舵  接三炮以上，此笔不能再接蟹",Mint);
            else if(fromCrab && !near(a.path.last(),next))top.center(mid,row2,"捕蟹网  跳到青色编号，中间格不消耗",Mint);
            else if(fromCrab && r.canDive() && wanted!=Shot)top.center(mid,row2,"潜水员  同色两格可收尾，三格保留次数",Mint);
            else if(fromCrab)top.center(mid,row2,"蟹不计入下一段，同色至少再连 3 格",Mint);
            else if(wanted==Crab && partial.last==Coin)top.center(mid,row2,Text("跳帮手  少回 ")<<boardingCost(r.board[next].hp)<<" 蓝，不扣钱包金币",Gold);
            else if(wanted==Crab) {
                Text summary("这段炮伤 ");
                summary<<partial.volley;
                int need=r.board[next].hp-partial.volley;
                if(r.has(CrabTip) && !partial.kills)summary<<"   贯穿不扣炮伤";
                else if(need>0)summary<<"   还差 "<<need;
                else if(need<0)summary<<"   余伤 "<<-need;
                summary<<"   破蟹后可换色";
                top.center(mid,row2,summary,Sky);
            }
            else if(partial.kills && partial.segment<3 && r.canDive() && partial.last!=Shot)top.center(mid,row2,"潜水员  两格可收尾，三格保留次数",Mint);
            else if(partial.kills && partial.segment<3)top.center(mid,row2,Text("续连 ")<<partial.segment<<"/3  再连 "<<3-partial.segment<<" 枚同色就能成段",Mint);
            else top.center(mid,row2,a.keyboard?"移到亮框按 A，或按 Y 跟一步，B 退回":"按青色编号点选或划线，松手保留进度",Sky);
        }
    }else if(!receipt && a.inspectingCrab()) {
        Text info;
        const int hp=r.board[guide.crab].hp;
        info<<"蟹血 "<<hp;
        if(a.missedBy)info<<"   刚才差 "<<a.missedBy<<" 点，未出手";
        else if(guiding) {
            info<<"   "<<extra<<" 炮 "<<guide.volley;
            if(guide.pierced)info<<"   贯穿";
            info<<"   余伤 "<<guide.volley+guide.pierced-hp;
        }else info<<"   存活时来袭 +"<<r.clawDamage();
        top.center(mid,row1,info,a.missedBy?Coral:Paper);
        if(!guiding)top.center(mid,row2,"暂无直达炮路，可先消别处再试",Gold);
        else if(a.missedBy)top.center(mid,row2,Text("从青色 1 起连 ")<<extra<<" 炮，再连甲板蟹",Sky);
        else if(guide.example.len)top.center(mid,row2,Text("蓝标 ")<<extra<<" 炮破蟹，接绿标 3 枚"<<names[r.board[guide.example.last()].type]<<"，共 "<<guide.example.len<<" 格",Mint);
        else top.center(mid,row2,guide.continuation?"从青色 1 连到蟹，可停或再连同色 3 枚以上":
                        "从青色 1 连到蟹，这条路没有续连",Sky);
    }else if(valid) {
        top.center(mid,row1,effects(r,f,history),f.parried?Sky:Paper);
        bool fourthWard=false;
        if(hasPath && r.anchorBonus() && f.kinds[Ward]==3)
            for(int i=0;i<Cells;++i)fourthWard|=links.lit[i] && r.board[i].type==Ward;
        if(hasPath && !f.hull && r.anchorBonus() && !f.deflected) {
            top.center(mid,row2,fourthWard?"这笔会沉没，再接一盾可解锚":"这笔会沉没，可改连三修或四盾解锚",Coral);
        }else if(hasPath && !f.hull && r.raid() && !f.raidCut) {
            top.center(mid,row2,Text(f.cost?"这笔会沉没，取消施法试留 ":"这笔会沉没，连金试留 ")<<r.raidNeed()<<" 蓝退敌",Coral);
        }else if(hasPath && a.peril) {
            if(a.studying(LastChance) && r.shuffle)top.center(mid,row2,"这盘会沉没！按 Y 或点洗牌，不扣回合",Gold);
            else if(r.shuffle)top.center(mid,row2,Text("出手会沉没！可撤回或洗牌，剩 ")<<r.shuffle<<" 次",Coral);
            else top.center(mid,row2,"出手会沉没！可撤回试试别的路线",Coral);
        }else if(hasPath && !f.hull) {
            if(a.dragging)top.center(mid,row2,"这笔会沉没，松手暂停，可撤回换条路线",Coral);
            else top.center(mid,row2,links.count || guiding?"这笔会沉没，可续连或撤回":
                "这笔会沉没，可撤回换条路线",Coral);
        }else if(hasPath && (f.rescued || f.insured) && r.raid() && !f.raidCut) {
            top.center(mid,row2,Text("夜袭未解，将耗")<<(f.insured?" 10 金":"返魂钟")<<"，试留 "<<r.raidNeed()<<" 蓝",Gold);
        }else if(hasPath && (f.rescued || f.insured)) {
            top.center(mid,row2,f.insured?"致命伤，海险契约将扣 10 金，保留 6 船体":
                "致命伤，将消耗返魂钟，恢复到 10 船体",Gold);
        }else if(hasPath && f.instant) {
            top.center(mid,row2,"可续到四修正常出手，保留沙漏",Mint);
        }else if(hasPath && !a.suggested && a.canBoardHere()) {
            top.center(mid,row2,a.keyboard?"选蟹按 A 跳帮，少回 3 蓝，铁甲少回 4 蓝":"松手再点蟹跳帮，少回 3 蓝，铁甲少回 4 蓝",Gold);
        }else if(hasPath && f.boarded && f.last==Crab) {
            top.center(mid,row2,Text("跳帮少回 ")<<f.boarded<<" 蓝   "<<(r.canDive()?"盾修金两枚可收尾":"可续连或点出手"),Mint);
        }else if(hasPath && f.dived) {
            top.center(mid,row2,Text("潜水员  剩 ")<<2-r.dives()<<" 次，连第 3 枚保留次数",Gold);
        }else if(hasPath && !a.suggested && !f.folded && a.canCross()) {
            top.center(mid,row2,a.keyboard?"方向键向外移，按 A 跨边或原地出手":"松手点对边亮框跨边，或点出手",Mint);
        }else if(hasPath && r.anchorBonus() && f.hit<r.life) {
            if(f.deflected)top.center(mid,row2,Text("落锚已化解  来袭 -")<<f.deflected
                <<(r.wind()?(f.changedLead?"  同时避开逆风":"  仍有逆风 +6"):"  已计入预告"),Mint);
            else top.center(mid,row2,fourthWard?"三盾只能格挡，再连一盾可解锚":"落锚未解，这笔需要三修或四盾",Gold);
        }else if(hasPath && r.raid() && f.hit<r.life) {
            if(f.raidCut) {
                Text result("击退夜袭  来袭 -");
                result<<f.raidCut;
                if(!f.raidCost)result<<"  不耗蓝";
                if(r.wind())result<<(f.changedLead?"  已避风":"  逆风 +6");
                top.center(mid,row2,result,Mint);
            }else if(f.pearl)top.center(mid,row2,Text("退敌需 ")<<r.raidNeed()<<" 蓝，珍珠在格挡后才回蓝",Gold);
            else top.center(mid,row2,Text(f.cost?"施法后余 ":"本笔余 ")<<f.nextMana<<" 蓝，还差 "<<r.raidNeed()-f.nextMana<<" 蓝退敌",Gold);
        }else if(hasPath && r.flood() && f.foe) {
            if(f.surgeCut)top.center(mid,row2,Text("涌潮已打断  来袭 -")<<f.surgeCut<<"    不影响召蟹",Mint);
            else top.center(mid,row2,r.mana>=ManaStep?"涌潮未打断，预备施法可退潮":"涌潮未打断，可改连三枚金币",Gold);
        }else if(hasPath && f.gunShield) {
            top.center(mid,row2,"四炮护船  出手前为半血及以下，本笔 +4 盾",Mint);
        }else if(hasPath && f.spares) {
            top.center(mid,row2,"备件箱  额外修复 4 点，本战首次受损连修",Mint);
        }else if(hasPath && r.wind() && f.foe && !f.instant) {
            top.center(mid,row2,f.changedLead?"变招避风  已扣除 6 点来袭":"逆风  起手与上笔相同，已计入 6 点来袭",f.changedLead?Mint:Coral);
        }else if(hasPath && f.skill && r.course) {
            const auto& s=syllabus[r.activeCourse()];
            top.center(mid,row2,Text(s.title)<<"    "<<s.effect<<"    本战限一次",Mint);
        }else if(hasPath && f.salvo) {
            top.center(mid,row2,Text("熔弹齐射  +")<<AmmoDamage*f.salvo<<" 伤  穿甲 "<<AmmoPierce*f.salvo<<"  已计入预告",Gold);
        }else if(hasPath && f.cost && r.linkRules() && r.has(Smelter) && f.foe) {
            top.center(mid,row2,Text("施法后存弹 ")<<f.ammo<<"/3  下次不施法连炮打出",Gold);
        }else if(hasPath && f.melted) {
            if(r.manaRules())top.center(mid,row2,"熔金炮  4 蓝转 8 伤，施放技能可保留回蓝",Gold);
            else top.center(mid,row2,Text("熔金炮  转化 ")<<f.melted<<" 金  追加 "<<2*f.melted<<" 伤  实收 "<<f.gain<<" 金",Gold);
        }else if(hasPath && r.diveBonus() && f.foe) {
            if(f.deflected)top.center(mid,row2,responseTip(Text("拦截俯冲 -")<<f.deflected<<"，夺回 "<<f.recovered<<" 金",f),Mint);
            else if(f.recovered)top.center(mid,row2,Text("先承受俯冲，再靠反击夺回 ")<<f.recovered<<" 金",Gold);
            else top.center(mid,row2,Text("本笔未命中，将失去 ")<<r.recoverable<<" 金，直伤可拦截",Coral);
        }else if(hasPath && r.shoalRules() && r.enemy==2 && r.action()==Plunder && f.foe) {
            if(f.stolen)top.center(mid,row2,responseTip(Text("丢 ")<<f.stolen<<" 金，下击俯冲 +"<<f.stolen*DivePerCoin<<"，直伤可拦截",f),Gold);
            else top.center(mid,row2,responseTip(Text("金币安全，下击不会俯冲"),f),Mint);
        }else if(hasPath && r.shoalRules() && r.charging() && f.longChain && f.foe) {
            top.center(mid,row2,responseTip(Text(r.round%3?"截断蓄电！本击减 4，下一击减 5":"截断蓄电！下两击分别减 4、5"),f),Mint);
        }else if(hasPath && r.shoalRules() && r.charging() && f.foe && f.segment==3 && links.count) {
            bool fourth=false;
            for(int i=0;i<Cells;++i)fourth|=links.lit[i] && r.board[i].type==f.last;
            top.center(mid,row2,fourth?"再连 1 枚同色可截断蓄电":"破蟹后再接同色四枚，也能截断蓄电",Gold);
        }else if(hasPath && r.pryShell() && f.unload && f.foe) {
            top.center(mid,row2,"四连凿壳！穿甲并追加 2 伤，多连会失效",Gold);
        }else if(hasPath && r.pryShell() && !f.kills && f.foe && f.segment==3 && links.count) {
            bool fourth=false;
            for(int i=0;i<Cells;++i)fourth|=links.lit[i] && r.board[i].type==f.last;
            top.center(mid,row2,fourth?"再连一枚同色可凿壳，穿甲并追加 2 伤":"三连可破蟹，恰好四枚同色可凿壳",Gold);
        }else if(hasPath && r.action()==FogVolley && f.deflected && !f.combo && f.foe) {
            top.center(mid,row2,links.count?"已减伤 4，续连可改为减 8 并卸甲":"已减伤 4，雾甲仍在，这里无法续连",Mint);
        }else if(hasPath && r.action()==Needles && f.deflected && f.last==Shot && guiding && extra>0 && f.foe) {
            top.center(mid,row2,"已避开刺雨，再连炮弹会失去减伤",Gold);
        }else if(hasPath && r.action()==Needles && f.kinds[Shot]>3 && f.last!=Crab && f.foe) {
            top.center(mid,row2,"整笔超过三炮，无法避开刺雨",Gold);
        }else if(hasPath && r.action()==FollowUp && !f.deflected && r.lastLead()>=0 && f.foe) {
            top.center(mid,row2,Text("上一笔也从")<<names[r.lastLead()]<<"起手，换色可减伤 8",Gold);
        }else if(hasPath && r.action()==Bite && !f.deflected && f.foe && !f.combo &&
                 (f.last==Ward || f.last==Shot) && f.segment==3) {
            bool fourth=false;
            for(int i=0;i<Cells;++i)fourth|=links.lit[i] && r.board[i].type==f.last;
            if(fourth)top.center(mid,row2,Text("再连 1 枚")<<names[f.last]<<"，猛咬减伤 6",Gold);
            else top.center(mid,row2,"三枚无法逼退，另选亮框可连满四枚",Gold);
        }else if(hasPath && r.action()==Fury && !r.classic && !f.combo && f.kinds[Ward]==3 && f.foe) {
            if(links.count)top.center(mid,row2,Text("再连 1 盾打断重压，来袭 -")<<r.interruptDamage(),Gold);
            else top.center(mid,row2,"三盾只格挡，另选亮框起手可打断",Gold);
        }else if(hasPath && f.last==Crab && !a.suggested) {
            if(links.count && r.netJump(a.path,a.path.len)) {
                const char* tip=a.keyboard?"捕蟹网  两格内按 A 续连，蟹上按 A 出手":
                    !a.dragging?"捕蟹网  点亮框续连，或点出手":
                    links.hasJump(a.path.last())?"捕蟹网  划到远处亮框，近处亮框松手选中":
                    "捕蟹网  沿亮格续连，或松手点出手";
                top.center(mid,row2,tip,Mint);
            }else if(guide.example.len)top.center(mid,row2,Text("可在蟹上出手，或按绿标续接 3 枚")<<names[r.board[guide.example.last()].type],Mint);
            else if(links.count && r.canDive())top.center(mid,row2,Text("潜水员  盾修金两格可收尾  剩 ")<<2-r.dives()<<" 次",Mint);
            else top.center(mid,row2,links.count?"已破蟹！可停，或从亮格同色续连至少 3 枚":
                "已破蟹，附近没有三连，可在蟹上出手",Mint);
        }else {
            Text result=outcome(f,history?s.hp:r.hp);
            if(hasPath && f.last==Shot && guiding) {
                Text note;
                if(extra)note<<"    再连 "<<extra<<" 炮可破蟹";
                else if(guide.pierced)note<<"    贯穿不耗炮伤";
                else note<<"    可击破亮框甲板蟹";
                if(f.foe && textWidth(result)+textWidth(note)+12<=w)result<<note;
            }
            top.center(mid,row2,result,!f.hull?Coral:!f.foe?Gold:f.hurt?Paper:Mint);
        }
    } else if(receipt) {
        top.center(mid,row1,"已从战后进度恢复",Mint);
        top.center(mid,row2,"战斗收益已计入船体和金币",Fog);
    } else if(a.rejected==TooTough && !a.outside && inBoard(a.hover)) {
        const int hp=r.board[a.hover].hp;
        top.center(mid,row1,Text("这段炮伤 ")<<f.volley<<"   蟹血 "<<hp<<"   差 "<<hp-f.volley<<" 点",Coral);
        if(extra)top.center(mid,row2,Text("沿青标再连 ")<<extra<<(a.keyboard?" 炮可破蟹，B 撤回":" 炮可破蟹，松手不扣回合"),Sky);
        else top.center(mid,row2,a.keyboard?"这里接不上，按 B 撤回换个方向":"松手不扣回合，可查看其他炮路",Fog);
    } else if(a.outside || a.rejected!=None) {
        top.center(mid,row1,a.outside?"松手取消本次连线":reason(a.rejected),Coral);
        top.center(mid,row2,"本次松手不扣回合",Fog);
    } else if(hasPath) {
        Text line;
        if(f.steered)line<<"逆潮舵   盾接炮   ";
        if(f.boarded)line<<"跳帮破蟹   续连 ";
        else if(f.kills && !f.used)line<<"贯穿破蟹   续连 ";
        else if(f.kills)line<<"破蟹 -"<<f.used<<"   续连 ";
        const bool shortTail=f.kills && r.canDive() && f.last!=Shot && f.last!=Crab;
        line<<names[f.last]<<"  "<<f.segment<<(shortTail?"/2":"/3");
        top.center(mid,row1,line,Accent[f.last]);
        if(shortTail)top.center(mid,row2,links.count?"潜水员  两枚可收尾，三枚保留次数":"此处无法续连，退一格再选",links.count?Mint:Coral);
        else if(!links.count)top.center(mid,row2,a.keyboard?"这条路连不满 3 枚，按 B 撤回":"这条路连不满 3 枚，原路退回换方向",Coral);
        else if(a.continueTouch() && !a.castingNet() && !f.steered && !f.folded)
            top.center(mid,row2,"抬笔点远端亮框，或继续连线",Mint);
        else if(extra)top.center(mid,row2,Text("沿青标再连 ")<<extra<<" 炮，可破 "<<r.board[guide.crab].hp<<" 血蟹",Sky);
        else top.center(mid,row2,Text("还差 ")<<f.missing<<(a.keyboard?" 枚，可向亮格继续":" 枚，松手不扣回合"),Paper);
    } else if(a.path.cast && r.manaRules()) {
        top.center(mid,row1,Text(r.spell().name)<<"  已预备   本笔金币也计入法力",Gold);
        const int tier=hi(1,r.mana/ManaStep);
        top.center(mid,row2,Text(spellTiers[tier])<<"  "<<tier*ManaStep<<" 蓝   "<<r.spell().lines[tier-1],Sky);
    } else if(a.testingArt() && !r.round && !a.practiceBoard) {
        top.center(mid,row1,Text("试用  ")<<r.spell().name<<"    "<<(ds?"按 L":"点技能")<<"预备，已有 6 蓝",Gold);
        top.center(mid,row2,r.captain==Warden?"上排四炮破蟹，回接第二排四盾":"上排四炮破蟹，再沿右边连三金",Sky);
    } else if(s.shown && a.now-s.at<1900 && !r.recoverable &&
              !(r.shoalRules() && (r.enemy==1 || (r.enemy==2 && r.action()==Plunder))) && !bossNode(r.node()) && !r.responseLength() && !r.pryShell() && r.action()!=FogVolley && r.action()!=InkClaw && r.action()!=Fury && !r.warnsFury()) {
        top.center(mid,row1,Text("上回合  ")<<effects(r,s.result,true),Fog);
        if((r.triggers&NextTurn) || r.heldShot || r.sighted || r.delayedShield())top.center(mid,row2,preparation(r),Mint);
        else top.center(mid,row2,outcome(s.result,s.hp),Paper);
    } else if(a.studying(LastChance)) {
        if(r.shuffle) {
            top.center(mid,row1,"目标  活过这一击。先看险情，再洗牌",Gold);
            top.center(mid,row2,"换盘不扣回合，不耗灯火，每战次数有限",Paper);
        }else {
            top.center(mid,row1,"回合未变。连四炮破蟹，续盾破雾减伤 8",Gold);
            top.center(mid,row2,"想试试分步连线，点跟连或按 X 再按下",Sky);
        }
    } else if(a.studying(LongChain) && r.shuffle) {
        top.center(mid,row1,"目标  连满十格。左下起手，五炮破铁甲蟹",Gold);
        top.center(mid,row2,"再接同色四格。点跟连可分步练习",Sky);
    } else if((a.studying(Basic) || (!g.meta.voyages && !r.day && !r.round && !r.enemy)) && r.shuffle==1) {
        top.center(mid,row1,"按住拖动，同色连 3 枚以上，松手出招",Paper);
        const char* hints[]={"先连 3 炮破蟹，再斜连右下的炮弹","先连 3 炮破蟹，向右接盾格挡反击",
            r.manaRules()?"先连 3 炮破蟹，向上续金回蓝加盾":"先连 3 炮破蟹，向上接金币让收益翻倍"};
        top.center(mid,row2,a.training?"点跟连可分步练习，点示例看完整路线":hints[r.captain],Gold);
    } else {
        Text ready=preparation(r);
        if(r.anchorBonus())top.center(mid,row1,Text("落锚！本次来袭已含额外 ")<<r.anchorBonus()<<" 点攻击",Coral);
        else if(r.raid())top.center(mid,row1,Text("夜袭！本击含额外 ")<<r.raid()<<" 点攻击  护甲 "<<r.guard()+r.crabArmor(r.crabs()),Coral);
        else if(r.flood() && r.enemy==10 && r.escortArmor() && r.crabs())
            top.center(mid,row1,Text("涌潮 +")<<r.flood()<<"  每蟹供甲 "<<r.crabArmor(1)<<"，破蟹下笔减甲",Coral);
        else if(r.flood())top.center(mid,row1,Text("涌潮！首击已含额外 ")<<r.flood()<<" 点攻击",Coral);
        else if(r.action()==Slam)top.center(mid,row1,"巨钳砸落！主动连盾反弹，回合末召蟹",Coral);
        else if(!r.classic && r.enemy==8 && r.action()==Pincer)
            top.center(mid,row1,Text("夹击！每只存活蟹追加 ")<<r.clawDamage()<<" 点，先破蟹",Coral);
        else if(r.challenge(DoubleCrab) && !r.round)top.center(mid,row1,"每蟹供甲 4，破蟹立即免蟹伤，下笔减甲",Coral);
        else if(r.wind())top.center(mid,row1,Text("逆风  上笔从")<<names[r.lastColor-1]<<"起手，换色可少受 6 点",Gold);
        else top.center(mid,row1,r.tactic(r.enemy),Paper);
        if(r.raid() || (r.flood() && r.enemy==10 && r.escorts()))top.center(mid,row2,ready,Gold);
        else if(r.alertArmor() && (!r.round || !textWidth(ready) || r.action()==FogVolley || r.action()==Crash))
            top.center(mid,row2,Text("增援甲 ")<<r.alertArmor()<<(!r.linkRules()?"  炮弹同笔连盾或金币可绕过":
                r.has(IronBridge)?"  炮配 3 盾、4 金或 3 修绕甲":"  炮配 3 盾或 4 金绕甲"),Gold);
        else if(!r.round && r.flag(SpellTask))top.center(mid,row2,Text("引潮旗  来袭已含 +")<<SpellRisk<<"，本笔施法可免",Coral);
        else if(!r.round && r.flag(SwiftTask))top.center(mid,row2,Text("先锋旗  本笔连炮 +")<<SwiftDamage<<"  第三击起来袭 +"<<SwiftRisk,Gold);
        else if(r.flag(ShellTask) && r.crabs() && (!r.round || !textWidth(ready)))
            top.center(mid,row2,Text("碎甲旗  破蟹每只 +")<<ShellDamage<<" 伤  存活蟹来袭 +"<<ShellRisk,Gold);
        else if(r.flag(SwiftTask) && r.round>=2 && !textWidth(ready))top.center(mid,row2,Text("先锋旗  本轮来袭已含额外 ")<<SwiftRisk<<" 点攻击",Coral);
        else if(textWidth(ready))top.center(mid,row2,ready,Gold);
        else if(r.refit && r.supply==RepairKit && !r.sparesUsed && r.hp<r.maxhp)
            top.center(mid,row2,"备件箱可用  连修额外回复 4 点",Mint);
        else if(r.course && !(r.practiced&(1u<<(r.course-1)))) {
            const auto& s=syllabus[r.activeCourse()];
            top.center(mid,row2,Text(s.title)<<" 可用    "<<s.task,Mint);
        }
        else if(r.canBoard() && r.crabs())top.center(mid,row2,"跳帮可用  连金点蟹，普通 3 格，铁甲 4 格",Mint);
        else if(r.has(Net) && r.crabs())top.center(mid,row2,"捕蟹网  首次破蟹可划到两格内的亮框",Mint);
        else if(r.armoredCrab() && r.crabs())top.center(mid,row2,a.keyboard?"移到铁甲蟹按 A 查看破蟹炮路":"点铁甲蟹看破蟹炮路，不扣回合",Gold);
        else if(r.crabs() && !r.round)top.center(mid,row2,a.keyboard?"移到蟹上按 A 查看破蟹炮路":"点甲板蟹查看炮路，按青色数字连线",Sky);
        else top.center(mid,row2,a.keyboard?"方向键移动   A 确认   B 撤回   X 提示":r.passiveLine(),Fog);
    }
}

void View::board() const {
    const auto& l=a.layout;
    const bool playback=a.page==Page::Replay;
    Path recorded{};
    if(playback) {
        recorded=a.strike.path;
        recorded.len=lo(recorded.len,1+recorded.len*a.replay.elapsed/950);
    }
    const Path& p=playback?recorded:a.path;
    const Tile* grid=playback?a.strike.before:r.board;
    const int converted=r.convertedAt(p,p.len);
    const int changed=playback?a.strike.result.converted:converted<0?-1:p.cell[converted];
    const int d=l.pitch,half=d/2,icon=ds?30:43;
    if(a.strike.active(a.now) && !p.len && a.now-a.strike.at<Strike::Cascade) {
        cascade(int(a.now-a.strike.at));
        return;
    }
    int index[Cells]={},ghost[Cells]={};
    const auto& course=a.crabGuide;
    const auto& guide=a.tracing()?a.example:course.display();
    const auto follow=[&](int n){return !a.tracing() && course.example.len && n>course.path.len;};
    const bool show=a.tracing() || (!a.outside && !a.suggested && (a.rejected==None || a.rejected==TooTough));
    if(show)for(int j=p.len;j<guide.len;++j)ghost[guide.cell[j]]=j+1;
    for(int i=0;i<p.len;++i)index[p.cell[i]]=i+1;
    lower.plate({l.board.x-3,l.board.y-3,l.board.w+6,l.board.h+6},Deep,6);
    for(int i=0;i<Cells;++i) {
        int x=l.centerX(i),y=l.centerY(i);
        auto type=grid[i].type;
        const bool on=index[i]!=0;
        const bool link=links.lit[i];
        Ink base=type==Crab?rgb(0x682e3b):rgb(0x193b50);
        Ink rim=type==Crab?(grid[i].hp>=8?Sky:rgb(0xd45951)):rgb(0x31566a);
        if(link)rim=type==Crab?Mint:Accent[type];
        if(ghost[i] && type!=Crab) {
            rim=follow(ghost[i])?Mint:Sky;
            base=follow(ghost[i])?rgb(0x144938):rgb(0x124665);
        }
        if(a.nextTraceCell()==i) {rim=Paper;base=rgb(0x235879);}
        if(show && i==course.crab)rim=course.path.len?Mint:Coral;
        if(on) {
            base=type==Crab?rgb(0x237462):rgb(0x755132);
            rim=type==Crab?Mint:Gold;
        }
        Rect tile{x-half+1,y-half+1,d-2,d-2};
        lower.plate(tile,rim,4);
        int inset=on || link || ghost[i] || grid[i].hp>=8?2:1;
        lower.plate({tile.x+inset,tile.y+inset,tile.w-2*inset,tile.h-2*inset},base,3);
        lower.fill(tile.x+4,tile.y+tile.h-inset-2,tile.w-8,2,on?rgb(0x583523):rgb(0x102c41));
    }
    if(show)for(int j=hi(p.len,1);j<guide.len;++j) {
        int n=guide.cell[j-1],m=guide.cell[j];
        int x=l.centerX(n),y=l.centerY(n),dx=l.centerX(m)-x,dy=l.centerY(m)-y;
        if(r.across(n,m))continue;
        // Dotted cyan approach, distinct from the solid committed gold stroke.
        for(int k=3;k<=7;k+=2) {
            int u=x+k*dx/10,v=y+k*dy/10;
            lower.fill(u-2,v-2,5,5,Deep);
            lower.fill(u-1,v-1,3,3,follow(j+1)?Mint:Sky);
        }
    }
    for(int i=1;i<p.len;++i) {
        int n=p.cell[i-1],m=p.cell[i];
        int x=l.centerX(n),y=l.centerY(n),u=l.centerX(m),v=l.centerY(m);
        if(r.across(n,m)) {
            // Draw two short exit marks, never a line through untouched cells.
            const int dx=x==u?0:(x<u?-half:half),dy=y==v?0:(y<v?-half:half);
            lower.line(x,y,x+dx,y+dy,Mint,4);
            lower.line(u,v,u-dx,v-dy,Mint,4);
            continue;
        }
        if(!near(n,m)) {
            for(int k=1;k<10;++k) {
                int dx=x+(u-x)*k/10,dy=y+(v-y)*k/10;
                lower.fill(dx-3,dy-3,7,7,Deep);
                lower.fill(dx-2,dy-2,5,5,Mint);
            }
            continue;
        }
        lower.line(x,y,u,v,Deep,ds?7:9);
        lower.line(x,y,u,v,grid[n].type==Crab?Mint:Gold,ds?3:5);
    }
    for(int i=0;i<Cells;++i) {
        int x=l.centerX(i),y=l.centerY(i);
        const auto t=grid[i];
        bool on=index[i]!=0;
        const int size=on || ghost[i]?icon-4:icon;
        lower.icon(i==changed && on?Shot:t.type,x,y,size);
        if(t.type==Coin && r.manaRules() && !(i==changed && on)) {
            // A cyan bolt distinguishes charging tiles from the gold purse.
            const int bx=x+half-(ds?9:12),by=y+half-(ds?9:12);
            const int d=ds?4:6;
            lower.diamond(bx,by,d+3,Deep);
            lower.line(bx+1,by-d,bx-2,by,Sky,2);
            lower.line(bx-2,by,bx+2,by,Sky,2);
            lower.line(bx+2,by,bx-1,by+d,Sky,2);
        }
        if(i==changed && on)lower.star(x+half-7,y+half-8,Mint,4);
        if(!p.len && links.lit[i])corners(lower,x,y,d,t.type==Ward?Sky:Accent[t.type]);
        if(t.type==Crab) {
            int by=y+half-16;
            if(t.hp>=8 && !on && !ghost[i])lower.icon(Ward,x-half+8,y-half+8,14);
            lower.box({x+half-19,by,18,15},on?rgb(0x105445):t.hp>=8?rgb(0x2363a5):rgb(0x931f35),on?Mint:t.hp>=8?Sky:Coral,2);
            lower.center(x+half-10,by+1,on?"OK":(const char*)(Text()<<t.hp),Paper);
            if(on)lower.star(x-half+6,y+half-7,Mint,4);
        }
        if(on || ghost[i]) {
            int bx=x-half+1,by=y-half+1;
            Ink ink=t.type==Crab?Mint:on?Gold:follow(ghost[i])?Mint:Sky;
            lower.plate({bx,by,16,14},ink,2);
            lower.center(bx+8,by+1,Text()<<(on?index[i]:ghost[i]),Deep);
        } else if(p.len && links.lit[i]) {
            if(r.across(p.last(),i))corners(lower,x,y,d,Mint);
            else if(r.bridge(p.last(),i)>=0)corners(lower,x,y,d,Gold);
            else if(r.helmStep(p,i))corners(lower,x,y,d,Sky);
            else if(r.netJump(p,p.len)) {
                const bool aim=a.dragging && a.hover==i && near(p.last(),i);
                corners(lower,x,y,d,aim?Paper:Mint);
            }
            int sx=t.type==Crab && t.hp>=8?x+half-7:x-half+7;
            lower.star(sx,y-half+7,t.type==Crab?Mint:Accent[t.type],3+int(a.now/250%2));
        }
        if(a.nextTraceCell()==i){
            corners(lower,x,y,d,a.now/400%2?Sky:Paper);
            lower.star(x+half-7,y-half+7,Paper,3+int(a.now/280%2));
        }
        if(show && i==course.crab)corners(lower,x,y,d,course.path.len?Mint:Coral);
        if((!playback && a.keyboard && a.cursor==i) || (!a.tracing() && p.last()==i))
            corners(lower,x,y,d,playback?Paper:a.keyboard?Mint:Paper);
        if(a.rejected!=None && a.hover==i)corners(lower,x,y,d,Coral);
    }
}
} // namespace mh
