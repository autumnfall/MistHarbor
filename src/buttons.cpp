#include "view.hpp"

namespace mh {
namespace {
void option(Canvas c,Rect b,bool ds,int icon,const char* name,const char* line,const char* extra,Ink ink) {
    const int x=b.x+(ds?55:71);
    c.icon(icon,b.x+(ds?26:35),b.cy()-1,ds?33:44);
    if(extra && *extra) {
        int j=ds?15:21;
        c.text(x,b.cy()-j-6,name,ink);
        c.text(x,b.cy()-6,line,Paper);
        c.text(x,b.cy()+j-6,extra,Fog);
    } else {
        int j=ds?9:14;
        c.text(x,b.cy()-j-6,name,ink);
        c.text(x,b.cy()+j-6,line,Paper);
    }
}
void arrow(Canvas c,int x,int y,Ink color) {
    c.line(x-3,y-4,x+1,y,color,2);
    c.line(x+1,y,x-3,y+4,color,2);
}
// All three states also have different silhouettes on a monochrome screen.
void ribbon(Canvas c,int x,int mid,int size,Ink color,bool won,bool locked) {
    const int u=size/4;
    if(locked) {
        c.box({x-2*u,mid-3*u,4*u,4*u},Panel,Edge,u);
        c.plate({x-3*u,mid-u,6*u,4*u},Edge,u);
        c.diamond(x,mid+u,2,Deep);
        return;
    }
    const int y=mid-u;
    if(!won) {
        c.diamond(x,y+u,size,Edge);
        c.diamond(x,y+u,size-2,Panel);
        c.star(x,y+u,Fog,u);
        return;
    }
    for(int d=-1;d<=1;d+=2) {
        c.line(x+d*u,y+u,x+d*2*u,y+5*u,Brass,2*u+1);
        c.line(x+d*u,y+u,x+d*2*u,y+5*u-1,color,2*u-1);
    }
    c.diamond(x,y+1,size+1,Brass);
    c.diamond(x,y,size,Gold);
    c.diamond(x,y,size-u,Deep);
    c.diamond(x,y,size-u-2,color);
    c.star(x,y,Paper,2*u);
    c.dot(x,y-size,Paper);
}
void destination(Canvas c,Rect b,bool ds,const Run& r,int node) {
    const int foe=r.lineup[r.day][0],mid=b.cx();
    const auto& monster=foes[foe];
    const int body=ds?92:b.h-108;
    const int cy=b.y+body/2+(ds?3:8),size=lo(body-8,ds?82:112);
    const int left=b.x+(ds?16:15);
    c.image(actors[foe+1],left,cy-size/2,size,size);
    int x=left+size+(ds?16:14);
    c.text(x,cy-(ds?36:46),Text(locations[node])<<"   /   生命 "<<r.encounterLife(),node>=Elite?Coral:Gold);
    c.text(x,cy-(ds?16:20),monster.name,Paper,2);
    Text hits("来袭  ");
    hits<<r.openingAttack(0,0)<<"/"<<r.openingAttack(0,1)<<"/"<<r.openingAttack(0,2);
    if(r.guardianBoost())hits<<"  含每击+"<<r.guardianBoost();
    c.text(x,cy+(ds?18:24),hits,Coral);
    const int divider=b.y+body+(ds?6:13);
    c.fill(b.x+16,divider,b.w-32,1,Edge);
    c.diamond(mid,divider,3,Brass);
    c.center(mid,divider+(ds?9:18),r.tactic(foe),Paper);
    const char* next=node==Finale?"决战，带着余金与灯火归港":"击败后招募船员";
    if(node==Gate) {
        auto kind=r.rewardKind(node);
        next=kind==RewardKind::Crew?"击败后招募船员，进入补给港":
            kind==RewardKind::Treasure?"击败后选遗物，进入补给港":"击败后领补给，进入补给港";
    }
    c.center(mid,divider+(ds?31:48),Text(next)<<"  >",Gold);
}
int nodeIcon(int n) { return n==Beacon?5:lo(11,6+n); }
const char* desc(int n) {
    const char* labels[]={
        "击败海兽，招募一名船员","打捞船员、金币或修复船体","冒险取遗物，或强化炮弹和护盾",
        "花金币购入船员、遗物或修理","免费修复或升级修理、金币",
        "迎战强敌，赢取遗物与 3 灯火","击败夜潮之主，带着灯火回港",
        "打败首领，领取遗物并进入补给港","护送商队，领金币和补给","备好下战炮弹、护盾或领取 5 金币"
    };
    return labels[n];
}
const char* shopDescription(const Run& r,int i) {
    Stage s=r.stage;
    if(s==Salvage)return i==1?"打开钱箱  /  金币 +8":"回收木料  /  修复 7 点船体";
    if(s==Storm)return i==1?"淬炼炮膛  /  每段炮弹伤害 +2":"加固舷窗  /  每段护盾 +2";
    if(i==0)return "全面检修  /  修复 15 点船体";
    if(i==2 && r.manaRules())return r.coinBoost()==ExtraCap?"领取补贴  /  首段回蓝已满":"改造电池  /  每战首段金币回蓝 +1";
    return i==1?"改造工具  /  每段修理 +2":"扩建货舱  /  每段金币 +2";
}
Text tradeoff(const Run& r,int i) {
    Text note;
    if(r.stage==Salvage && i==1) {
        if(r.sector()<2)note<<"可在补给港购物，余金可换灯火";
        else note<<"余金预计兑换灯火 "<<r.gold/10<<" → "<<(r.gold+8)/10;
    }else if(r.stage==Salvage)note<<"船体 "<<r.hp<<" → "<<lo(r.maxhp,r.hp+7)<<"  /  上限 "<<r.maxhp;
    else if(r.stage==Storm)note<<(i==1 || r.heirloomRules()?"本航程内生效":"另得 3 金币");
    else note<<(i==0?"船体不会超过上限":i==1?"同时修复 6 点船体":"另得 4 金币");
    return note;
}
void perk(Canvas c,Rect b,const Run& r,int id,bool enabled,int fee=0) {
    if(id<0) {c.center(b.cx(),b.cy()-6,r.stage==Salvage || r.stage==Storm?"已无可用物品":"已售空",Fog);return;}
    const auto p=r.perkInfo(id);
    bool compact=b.w<=305;
    int x=b.x+(compact?43:58);
    int info=b.x+(compact?120:135), gap=compact?17:22;
    itemArt(c,id,b.x+(compact?22:30),b.cy(),compact?29:42);
    c.text(x,b.cy()-gap/2-6,p.name,isPersonal(id)?CaptainInk[r.captain]:!isCrew(id)?Gold:Accent[p.color]);
    Text price;
    bool risk=false;
    if(fee) {
        risk=enabled && r.warnsPayment(fee,id);
        price<<fee<<" 金";
        if(risk)price<<" 余"<<r.gold-fee;
    }
    else if(r.stage==Trade || r.stage==Camp) {
        const int cost=r.cost(id);
        risk=enabled && r.warnsPayment(cost,id);
        const char* tag=isPersonal(id)?branchName(id):isDeep(id)?"深海":r.imported(id)?"特供":"";
        if(*tag)price<<tag<<(risk?"":" ");
        if(risk)price<<cost<<"金余"<<r.gold-cost;
        else price<<cost<<" 金";
    }
    else if(r.stage==Storm || r.stage==Salvage)price<<"船体 -"<<(r.stage==Storm?7:4);
    else if(isPersonal(id))price<<branchName(id)<<"流";
    else if(isDeep(id))price<<(isCrew(id)?"深海船员":"深海遗物");
    else price<<(!isCrew(id)?"通用遗物":"通用船员");
    c.text(x,b.cy()+gap/2-6,price,risk?Gold:enabled?Fog:Coral);
    c.text(info,b.cy()-gap/2-6,p.line1,Paper);
    c.text(info,b.cy()+gap/2-6,p.line2,Fog);
}
}

void View::card(const Button& button,bool lit) const {
    const Rect b=button.rect;
    const Op op=button.op;
    const int i=button.option;
    auto c=lower;
    switch(op) {
    case Op::Choose:{
        const char* traits[]={"四炮加伤，半血时再加盾","连盾反击，破蟹续盾全反","金币攻防，破蟹续金加盾"};
        int size=lo(b.h-10,ds?50:77);
        c.image(faces[i],b.x+6,b.cy()-size/2-1,size,size);
        int x=b.x+size+(ds?15:19);
        c.text(x,b.cy()-(ds?18:24),captains[i].name,CaptainInk[i]);
        c.text(x+57,b.cy()-(ds?18:24),captains[i].trait,Paper);
        c.text(x+120,b.cy()-(ds?18:24),ability(i,a.chosenForm(i)).name,Sky);
        c.text(x,b.cy()+(ds?3:6),traits[i],Fog);
        if(i==a.who)c.diamond(b.x+b.w-16,b.cy()-1,5,Gold);
        break;
    }
    case Op::Level:{
        static const char* names[]={"造船厂","招募所","藏宝阁","炮手","铁卫","私掠者","补给站","灯塔"};
        static const char* powers[]={"初始船体与上限各 +3","解锁新船员，免费重选 +1","解锁新遗物，初始金币 +3"};
        const int level=a.game.meta.rank(i);
        const int cost=a.game.meta.cost(i);
        const int size=ds?35:48;
        if(i>=3 && i<=5)c.image(faces[i-3],b.x+9,b.cy()-size/2,size,size);
        else c.icon(i==0?10:i==1?6:i==2?9:i==6?7:5,b.x+(ds?26:34),b.cy(),size);
        int x=b.x+(ds?53:69);
        c.text(x,b.cy()-17,Text(names[i])<<"  "<<level<<"/2",Gold);
        Text effect;
        if(i<3)effect<<powers[i];
        else if(i<=5) {
            if(level>=2)effect<<"专属遗物已全部开放";
            else effect<<"开放 "<<perks[unlockItem(i-3,level+1)].name<<"   专属 "<<level+4<<"/6";
        }else if(i==6)effect<<(!level?"出港可选预支薪金或蓄能瓶":level==1?"解锁半血保护的应急浮舱":"出港时可选三种补给之一");
        else effect<<(!level?"海域委托，预览沉船船员":level==1?"提前预览下一个补给港的遗物":"灯塔委托，预览船员与遗物");
        c.text(x,b.cy()+3,effect,Paper);
        Text price;
        if(cost<0)price<<"满级";else price<<cost<<" 灯火";
        c.right(b.x+b.w-14,b.cy()-17,price,button.enabled?Mint:Fog);
        break;
    }
    case Op::ExportFile:
        option(c,b,ds,7,"导出副本",a.sdCard?"存到 SD 卡的 export.sav":"保存为本地 .sav 文件",nullptr,Gold);
        break;
    case Op::ImportFile:
        option(c,b,ds,9,"导入存档",a.sdCard?"预览 /3ds/MistHarbor/import.sav":"选择本地文件，预览后再确认",nullptr,Mint);
        break;
    case Op::UndoImport:
        option(c,b,ds,5,"恢复导入前的进度","查看最近一次导入时保留的存档",nullptr,Sky);
        break;
    case Op::Target:{
        if(i==DrawSlot) {
            const bool selected=a.target==DrawSlot;
            const int gap=ds?9:13, x=b.x+lo(26,b.h/2);
            if(selected) {
                const int size=lo(44,b.h-6);
                c.image(actors[drillTargets[a.lastDraw].enemy+1],x-size/2,b.cy()-size/2,size,size);
            }else {
                c.box({x-14,b.cy()-14,28,28},Deep,Gold,5);
                c.center(x,b.cy()-11,"?",Gold,2);
            }
            c.text(x+24,b.cy()-gap-6,selected?"再抽一签":"随机对手",Gold);
            if(a.drawCount)c.text(x+24,b.cy()+gap-6,Text("已抽 ")<<a.drawCount<<"/"<<Lessons-1,Mint);
            else c.text(x+24,b.cy()+gap-6,"十四签不重样",Fog);
            break;
        }
        const auto& target=drillTargets[i];
        const auto& foe=foes[target.enemy];
        const int size=lo(b.h-6,ds?(i>=LessonPage?72:48):i>=LessonPage?95:66);
        c.image(actors[target.enemy+1],b.x+3,b.cy()-size/2,size,size);
        const int x=b.x+size+8, gap=ds?10:15;
        c.text(x,b.cy()-gap-6,foe.name,lit?Gold:Paper);
        c.text(x,b.cy()+gap-6,target.name,i==a.target?Mint:Fog);
        break;
    }
    case Op::Side:{
        const int n=r.route[r.day][i];
        if(battleNode(n) && r.lanes()==1){
            destination(c,b,ds,r,n);
        }else if(battleNode(n)) {
            const int foe=r.lineup[r.day][i],size=lo(b.h-9,ds?44:64);
            c.image(actors[foe+1],b.x+6,b.cy()-size/2,size,size);
            int x=b.x+size+12;
            Text title(locations[n]);
            title<<"  "<<foes[foe].name<<"  生命 "<<r.encounterLife(i);
            const char* mark[]={"推荐","蓄电","夺金","","召蟹","猛攻","夺金","护甲 2","巨钳","护甲 2","重压",
                "刺雨","吸潮","追拳","雾炮"};
            static_assert(sizeof mark/sizeof mark[0]==FoeCount,"Missing route marker");
            if(foe>=Puffer || (r.shoalRules() && (foe==1 || foe==2))) {
                title<<"  "<<(foe==2?"俯冲":mark[foe]);
                if(r.armored(n))title<<" 铁甲蟹";
            }else if(r.shoalRules() && (foe==7 || (foe==4 && r.sector()==1))) {
                title<<(foe==7?"  凿壳":"  墨爪");
                if(r.armored(n))title<<" 铁甲蟹";
            }else if(r.deepWater() && (foe==4 || foe==5)) {
                title<<(foe==4?"  墨爪":"  猛咬")<<" 铁甲蟹";
            }else if(r.rivalSkills() && (foe==6 || foe==9)) {
                title<<(foe==6?"  追金":"  冲撞");
                if(r.armored(n))title<<" 铁甲蟹";
            }
            else if(r.armored(n))title<<"  铁甲蟹";
            else if(*mark[foe])title<<"  "<<mark[foe];
            const int gap=ds?9:14;
            c.text(x,b.cy()-gap-6,title,n==Elite?Coral:Gold);
            Text detail("攻击 ");
            detail<<r.openingAttack(i,0)<<"/"<<r.openingAttack(i,1)<<"/"<<r.openingAttack(i,2)<<"   ";
            const int prize=r.spoilsAt(n)+r.bountyGold();
            if(!r.day && !r.claimedFirst()) {
                detail<<"专属可选  ";
                if(n==Elite && !r.commission(n))detail<<"灯火 +3";else detail<<prize<<" 金";
            }
            else {
                auto kind=r.rewardKind(n);
                detail<<(kind==RewardKind::Supplies?"补给":kind==RewardKind::Treasure?"遗物":"船员");
                if(n==Elite && !r.commission(n))detail<<"  灯火 +3";else detail<<"  "<<prize<<" 金";
            }
            if(n==Elite && r.warnsAnchor())detail<<"  落锚 +"<<r.anchorDamage();
            else if(n==Elite && r.warnsRaid())detail<<"  夜袭 -"<<r.raidStep();
            else if(n==Elite && r.lastHunt())detail<<"  首领 +"<<r.fifthIncrease();
            else if(n==Elite && r.bossBoost() && !r.pursuit())detail<<"  首领 -2";
            else if(n==Elite && r.reinforcement().level)detail<<"  增援甲 "<<r.reinforcement().armor;
            c.text(x,b.cy()+gap-6,detail,Paper);
        }else if(n==Wreck && r.rescue>=0)
            option(c,b,ds,nodeIcon(n),"灯塔侦察  /  沉船",Text("救出")<<perks[r.rescue].name<<"需 4 船体，或打捞补给",nullptr,Sky);
        else {
            const char* text=desc(n);
            if(r.manaRules() && n==Haven)text="修船、强化修理或提升首段回蓝";
            if(!r.classic && n==Wreck) {
                auto kind=r.rewardKind(n);
                if(kind==RewardKind::Supplies)text="救人得 2 灯火，也可取钱或修船";
                if(kind==RewardKind::Treasure)text="打捞遗物、金币或修复船体";
            }else if(!r.classic && n==Squall && r.rewardKind(n)==RewardKind::Supplies)
                text="打捞 3 灯火，也可强化炮或盾";
            option(c,b,ds,nodeIcon(n),locations[n],text,nullptr,Gold);
        }
        break;
    }
    case Op::Pack:{
        if(!i) {
            option(c,b,ds,7,"直接启航","暂未建成补给站，可先选择试炼","在港口建设第三页解锁补给",Gold);
            break;
        }
        const int icon=i==AdvancePay?Coin:i==FreshDeck?Shot:Fix;
        const auto& refit=challenges[i-1];
        Text effect,tip;
        if(g.meta.refits&trialBit(i-1)) {
            if(i==AdvancePay)tip<<"三海共 "<<3*Commission+1<<" 金，打赢才到账";
            else if(i==FreshDeck)tip<<"首回合连 5 金即可施放中档技能";
            else {
                const int base=(a.orders&Shortage)?3:3*Stats{}.fix;
                tip<<"连 3 修时，修理 "<<base<<" → "<<base+ExtraRepairs;
            }
            option(c,b,ds,icon,refit.refit,refit.effect,tip,Mint);
            break;
        }
        if(i==AdvancePay) {
            const int level=g.meta.level[2];
            effect<<"出港 +"<<AdvanceGold<<" 金    "<<departureGold(level,false)<<" → "<<departureGold(level,true)<<" 金";
            tip<<"通常船员 7 金，通用遗物 12 金";
        }else if(i==FreshDeck) {
            const int style=g.meta.selected[a.who];
            const bool feint=style && classId(a.who,style-1)==Feint;
            effect<<"每海首场强敌和首领战，开局 +"<<FlaskMana<<" 蓝";
            const auto& spell=ability(a.who,a.chosenForm(a.who));
            tip<<"起手可用"<<spell.name<<"  ";
            if(a.who==Corsair)tip<<"最多夺 "<<spell.power[1]+(feint?3:0)<<" 攻";
            else tip<<spell.lines[0];
        }else {
            effect<<"每海抵消半血线以下的 "<<ImprovedFloat<<" 点战损";
            tip<<"三海最多减伤 "<<Sectors*ImprovedFloat<<"，不触发反击";
        }
        option(c,b,ds,icon,provisions[i],effect,tip,Gold);
        break;
    }
    case Op::RestChoice:{
        const char* title[]={"","全面修复","船匠整备","领取补给"};
        const char* effect[]={"","修复 12 点船体，不超过上限",r.manaRules()?"修复 5 船体，强化炮、盾、修或回蓝":"修复 5 船体，选一类每段 +2，可叠加","获得 6 金币和 1 次免费重选"};
        option(c,b,ds,i==Repairs?10:i==Improve?Fix:Coin,title[i],
               button.enabled?effect[i]:"船体已满，请选择其他补给",nullptr,button.enabled?Mint:Fog);
        break;
    }
    case Op::Tune:{
        const int x=b.cx(),y=b.cy();
        const int bonus=r.segmentBonus(i),trio=3*r.stats().perTile(i)+bonus;
        c.icon(i,x,y-(ds?25:43),ds?26:40);
        if(i==Coin && r.manaRules()) {
            const int n=r.coinBoost();
            c.center(x,y-(ds?8:14),"法力",Sky);
            if(n<ExtraCap)c.center(x,y+8,Text("每战首段 +")<<n<<" → +"<<n+1,Mint);
            else c.center(x,y+8,"首段已满 +2",Fog);
            c.center(x,y+(ds?24:31),"每枚金币回 1 蓝",Gold);
            break;
        }
        c.center(x,y-(ds?8:14),names[i],Accent[i]);
        c.center(x,y+8,Text("每段 +")<<bonus<<" → +"<<bonus+BoostPerRank,Mint);
        c.center(x,y+(ds?24:31),Text("三连 ")<<trio<<" → "<<trio+BoostPerRank,Gold);
        break;
    }
    case Op::SelectContract:{
        const int id=r.contract(i),fee=Run::contractFee(i);
        if(id<0)c.center(b.cx(),b.cy()-6,i?"暂无可签约遗物":"暂无可签约船员",Fog);
        else perk(c,b,r,id,r.gold>=fee,fee);
        break;
    }
    case Op::Pick: case Op::Buy:
        if((r.stage==Salvage || r.stage==Storm) && i==0 && r.offers[0]<0 && !r.classic) {
            bool storm=r.stage==Storm;
            option(c,b,ds,5,storm?"打捞沉没的航灯":"救援遇险船员",
                storm?"船体 -7，本局灯火 +3":"船体 -4，本局灯火 +2",nullptr,button.enabled?Gold:Fog);
        }else if(r.stage==SignalTower) {
            const char* title[]={"引燃火药","吊起盾板","领取酬金"};
            const char* detail[]={"下战首段炮伤 +6，可用来破蟹","下战首回合自动获得 8 护盾","获得 5 金币，保留已选补给"};
            option(c,b,ds,i==0?Shot:i==1?Ward:Coin,title[i],button.enabled?detail[i]:"已备好这份补给",nullptr,Gold);
        }else if(r.service(i)) {
            const char* title[]={"备用火药","备用盾板","采购灯油"};
            const char* note[]={"下战首段炮伤 +6","下战首回合护盾 +8","本局灯火 +1，结算时带回"};
            Text detail(i==r.kit-1?"已备好这份补给":note[i]);
            if(i!=2 && r.kit && i!=r.kit-1)detail<<"，替换原补给";
            Text cost(title[i]);
            cost<<"  /  "<<r.price(i)<<" 金";
            if(button.enabled && r.warnsPayment(r.price(i)))cost<<"  余 "<<r.gold-r.price(i)<<" 金";
            option(c,b,ds,i==2?5:i==0?Shot:Ward,cost,detail,nullptr,
                button.enabled?Gold:Fog);
        }else if(r.stage==Prize && r.offers[i]<0) {
            const SupplyCard card=r.supplyCard(i);
            if(card==SupplyCard::Powder || card==SupplyCard::Shields) {
                const bool ammo=card==SupplyCard::Powder;
                if(r.storesCargo()) {
                    Text line("每场首领战");
                    if(ammo)line<<"首段炮伤 +"<<GatePowder;
                    else line<<"第 2 回合 +"<<GateShield<<" 盾";
                    option(c,b,ds,ammo?Shot:Ward,ammo?"领取火药":"领取盾板",line,
                           ammo?"留到开炮，可破蟹、叠加下战补给":"承受第二击，可叠加下战补给",Gold);
                }else option(c,b,ds,ammo?Shot:Ward,ammo?"领取火药":"领取盾板",
                            ammo?"下战首段炮伤 +6，可用来破蟹":"下战首回合护盾 +8",nullptr,Gold);
            }else if(card==SupplyCard::Planks) {
                option(c,b,ds,Fix,"回收木料",Text("修复 ")<<lo(5,r.maxhp-r.hp)<<" 船体，获得 2 金币",nullptr,Gold);
            }else if(card==SupplyCard::Draft) {
                option(c,b,ds,5,"备好补给","免费重选 +1，获得 2 金币",nullptr,Gold);
            }else option(c,b,ds,Coin,"领取报酬",r.claimedFirst()?"额外获得 3 金币":"额外获得 6 金币",nullptr,Gold);
        }else if(r.stage==Prize || r.stage==Trade || r.stage==Camp || (i==0 && r.stage!=Dock)) {
            perk(c,b,r,r.offers[i],button.enabled);
        } else {
            int icon=r.stage==Salvage?(i==1?Coin:Fix):r.stage==Storm?(i==1?Shot:Ward):
                (i==0?10:i==1?Fix:Coin);
            option(c,b,ds,icon,shopDescription(r,i),tradeoff(r,i),nullptr,Gold);
        }
        break;
    default:break;
    }
    if(lit)c.star(b.x+6,b.y+6,Gold,3);
}

void View::buttons() const {
    const auto list=a.buttons();
    const auto& m=a.game.meta;
    const auto& homeRun=a.game.run;
    if(a.page==Page::Debrief) {
        if(a.duel()) {
            lower.center(lower.w/2,ds?14:29,Text("用时 ")<<r.turns<<" 回合    成功应对 "<<a.responses<<"/"<<a.warnings
                <<"    破蟹 "<<r.slain,Mint);
            const char* advice=!a.warnings?"未遇到特殊攻击，试试换一盘":
                a.responses<a.warnings?r.tactic(r.enemy):
                !r.hp?"已化解特殊攻击，留意下一击和剩余船体":"每次特殊攻击都应对成功";
            lower.center(lower.w/2,ds?38:59,advice,Gold);
            lower.center(lower.w/2,ds?60:87,a.testingArt()?Text(r.spell().name)<<"    可换技能重试同一盘":Text("演练结束，正式航程和灯火不变"),Fog);
        }else {
            const auto& f=a.strike.result;
            const bool ok=a.achieved();
            Text recap;
            if(!f.foe && f.hull)recap<<"战后另得  金币 +"<<a.strike.bonusGold<<"  修复 +"<<a.strike.bonusHp;
            else recap<<"船体 "<<a.strike.hp<<" → "<<r.hp<<"    敌方 "<<a.strike.life<<" → "<<r.life<<"    金币 "<<a.strike.gold<<" → "<<r.gold;
            lower.center(lower.w/2,ds?11:25,Text(exerciseName[a.exercise])<<(ok?"   已完成   ":"   再试试   ")<<a.strike.path.len<<" 格",ok?Mint:Gold);
            lower.center(lower.w/2,ds?34:56,recap,Paper);
            const char* advice=a.exercise==LastChance?(ok?"洗牌不扣回合，正式航程也能用":"先洗牌，再找能破蟹续盾的路线"):
                !f.combo?"先连炮弹破蟹，再续同色 3 枚以上":
                !f.hull?"先保船，留意来袭和护盾的差额":
                !ok?"从左下连五炮，破蟹后再续四格":"每个续段同色三枚起，蟹不算在内";
            lower.center(lower.w/2,ds?56:86,advice,Fog);
        }
    }
    for(int j=0;j<list.count;++j) {
        const Button& b=list.items[j];
        const int i=b.option;
        const Op op=b.op;
        const Rect box=b.rect;
        const bool down=a.held==j;
        const bool selected=(op==Op::ArtCard && a.artSlot==i) || (op==Op::PickTask && a.mission==i+1) || (op==Op::InspectRelic && a.folioSlot==i) || (op==Op::ToggleTrial && (a.orders&trialBit(i))) || (op==Op::Blueprint && a.blueprint==i) || (op==Op::Topic && i==a.topic) || (op==Op::SeaRecord && a.sheet==i) || (op==Op::Plan && a.focus==i) || (op==Op::Choose && i==a.who) || (op==Op::Target && i==a.target) ||
            ((op==Op::SelectContract || op==Op::ChooseStock) && a.focus==i) || (op==Op::Side && a.page==Page::RouteDetails && a.focus==i);
        const bool lit=down || selected || (a.page!=Page::Replay && j==a.focus && a.keyboard && !a.fighting());
        const bool primary=op==Op::SignTask || op==Op::TakeRelic || ((op==Op::SetArt || op==Op::TrainArt || op==Op::Learn || op==Op::BindRelic || op==Op::Refit) && b.enabled) || op==Op::KeepDeck || (op==Op::ReplaceStock && b.enabled) || (op==Op::SignContract && b.enabled) || (op==Op::SelectTide && b.enabled) || op==Op::UsePlan || op==Op::EnterLane || op==Op::Start || op==Op::Depart || op==Op::Again ||
            (op==Op::Fire && !a.peril && b.enabled) || op==Op::Resume || (op==Op::Home && a.page==Page::Sailing) ||
            (op==Op::VisitRest && b.enabled) || (op==Op::DepartCamp && r.rest);
        plaque(lower,box,lit,down,b.enabled,primary);
        const bool lethal=op==Op::Fire && a.peril;
        if(lethal) {
            lower.box(box,down?rgb(0x602235):rgb(0x862945),Coral,5);
            lower.fill(box.x+6,box.y+3,box.w-12,1,Coral);
        }
        if(op==Op::PickTask) {
            const int id=i+1,hero=a.taskHero();
            const auto& job=missions[id];
            const int marks=m.sealsFor(hero,id);
            const bool signedHere=a.tasksFrom==Page::Sailing && r.task()==id;
            const int x=box.x+(ds?43:56),y=box.cy();
            const int icon=id==SwiftTask?Shot:id==ShellTask?Crab:Coin;
            lower.icon(icon,box.x+(ds?22:28),y,ds?28:35);
            Text name(job.title);
            if(signedHere)name<<(r.flag(id)?"   升旗":"   已接")<<"   "<<r.tasks.progress(r.sector())<<"/"<<job.required;
            else name<<"   取胜 "<<job.required<<" 场";
            lower.text(x,y-(ds?18:23),name,signedHere?Mint:selected?Gold:Paper);
            const int pins=box.x+box.w-50;
            for(int sea=0;sea<3;++sea) {
                const bool lit=marks&(1<<sea);
                lower.diamond(pins+sea*17,y-(ds?12:17),6,lit?Gold:Edge);
                if(!lit)lower.diamond(pins+sea*17,y-(ds?12:17),3,Deep);
                else lower.star(pins+sea*17,y-(ds?12:17),Paper,2);
            }
            lower.right(pins-15,y-(ds?18:23),marks==7?job.honor[hero]:marks?"战旗可用":"待集印",marks==7?Gold:marks?Mint:Fog);
            lower.text(x,y+(ds?4:8),job.goal,selected?Paper:Fog);
            continue;
        }
        if(op==Op::Refits && a.page==Page::Port) {
            option(lower,box,ds,8,"补给改装","试炼通关获得图纸，原装可随时换回",nullptr,Mint);
            continue;
        }
        if(op==Op::ToggleTrial || op==Op::Blueprint) {
            const auto& entry=challenges[i];
            const bool toggle=op==Op::ToggleTrial;
            const int x=box.x+(ds?40:48),y=box.cy();
            const unsigned bit=trialBit(i);
            const int icons[]={Crab,Ward,Fix};
            lower.icon(icons[i],box.x+(ds?21:25),y,ds?27:34);
            Text title(toggle?entry.title:entry.refit),state;
            if(toggle) {
                title<<(selected?"  已开启":"  关闭")<<"   图纸 "<<entry.refit;
                state<<(m.seals[i]&a.chosenBadge()?"已通关":"待挑战");
            }else{
                title<<"   替换 "<<provisions[i+1];
                state<<(m.refits&bit?"已改装":m.plans&bit?"原装":m.seals[i]?"有图纸":"待解锁");
            }
            lower.text(x,y-18,title,selected?Gold:Paper);
            lower.right(box.x+box.w-9,y-18,state,toggle?(m.seals[i]&a.chosenBadge()?Mint:Fog):(m.plans&bit?Mint:Fog));
            lower.text(x,y+3,toggle?entry.risk:entry.effect,Sky);
            continue;
        }
        if(op==Op::InspectRelic) {
            const int id=a.pageRelic(i),cy=box.cy();
            const bool bound=m.bound(id);
            const bool ready=m.canBind(id);
            const int x=box.x+(ds?52:62);
            const int right=box.x+box.w-13;
            itemArt(lower,id,box.x+(ds?26:31),cy,ds?38:48);
            lower.text(x,cy-18,perks[id].name,selected?Gold:Paper);
            Text status;
            if(bound)status<<(a.folioFrom==Page::Port?"已解锁":"可预领");
            else if(m.mastery[a.folioCaptain()]<perks[id].tier)status<<"未开放";
            else if(ready)status<<"可解锁";
            else status<<m.relicMarks(id)<<"/3 印";
            lower.right(right,cy-18,status,bound?Mint:ready?Gold:Fog);
            lower.text(x,cy+3,currentPerk(id).line1,Sky);
            for(int j=0;j<3;++j) {
                const int px=right-42+18*j;
                const bool on=m.relicWins[j]&relicBit(id);
                lower.diamond(px,cy+9,6,on?Gold:Edge);
                if(on)lower.star(px,cy+9,Paper,3);
                else lower.diamond(px,cy+9,4,Deep);
            }
            continue;
        }
        if(op==Op::ArtCard) {
            const auto& spell=ability(a.sheet,i);
            const int x=box.x+(ds?43:54),y=box.cy();
            const bool equipped=m.forms[a.sheet]==i,known=m.knowsArt(a.sheet,i);
            const int icons[]={Shot,Shot,Crab,Ward,Ward,Ward,Shot,Coin,Coin};
            const int id=artId(a.sheet,i),cx=box.x+(ds?23:28);
            if(id==Relief) {
                lower.icon(Ward,cx-4,y-4,ds?23:28);
                lower.icon(Ward,cx+4,y+5,ds?23:28);
            }else {
                lower.icon(icons[id],cx,y,ds?29:36);
                if(id==ShockArmor)lower.icon(Shot,cx+7,y+6,ds?15:19);
            }
            lower.text(x,y-18,Text(spell.name)<<(i?"   进阶":"   初始"),selected?Gold:Paper);
            Text status;
            if(equipped)status<<"已装备";
            else if(known)status<<"免费换装";
            else status<<ArtPrice<<" 灯火";
            lower.right(box.x+box.w-11,y-18,status,equipped?Mint:known?Sky:Fog);
            lower.text(x,y+4,spell.focus,selected?Sky:Paper);
            continue;
        }
        if(op==Op::Topic) {
            const int id=classId(a.sheet,i);
            const Subject& s=syllabus[id];
            const int x=box.x+(ds?40:48),y=box.cy();
            const bool active=m.selected[a.sheet]==i+1;
            const int icons[]={Shot,Crab,Coin,Ward,Shot,Fix,Shot,Ward,Coin};
            lower.icon(icons[id],box.x+(ds?21:25),y,ds?27:34);
            lower.text(x,y-18,Text(s.title)<<"  "<<s.task,selected?Gold:Paper);
            lower.text(x,y+3,s.effect,Sky);
            Text mark;
            if(m.knows(id))mark<<(active?"已装备":"已学会");
            else mark<<m.marks[id]<<"/"<<s.marks<<" 印";
            lower.right(box.x+box.w-10,y-18,mark,active?Mint:m.eligible(id)?Gold:Fog);
            if(!m.knows(id))lower.right(box.x+box.w-10,y+3,Text()<<s.fee<<" 灯火",m.light>=s.fee?Mint:Fog);
            continue;
        }
        if(op==Op::SetColor) {
            lower.icon(i,box.cx(),box.cy()-12,ds?34:44);
            lower.center(box.cx(),box.cy()+14,Text(names[i])<<"  4 连",Accent[i]);
            continue;
        }
        if(op==Op::ChooseStock) {
            const int item=r.offers[i];
            if(item>=0)itemArt(lower,item,box.x+29,box.cy(),ds?32:40);
            lower.text(box.x+58,box.cy()-16,item<0?"空栏或服务":perks[item].name,b.enabled?Gold:Fog);
            lower.text(box.x+58,box.cy()+3,b.enabled?Text("可换  ")<<r.seekTheme(i):Text("保留原栏"),b.enabled?Mint:Fog);
            continue;
        }
        if(op==Op::Cast) {
            const bool armed=a.path.cast;
            const int x=box.cx(),y=box.cy()+(down?1:0);
            const Ink ink=armed?Gold:Sky;
            lower.box(box,armed?rgb(0x483421):rgb(0x123951),ink,4);
            Text label;
            if(ds)label<<"L ";
            label<<(armed?"已预备":"技能");
            lower.center(x,y-13,label,ink);
            const int step=box.w>=65?6:4;
            for(int k=0;k<ManaCap;++k)
                lower.fill(x-(9*step+4)/2+k*step+k/3*2,y+3,step-1,5,k<r.mana?Sky:rgb(0x496478));
            continue;
        }
        if(op==Op::Medals) {
            const char* fields[]={"灯火","出港","通关","最长连线",ds?"X 勋章":"勋章 >"};
            const int scores[]={m.light,m.voyages,m.wins,m.best,m.badgeCount()};
            const Ink colors[]={Gold,Paper,Mint,Sky,Gold};
            for(int k=0;k<5;++k) {
                const int x=box.x+box.w*(k*2+1)/10;
                if(k)lower.fill(box.x+box.w*k/5,box.y+8,1,box.h-16,Edge);
                lower.center(x,box.cy()-(ds?15:23),fields[k],k==4?Gold:Fog);
                Text value;
                value<<scores[k];
                if(k==4)value<<"/9";
                const int size=ds || textWidth(value)*2>box.w/5-4?1:2;
                lower.center(x,box.cy()+(ds?3:11-size*6),value,colors[k],size);
            }
            continue;
        }
        if(op==Op::SeaRecord) {
            const bool locked=i>m.lastTide();
            const int x=lower.w/8,y=box.cy();
            if(selected)arrow(lower,box.x+10,y,Gold);
            lower.center(x+4,y-(ds?15:20),tides[i],selected?Gold:Paper);
            lower.center(x+4,y+(ds?3:6),locked?"未解锁":i==Calm?"初航":i==High?"+4 灯":"+12 灯",locked?Fog:Mint);
            if(a.showCareer) {
                const auto career=m.career();
                for(int who=0;who<3;++who) {
                    const int pos=lower.w*(who*2+3)/8;
                    const auto& entry=career.cells[i][who];
                    if(!entry.decided())lower.center(pos,y-6,entry.retired?"仅放弃":"无记录",Fog);
                    else {
                        lower.center(pos,y-(ds?15:20),Text()<<entry.rate()<<"%",CaptainInk[who]);
                        lower.center(pos,y+(ds?3:6),Text()<<entry.decided()<<" 局",Fog);
                    }
                }
            }else for(int who=0;who<3;++who)
                ribbon(lower,lower.w*(who*2+3)/8,y,ds?12:20,CaptainInk[who],m.marked(who,i),locked);
            continue;
        }
        if(op==Op::Plan) {
            const auto& m=a.options.move[i];
            int y=box.cy()-7;
            if(selected)arrow(lower,box.x+9,y+6,Gold);
            const bool extra=box.h>=46;
            lower.center(lower.w/8+3,y-(extra?8:0),m.name(),selected?Gold:Paper);
            if(extra)lower.center(lower.w/8+3,y+9,Text()<<m.path.len<<" 格",Fog);
            if(m.damage<0)lower.center(lower.w*3/8,y,Text("回 ")<<-m.damage,Coral);
            else lower.center(lower.w*3/8,y,Text()<<m.damage,m.damage==r.life?Gold:Paper);
            Text hull;
            if(m.rescue)hull<<"救起 ";
            lower.center(lower.w*5/8,y,hull<<m.hull,m.rescue || m.hull<=8?Coral:m.hull>=r.hp?Mint:Paper);
            if(m.mana>=0)lower.center(lower.w*7/8-2,y,Text(m.path.cast?"施放 ":"")<<m.mana,Sky);
            else lower.center(lower.w*7/8-2,y,Text(m.coins>0?"+":"")<<m.coins,m.coins>0?Gold:m.coins<0?Coral:Fog);
            continue;
        }
        if(op==Op::SelectContract || op==Op::ExportFile || op==Op::ImportFile || op==Op::UndoImport ||
            op==Op::Choose || op==Op::Target || op==Op::Level || op==Op::Side || op==Op::Pack || op==Op::RestChoice || op==Op::Tune ||
            (op==Op::Buy && i!=3) || (op==Op::Pick && r.stage!=Trade)) {
            card(b,lit);continue;
        }
        Text label;
        int icon=-1,scale=1;
        Ink ink=primary?Deep:!b.enabled?Fog:Paper;
        switch(op) {
        case Op::Start:
            label<<(a.active()?"继续航程":"扬帆出港");
            scale=2;
            break;
        case Op::Sound:
            label<<(i==Music?"音乐":"音效")<<(a.game.audio&i?"  开":"  关");
            ink=a.game.audio&i?Mint:Fog;
            break;
        case Op::Tasks:
            if(a.page==Page::Port)label<<(ds?"L 委托":"委托");
            else if(r.task())label<<(ds?"L ":"")<<missions[r.task()].title<<" "<<r.tasks.progress(r.sector())<<"/"<<missions[r.task()].required;
            else label<<(ds?"L 接委托":"接委托");
            ink=r.task() && r.tasks.ready(r.sector())?Mint:Gold;break;
        case Op::SignTask:label<<(ds?"A 免费接取":"免费接取");break;
        case Op::OfferFlag:
            if(!a.unlockFlag())label<<"战旗未解锁";
            else label<<(ds?"Y 升旗 ":"升旗 ")<<BannerPrice<<" 灯火";
            ink=b.enabled?Gold:Fog;break;
        case Op::RaiseFlag:label<<"升旗  "<<BannerPrice<<" 灯火";ink=Gold;break;
        case Op::Inspect:label<<(ds?(box.w<80?"Y 航道":"Y 航道详情"):"航道详情");break;
        case Op::EnterLane:label<<(ds?"A 进入":"进入")<<locations[r.route[r.day][a.focus]];break;
        case Op::Training:label<<"甲板演练";icon=4;break;
        case Op::Opponents:label<<(a.page==Page::Debrief?"换对手":ds?"X 对手":a.training && !a.duel()?"对手":"选择对手");break;
        case Op::SwitchExercise:
            if(a.page==Page::Select)label<<"换课";
            else label<<(ds?"Y  ":"")<<exerciseName[(a.exercise+1)%Exercises];
            ink=Sky;break;
        case Op::MoreTargets:label<<(a.target>=LessonPage?"上一页":"下一页");ink=Sky;break;
        case Op::PracticeTide:label<<(ds?"X ":"")<<tides[a.duel()?a.practiceHigh:Calm];break;
        case Op::TryGuardian:label<<(ds?"Y 试首领":"试打首领");ink=Sky;break;
        case Op::SelectTide:label<<(!b.enabled?(a.active()?"航行中":"未解锁"):ds?"A 选船长":"选船长");break;
        case Op::NewBoard:label<<"换一盘";break;
        case Op::Trials:label<<"试炼 "<<bitCount(a.orders);ink=a.orders?Coral:Gold;break;
        case Op::ClearTrials:label<<"全部关闭";break;
        case Op::Refits:label<<"补给改装";ink=Mint;break;
        case Op::Refit:{
            const unsigned bit=trialBit(a.blueprint);
            if(m.refits&bit)label<<"换回原装";
            else if(m.plans&bit)label<<"换上改装";
            else if(!m.seals[a.blueprint])label<<"缺图纸";
            else if(!m.station || a.blueprint>m.station)label<<"补给未开放";
            else label<<RefitPrice<<" 灯火改装";
            break;
        }
        case Op::Folio:label<<(ds?"Y 传承":"遗物传承");ink=Gold;break;
        case Op::BindRelic:
            if(m.bound(a.inspectedRelic()))label<<"已解锁";
            else if(m.relicMarks(a.inspectedRelic())<2)label<<"待集印";
            else if(!m.station)label<<"缺补给站";
            else label<<BindPrice<<" 灯解锁";
            break;
        case Op::TakeRelic:label<<"预领启航";break;
        case Op::Academy:label<<(a.page==Page::Select || a.page==Page::Port?"研习":"战术研习");ink=Mint;break;
        case Op::Arts:label<<(ds?"X 进阶":"进阶");ink=Gold;break;
        case Op::SetArt:
            if(m.forms[a.sheet]==a.artSlot)label<<"已装备";
            else if(m.knowsArt(a.sheet,a.artSlot))label<<"装备";
            else if(m.mastery[a.sheet]<2)label<<"待升阶";
            else label<<ArtPrice<<" 灯";
            break;
        case Op::TrainArt:label<<"解锁并装备";break;
        case Op::TryArt:label<<(ds?"X 试用":"试用");ink=Mint;break;
        case Op::ChangeArt:label<<(i<0?"上个技能":"下个技能");break;
        case Op::Learn:{
            const int id=a.topicId();
            if(m.knows(id))label<<(m.selected[a.sheet]==a.topic+1?"卸下":"装备");
            else if(m.marks[id]<syllabus[id].marks)label<<"待集印";
            else label<<"学 "<<syllabus[id].fee<<" 灯";
            break;
        }
        case Op::Port:label<<"港口建设";icon=5;break;
        case Op::Review:label<<(a.page==Page::Sailing && r.stage==End?(ds?"X 末笔":"末笔详情"):(ds?"X 战报":"回合战报"));break;
        case Op::Replay:label<<(ds?"Y 慢放":"慢放");ink=Sky;break;
        case Op::PreviousBeat:label<<"上一步";break;
        case Op::NextBeat:label<<"下一步";break;
        case Op::Play:
            if(ds)label<<"A ";
            label<<(a.replay.running?"暂停":a.replay.elapsed>=Playback::End-1?"重播":"继续");
            ink=Gold;break;
        case Op::Guide:label<<"航行指南";if(a.page==Page::Home)icon=7;break;
        case Op::Difficulty:
            if(ds && m.highTide())label<<"X ";
            label<<(m.highTide()?tides[a.hard]:"平潮锁");break;
        case Op::Depart:
            if(ds && (a.training || !m.station))label<<"A ";
            label<<(a.duel()?"对练":a.training?"演练":m.station?"选补给":m.wins?"准备":"启航");break;
        case Op::Book:label<<(ds?"Y 图鉴":a.page==Page::Select?"图鉴":"专属图鉴");break;
        case Op::VisitRest:label<<(r.rest?"已休整":ds && a.page==Page::Sailing?"Y 休整":"免费休整");break;
        case Op::DepartCamp:label<<"离港";break;
        case Op::SailNow:label<<"确认离港";break;
        case Op::Light:
            label<<(r.lightRoll?"已刷新":b.enabled?"刷新 1 灯火":"灯火刷新");
            if(b.enabled)ink=Gold;
            break;
        case Op::PayLight:label<<"花 1 灯火";ink=Gold;break;
        case Op::Career:label<<(ds?"L  ":"")<<(a.showCareer?"勋章":"战绩");ink=Gold;break;
        case Op::LogOrders:label<<(ds?"L  ":"")<<(a.logOrders?"查看分海域战损":"查看委托与支出");ink=Gold;break;
        case Op::Logbook:label<<(ds && a.page==Page::Sailing?"Y 航程":"航程战报");ink=Gold;break;
        case Op::LogDetails:label<<(ds?"Y  ":"")<<(a.logDetails?"查看分海域战损":"查看连线与防守");ink=Sky;break;
        case Op::ExportCsv:label<<(ds?"X 导出":"导出表格");ink=b.enabled?Gold:Fog;break;
        case Op::Archive:label<<"存档管理";ink=Mint;break;
        case Op::Replace:label<<(a.fromBackup?"确认恢复":"确认替换");ink=Coral;break;
        case Op::WriteFile:label<<"确认导出";ink=Gold;break;
        case Op::Contracts:label<<(ds?"Y 深海签约":"深海签约");ink=Gold;break;
        case Op::PayGold:label<<"支付 "<<a.payment.fee<<" 金";ink=Gold;break;
        case Op::SignContract:label<<(b.enabled?(ds?"A 签约 ":"签约 "):"需 ")<<Run::contractFee(a.focus)<<" 金";break;
        case Op::Back:label<<(a.page==Page::PayConfirm?"保留金币":a.page==Page::Contracts?"返回补给":a.page==Page::ConfirmImport || a.page==Page::ConfirmExport?"取消":"返回");break;
        case Op::Prev:label<<(a.page==Page::Academy || a.page==Page::Arts?"上一位":"上一页");break;
        case Op::Next:label<<(a.page==Page::Academy || a.page==Page::Arts?"下一位":"下一页");break;
        case Op::Loadout:label<<(ds?"X 试装":"切换试装");ink=Mint;break;
        case Op::Menu:label<<"菜单";break;
        case Op::Resume:label<<(a.training?"继续演练":"继续航行");break;
        case Op::Ship:label<<(a.page==Page::Opponents?(ds?"Y 配置":"演练配置"):ds && a.page==Page::Sailing?(r.stage==Camp || box.w<80?"X 日志":"X 船队日志"):"船队日志");break;
        case Op::Home:label<<(a.testingArt()?"结束试用":a.page==Page::Paused&&!a.training?"保存并回港":"返回港口");break;
        case Op::Retire:label<<"放弃航程";ink=Coral;break;
        case Op::Confirm:label<<"确认放弃";ink=Coral;break;
        case Op::Again:label<<(a.duel()?"原盘重试":"再试一次");break;
        case Op::Reselect:label<<(a.training?"换船长":"再启航");break;
        case Op::Pick:label<<"离开";break;
        case Op::Buy:label<<"修复 +"<<r.repairAmount();break;
        case Op::Roll:
            if(r.marketRoll || r.lightRoll)label<<"已重选";
            else if(r.stage==Camp && r.spent)label<<"已购物";
            else if(r.stage==Camp && !r.draftFee())label<<"免费换";
            else if(!r.draftFee() && box.w<70)label<<"免费换";
            else if(!r.draftFee())label<<"免费重选 "<<r.redrafts;
            else {
                label<<"重选 4金";
                if(b.enabled && r.warnsPayment(r.draftFee()))ink=Gold;
            }
            break;
        case Op::Compare:
            label<<"比招";
            if(a.options.hasCommission()){
                ink=Mint;
                lower.star(box.x+7,box.y+7,Mint,3);
            }
            break;
        case Op::Follow:label<<"跟连";ink=Sky;break;
        case Op::TraceNext:label<<(a.completeTrace()?"已连完":"跟一步");break;
        case Op::TraceBack:label<<"退一格";break;
        case Op::ClosePlans:label<<(ds?"B  返回":"返回");break;
        case Op::UsePlan:label<<(ds?"A  看路线":"看路线");break;
        case Op::Hint:label<<(a.studying(LastChance) && r.shuffle?"看险情":a.training && !a.duel()?"示例":"提示");break;
        case Op::FindStock:label<<"寻宝";ink=Gold;break;
        case Op::ReplaceStock:label<<"确认换货";break;
        case Op::CompareDeck:label<<(ds?"Y ":"")<<(a.sheet?"看新盘":"看原盘");break;
        case Op::KeepDeck:label<<(ds?"A ":"")<<(a.sheet?"留原盘":"用新盘");break;
        case Op::Mix:label<<"洗牌 "<<r.shuffle;break;
        case Op::Fire:
            label<<(a.peril?"仍出手":"出手");
            if(a.peril)ink=Paper;
            break;
        case Op::Cancel:label<<(a.tracing()?"退出":"清除");break;
        default:break;
        }
        int x=box.cx(),y=box.cy()-6*scale-1+(down?2:0);
        if(icon>=0) {
            int size=ds?23:30;
            lower.icon(icon,x-textWidth(label)/2-6,box.cy()-1,size);
            x+=size/2+4;
        }
        if(op==Op::Start) {
            if(a.active()) {
                y-=7;
                lower.center(x,y+28,Text(captains[homeRun.captain].name)<<"   "
                    <<homeRun.day+1<<"/"<<homeRun.stops()<<"  "<<(homeRun.stage==Camp?ports[homeRun.sector()]:homeRun.water())<<"   船体 "<<homeRun.hp,Deep);
            }
            arrow(lower,x+72,box.cy()-1,Deep);
            arrow(lower,x+78,box.cy()-1,Deep);
        }
        if(ds && a.fighting() && !a.comparing) {
            y-=box.h<=34?7:9;
            const char* key=op==Op::Hint?"X":op==Op::Fire?"A":
                op==Op::Follow?(a.suggested?"下":"X 再下"):op==Op::TraceBack?"B":
                op==Op::Cancel?(a.tracing()?"X":"B"):
                (op==Op::Mix || op==Op::Compare || op==Op::TraceNext)?"Y":"START";
            lower.center(x,y+(box.h<=34?14:20),key,primary?Deep:lethal?Gold:Sky);
        }
        if(op==Op::Buy && i==3) {
            y-=7;
            Text fee;
            if(b.enabled && r.warnsPayment(r.repairCost()) && box.w>=70)fee<<r.repairCost()<<"金 余"<<r.gold-r.repairCost();
            else fee<<r.repairCost()<<" 金币";
            lower.center(x,y+14,fee,b.enabled?Gold:Fog);
        }
        lower.center(x,y,label,ink,scale);
        if(lit && a.keyboard && !a.fighting() && box.w>=92)arrow(lower,box.x+12,box.cy()-1,ink);
    }
}
} // namespace mh
