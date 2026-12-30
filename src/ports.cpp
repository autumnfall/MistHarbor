#include "view.hpp"
namespace mh {

void itemArt(Canvas c,int item,int x,int y,int size) {
    if(isPersonal(item))c.image(treasures[item-CommonCount],x-size/2,y-size/2,size,size);
    else c.icon(perks[item].color,x,y,size);
}

// The shopkeeper stays in frame even on tall phones. The upper LCD sees the
// entire panoramic stall, while a small phone can crop the sky and the pier.
void View::outlook(int y,int h,int image) const {
    Canvas scene{top.px+y*top.stride,top.w,h,top.stride};
    const int width=hi(top.w,h*8/3),height=hi(h,top.w/3);
    const int left=(top.w-width)*(image==0?8:image==1?2:4)/10;
    const int base=(h-height)/2;
    scene.image(harbors[image],left,base,width,height);
    const int glints[3][4]={{76,61,67,68},{10,59,71,11},{41,59,82,28}};
    for(int j=0;j<2;++j) {
        int k=(a.now/125+9*j)%21;
        if(k<7)scene.star(left+glints[image][2*j]*width/100,base+glints[image][2*j+1]*height/100,
                       j?Paper:Gold,1+lo(k,6-k));
    }
}
// Show the threshold before the player taps a price. It is informational.
// an unlocked item, a repair or a reroll can still be worth the risk.
void View::insuranceNotice() const {
    if(!r.manaRules() || !r.has(Insurance))return;
    const int spare=r.gold-InsuranceGold;
    const int x=top.w-96;
    top.plate({x-89,32,178,42},Deep,5);
    if(spare>=0) {
        top.center(x,38,Text("海险  连金盾 +")<<InsuranceWard<<(r.insured?"  复活已用":"  可复活"),Mint);
        top.center(x,56,Text("留 ")<<InsuranceGold<<" 金  可花 "<<spare<<" 金",Gold);
    }else {
        top.center(x,38,Text("海险  还差 ")<<-spare<<" 金",Coral);
        top.center(x,56,r.insured?"连金盾未生效  复活已用":"连金盾和复活未生效",Paper);
    }
}

void View::camp() const {
    const int h=top.h,mid=top.w/2;
    const bool roomy=h>=270;
    const bool shopping=a.page==Page::Sailing;
    const bool skip=a.page==Page::LeaveConfirm;
    strip(Text(ports[r.sector()])<<(shopping?"  商店":"  休息区"),false);
    const int base=h-(roomy?113:87);
    outlook(26,base-26,shopping?r.sector():2);
    top.edge(base);
    const int pitch=roomy?25:19,y=base+(roomy?11:8);
    Text status("船体 ");
    status<<r.hp<<"/"<<r.maxhp<<"    免费重选 "<<r.redrafts<<"    本港消费 "<<r.spent;
    top.center(mid,y,status,Paper);
    if(shopping) {
        insuranceNotice();
        Text rest;
        if(!r.rest)rest<<(r.manaRules()?"入港已得 10 金    免费休整 1 次":"免费休整 1 次，可先买后休");
        else if(r.rest==Provisions)rest<<"已休整  金币 +6   免费重选 +1";
        else if(r.rest==Improve && r.tuned==Coin && r.manaRules())
            rest<<"首段金币回蓝 +"<<r.coinBoost()-1<<" → +"<<r.coinBoost()<<"    每枚仍回 1";
        else if(r.rest==Improve) {
            const int bonus=r.segmentBonus(r.tuned);
            rest<<names[r.tuned]<<"每段 +"<<bonus-BoostPerRank<<" → +"<<bonus
                <<"    每枚仍为 "<<r.stats().perTile(r.tuned);
        }
        else rest<<"已休整  船体修复完成";
        top.center(mid,y+pitch,rest,!r.rest?Gold:Mint);
        const int next=r.lineup[r.day+1][0];
        Text tip;
        if(r.has(Ledger))tip<<"黄金舰队  连金 +"<<r.fleetBonus()<<" 伤 +"<<r.fleetBonus()<<" 盾，购物后重算";
        else if(!r.spent && !r.marketRoll && r.alternative())tip<<"购物前可重选一次，将替换全部商品";
        else tip<<"下关首路   "<<regions[r.sector()+1]<<"  /  "<<foes[next].name;
        top.center(mid,y+2*pitch,tip,Sky);
        top.center(mid,y+3*pitch,r.tactic(next),Fog);
    } else {
        pageTitle(top,y+pitch,a.page==Page::Tuning?"挑选强化":"免费休整",Gold);
        top.center(mid,y+3*pitch,a.page==Page::Tuning?(r.manaRules()?"首段回蓝与船员、遗物合计每笔最多 +2":"三连示例只计单枚基础和每段强化"):
            "每港可选一次，休整后仍能继续购物",Mint);
    }
    if(skip) {
        int x=lower.w/2,by=lower.h/2;
        lower.center(x,by-65,"本港还有 1 次免费休整",Gold);
        lower.center(x,by-38,"离港后将错过本次补给",Paper);
    }
}

void View::orders() const {
    const auto& m=g.meta;
    const int h=top.h,x=top.w/2,y=h-140;
    const bool port=a.tasksFrom==Page::Port;
    const bool confirm=a.page==Page::FlagConfirm;
    const int hero=a.taskHero(),id=a.mission;
    const auto& job=missions[id];
    const int marks=m.sealsFor(hero,id);
    const Ink ink=marks==7?Gold:Paper;
    const bool signedHere=!port && r.task()==id;
    outlook(0,y,2);
    const bool compact=y<82 && (a.message() || a.saveError);
    top.plate({x-122,y-(compact?30:51),244,compact?24:45},Deep,5);
    if(!compact) {
        top.image(faces[hero],x-118,y-49,40,40);
        top.text(x-71,y-44,Text(confirm?"确认升旗":"灯塔委托")<<"    "<<captains[hero].name
            <<(port?"  图鉴":""),Gold);
    }
    Text bar;
    if(port)bar<<"称号 "<<(marks==7?"已获":"未获")<<"    船长 "<<hero+1<<"/3";
    else bar<<"第 "<<r.sector()+1<<" 海    灯火 "<<m.light;
    top.text(x-(compact?82:71),y-24,bar,Paper);
    top.edge(y);
    Text title(job.title);
    if(marks==7)title<<"    "<<job.honor[hero]<<"   已获称号";
    else title<<"   三海集印 "<<bitCount(marks)<<"/3   "<<job.honor[hero];
    top.center(x,y+8,title,ink);
    for(int sea=0;sea<Sectors;++sea) {
        const bool win=marks&(1<<sea);
        const int cx=x+(sea-1)*103;
        top.box({cx-47,y+27,94,22},win?Panel:Deep,win?Brass:!port && sea==r.sector()?Sky:Edge,4);
        top.diamond(cx-34,y+38,5,win?Gold:Edge);
        if(win)top.star(cx-34,y+38,Paper,3);
        top.center(cx+7,y+32,regions[sea],win?Gold:Paper);
    }
    Text note;
    if(port && !m.beacon)note<<"先建 1 级灯塔，新航程开放委托";
    else if(port)note<<"每海首站可接一项，集一印后解锁战旗";
    else if(confirm)note<<"本海启用，包含首领战";
    else if(signedHere) {
        if(r.tasks.ready(r.sector()))note<<"目标已达成，击败首领可交付";
        else if(r.atGate())note<<"未达目标，首领战不再计进度";
        else note<<"已完成 "<<r.tasks.progress(r.sector())<<"/"<<job.required<<" 场    每战只计一次";
    }else if(r.task())note<<"本海已接「"<<missions[r.task()].title<<"」，下个海域再选";
    else if(marks&(1<<r.sector()))note<<"本海已有印，完成后再胜首领得 "<<TaskPay<<" 灯火";
    else note<<"首领战前完成，击败首领得一印和 "<<TaskPay<<" 灯火";
    top.center(x,y+57,note,Gold);
    top.center(x,y+79,Text(job.flag)<<"    "<<job.benefit,marks?Mint:Fog);
    top.center(x,y+98,job.cost,marks?Coral:Fog);
    Text tip;
    if(confirm) {
        int unlocked=0;
        for(int item=CommonCount;item<DeepStart;++item)unlocked+=m.canBind(item);
        const int left=m.light-BannerPrice;
        if(unlocked && left<BindPrice)tip<<"升旗后，解锁传承还差 "<<BindPrice-left<<" 灯火";
        else if(unlocked)tip<<unlocked<<" 件传承可解锁，每件 "<<BindPrice<<" 灯火";
        else tip<<"升旗后本海不能更换";
    }
    else if(port)tip<<(ds?"左右换船长    上下看战旗":"选择委托查看战旗，底部切换船长");
    else if(signedHere)tip<<(r.flag(id)?"本海战旗已升起，首领战也生效":"本海免费接取，未升旗");
    else if(r.task())tip<<"集齐三海印记解锁专属称号";
    else if(!marks)tip<<"首印解锁战旗，免费接取无额外效果";
    else tip<<"免费接取或付费升旗，任选一种";
    top.center(x,y+118,tip,confirm?Gold:Fog);
    if(confirm) {
        const int cy=lower.h/2;
        lower.center(lower.w/2,cy-(ds?92:132),Text("接取「")<<job.title<<"」并升旗",Gold);
        pageTitle(lower,cy-(ds?64:88),job.flag,Paper);
        lower.center(lower.w/2,cy-(ds?24:35),Text("港口灯火  ")<<m.light<<" → "<<m.light-BannerPrice,Mint);
        lower.center(lower.w/2,cy+(ds?3:6),"未交付或中途返港也会扣除灯火",Coral);
        lower.center(lower.w/2,cy+(ds?33:62),ds?"A 确认升旗    B 返回，不扣灯火":"返回仍可免费接取委托",Fog);
    }
}

void View::facilities() const {
    const int h=top.h,mid=top.w/2;
    if(a.page==Page::Folio) {
        const auto& m=g.meta;
        const int id=a.inspectedRelic(),who=a.folioCaptain();
        const auto item=currentPerk(id);
        const int y=h-144;
        const bool bound=m.bound(id),ready=m.canBind(id);
        outlook(0,y,2);
        const bool compact=y<80 && (a.message() || a.saveError);
        if(!compact) {
            top.plate({mid-125,y-51,250,45},Deep,5);
            top.image(faces[who],mid-121,y-49,40,40);
            top.text(mid-74,y-44,Text("遗物传承  /  ")<<captains[who].name<<"  "<<branchName(id)<<"   "<<a.sheet+1<<"/"<<a.pages(),Gold);
        }else top.plate({mid-108,y-29,216,23},Deep,4);
        top.text(mid-(compact?94:74),y-24,Text("灯火 ")<<m.light<<"    已解锁 "<<bitCount(m.heirlooms)<<"/"<<RelicCount,Paper);
        top.edge(y);
        top.center(mid,y+9,Text(item.name)<<"    "<<m.relicMarks(id)<<"/3 印",bound?Mint:Gold);
        top.center(mid,y+29,item.line1,Paper);
        top.center(mid,y+47,item.line2,Sky);
        constexpr int bosses[]={3,8,10};
        for(int sea=0;sea<Sectors;++sea) {
            const bool on=m.relicWins[sea]&relicBit(id);
            const int x=mid+(sea-1)*105;
            top.box({x-48,y+66,96,24},on?Panel:Deep,on?Brass:Edge,4);
            top.diamond(x-32,y+78,6,on?Gold:Edge);
            if(on)top.star(x-32,y+78,Paper,3);
            else top.diamond(x-32,y+78,4,Deep);
            top.center(x+7,y+72,foes[bosses[sea]].name,on?Gold:Fog);
        }
        Text info;
        if(bound)info<<(a.takingRelic()?"占用补给位，每场首领战开局 +3 蓝":"补给页可预领，每场首领战开局 +3 蓝");
        else if(m.mastery[who]<item.tier)info<<"船长室升至 "<<item.tier<<" 级，开放本件遗物";
        else if(m.relicMarks(id)<2)info<<"带它击败两位不同首领，可花 "<<BindPrice<<" 灯火解锁";
        else if(!m.station)info<<"两印已齐，建造补给站后可解锁";
        else if(!ready)info<<"还差 "<<BindPrice-m.light<<" 灯火，解锁后可反复预领";
        else info<<"花 "<<BindPrice<<" 灯火解锁，之后每局可选一件";
        top.center(mid,y+99,info,ready || bound?Mint:Paper);
        if(a.takingRelic())top.center(mid,y+119,"首胜选 3 金，或每场首领战带火药或盾板",Gold);
        else if(m.relicMarks(id)==3)top.center(mid,y+119,"三印齐全    集齐奖励已领取",Gold);
        else top.center(mid,y+119,Text("预领占用补给位    集齐三印另得 ")<<SetReward<<" 灯火",Fog);
        return;
    }
    if(a.page==Page::Trials || a.page==Page::Refits) {
        const auto& m=g.meta;
        const int y=h-134;
        outlook(0,y,1);
        top.edge(y);
        if(a.page==Page::Trials) {
            pageTitle(top,y+9,Text(tides[a.hard])<<"  "<<captains[a.who].name<<"  /  试炼 "<<bitCount(a.orders)<<"/3",Gold);
            top.center(mid,y+41,"可多选，只对本次出港生效",Paper);
            top.center(mid,y+62,Text("每项每位首领 +2 灯火    本次每位 +")<<2*bitCount(a.orders),Mint);
            top.center(mid,y+83,"带试炼通关，获得对应图纸和勋章",Sky);
            top.center(mid,y+105,Text("三项同开通关  ")<<(m.grand&a.chosenBadge()?"已达成":"待挑战")<<"    全船队 "<<bitCount(m.grand)<<"/9",Fog);
        }else {
            const int id=a.blueprint;
            const bool owned=m.plans&trialBit(id);
            const auto& c=challenges[id];
            pageTitle(top,y+9,Text("补给改装  /  ")<<c.refit,Gold);
            top.center(mid,y+41,Text("灯火 ")<<m.light<<"    已改装过 "<<bitCount(m.plans)<<"/3",Paper);
            top.center(mid,y+62,Text("原装  ")<<provisions[id+1]<<"    "<<(id==0?"出港 +5 金":id==1?"首强和首领 +3 蓝":"每海半血保护 15 点"),Sky);
            top.center(mid,y+83,Text(c.title)<<"通关  "<<bitCount(m.seals[id])<<"/9    图纸"<<(m.seals[id]?"已获得":"未获得"),Fog);
            Text line;
            if(owned)line<<"免费切换，下次出港生效";
            else if(!m.wins)line<<"首次通关后，可在出港时开启试炼";
            else if(!m.seals[id])line<<"开启"<<c.title<<"并通关任意海况，可获图纸";
            else if(!m.station || id>m.station)line<<"先将补给站升到 "<<(id==2?2:1)<<" 级";
            else if(m.light<RefitPrice)line<<"还差 "<<RefitPrice-m.light<<" 灯火";
            else line<<"首次改装花 "<<RefitPrice<<" 灯火，之后免费切换";
            top.center(mid,y+105,line,m.canRefit(id)?Mint:Gold);
        }
        return;
    }
    if(a.page==Page::Arts || a.page==Page::ArtConfirm) {
        const auto& m=g.meta;
        const int hero=a.sheet,slot=a.artSlot,y=h-134;
        const auto& spell=ability(hero,slot);
        const bool confirm=a.page==Page::ArtConfirm;
        const bool equipped=m.forms[hero]==slot,known=m.knowsArt(hero,slot);
        outlook(0,y,2);
        top.plate({mid-123,y-53,246,45},Deep,5);
        top.image(faces[hero],mid-119,y-51,41,41);
        top.text(mid-72,y-46,Text(captains[hero].name)<<"    主动进阶   "<<hero+1<<"/3",CaptainInk[hero]);
        top.text(mid-72,y-26,Text("已装备  ")<<ability(hero,m.forms[hero]).name,Mint);
        top.edge(y);
        top.center(mid,y+9,Text(spell.name)<<"    灯火 "<<m.light<<"    已学 "<<bitCount(m.trained)<<"/6",Gold);
        for(int i=0;i<3;++i) {
            const int py=y+32+i*20;
            top.plate({mid-135,py-3,46,18},Panel,4);
            top.center(mid-112,py,Text()<<(i+1)*ManaStep<<" 蓝",Sky);
            top.text(mid-79,py,spell.lines[i],Paper);
        }
        Text line;
        if(!known && m.mastery[hero]<2)line<<captains[hero].name<<"船长室 "<<m.mastery[hero]<<"/2，满级可学";
        else if(!known && m.light<ArtPrice)line<<"还差 "<<ArtPrice-m.light<<" 灯火，可先免费试用";
        else if(!known)line<<"花 "<<ArtPrice<<" 灯火永久学会，之后免费切换";
        else if(equipped)line<<"下次出港使用此技能，可与战术搭配";
        else line<<"免费切换，下次出港生效";
        top.center(mid,y+96,line,known?Mint:Gold);
        top.center(mid,y+115,a.active()?"本次航程保持原技能，试用不影响存档":"试用从 6 蓝开始，可用同一棋盘比较",Fog);
        if(confirm) {
            const int x=lower.w/2,cy=lower.h/2;
            lower.center(x,cy-(ds?93:138),Text("解锁「")<<spell.name<<"」",Gold);
            pageTitle(lower,cy-(ds?66:94),captains[hero].name,Paper);
            lower.center(x,cy-(ds?23:36),Text("港口灯火  ")<<m.light<<" → "<<m.light-ArtPrice,Mint);
            lower.center(x,cy+(ds?3:6),"永久学会并装备，下次出港生效",Paper);
            lower.center(x,cy+(ds?30:60),"保留原技能，之后可免费换回",Fog);
        }
        return;
    }
    if(a.page==Page::Academy) {
        const auto& m=g.meta;
        const int id=a.topicId(),who=a.sheet,style=m.selected[who],y=h-124;
        const auto& subject=syllabus[id];
        outlook(0,y,2);
        top.plate({mid-108,y-50,216,42},Deep,5);
        top.image(faces[who],mid-104,y-49,40,40);
        top.text(mid-59,y-43,Text(captains[who].name)<<"   战术研习    "<<who+1<<"/3",CaptainInk[who]);
        top.text(mid-59,y-25,Text("已装备  ")<<(style?syllabus[classId(who,style-1)].title:"无"),Mint);
        top.edge(y);
        top.center(mid,y+8,Text("灯火 ")<<m.light<<"    已学 "<<m.completed()<<"/9    每人可装一项",Gold);
        top.center(mid,y+29,Text("每战首次")<<subject.task<<"，"<<subject.effect,Paper);
        top.center(mid,y+50,"满足条件并获胜可集印，无需先装备",Sky);
        top.center(mid,y+70,"每海一印    进阶可试用和更换主动技能",Fog);
        Text status;
        if(m.knows(id))status<<"免费切换，下次出港生效";
        else if(m.marks[id]<subject.marks)status<<"还差 "<<subject.marks-m.marks[id]<<" 印    学会后自动装备";
        else if(m.light<subject.fee)status<<"还差 "<<subject.fee-m.light<<" 灯火，出港狩猎可赚取";
        else status<<"花 "<<subject.fee<<" 灯火学会并装备，下次出港生效";
        top.center(mid,y+99,status,m.eligible(id)?Mint:Gold);
        return;
    }
    if(a.page==Page::Port) {
        const char* pages[]={"港口建设","船长室","远航准备"};
        if(a.sheet==0)ocean(0,h-99,0);
        else outlook(0,h-99,a.sheet==1?2:1);
        top.edge(h-99);
        pageTitle(top,h-88,Text(pages[a.sheet])<<"  "<<a.sheet+1<<"/3",Paper);
        top.icon(5,mid-63,h-47,29);
        top.center(mid+16,h-59,Text("灯火 ")<<g.meta.light,Gold,2);
        top.center(mid,h-22,a.sheet==1?"初始开放 4 件专属，每级再开放 1 件":
            "永久保留，下次出港生效",Fog);
        return;
    }
    if(a.page==Page::Supplies) {
        outlook(0,h-104,0);
        top.edge(h-104);
        pageTitle(top,h-94,g.meta.station?"出港补给":"出港准备",Gold);
        const int style=g.meta.selected[a.who];
        top.center(mid,h-59,Text(tides[a.hard])<<"  "<<captains[a.who].name<<"  /  "<<(style?syllabus[classId(a.who,style-1)].title:"未装备战术"),Paper);
        Text flags;
        if(a.orders) {
            flags<<"本局试炼";
            for(int i=0;i<TrialCount;++i)if(a.orders&trialBit(i))flags<<"  "<<challenges[i].title;
            flags<<"  每首领 +"<<2*bitCount(a.orders)<<" 灯火";
        }else flags<<(g.meta.wins?"试炼关闭":"首胜后开放试炼")<<(g.meta.station?"    任选一份补给启航":"    本次不带补给");
        top.center(mid,h-33,flags,a.orders?Coral:Fog);
        return;
    }
    if(a.page==Page::MixColor || a.page==Page::StockChoice) {
        const bool seek=a.page==Page::StockChoice;
        strip(seek?"寻宝客  /  联动换货":"领航员  /  选色洗牌",false);
        const int y=h-103;
        outlook(26,y-26,seek?1:2);
        top.edge(y);
        if(seek) {
            top.center(mid,y+10,"每海一次  选一件普通商品换货",Gold);
            const int prior=r.offers[a.focus];
            if(prior>=0)top.center(mid,y+33,Text("换下 ")<<perks[prior].name<<"    匹配 "<<r.seekTheme(a.focus),Paper);
            top.center(mid,y+56,"随机换为同类商品，购买仍需金币",Mint);
            top.center(mid,y+79,ds?"上下选择   A 换货   B 返回":"不消耗灯火，其他商品保留",Fog);
        }else {
            top.center(mid,y+10,Text("剩余洗牌 ")<<r.shuffle<<" 次    本次消耗 1 次",Gold);
            top.center(mid,y+33,"新盘保证有所选颜色的四连",Paper);
            top.center(mid,y+56,r.has(Compass)?"潮汐罗盘  可在新盘与原盘中选择":"不消耗回合，螃蟹数量和血量不变",Mint);
            top.center(mid,y+79,ds?"方向键选择   A 洗牌   B 返回":"点选颜色洗牌，返回不消耗次数",Fog);
        }
        return;
    }
    if(a.page==Page::Contracts) {
        strip("深海签约",false);
        const int y=h-103;
        outlook(26,y-26,1);
        insuranceNotice();
        top.edge(y);
        const int fee=Run::contractFee(a.focus),id=r.contract(a.focus);
        top.center(mid,y+10,"放弃本次免费补给，改签一项",Gold);
        if(id>=0)top.center(mid,y+33,Text(a.focus?"通用遗物   ":"船员   ")<<perks[id].name<<"   /   仅本局生效",Paper);
        Text cost("金币 ");
        if(r.gold>=fee)cost<<r.gold<<" → "<<r.gold-fee<<"    支付 "<<fee<<" 金";
        else cost<<r.gold<<"    还差 "<<fee-r.gold<<" 金";
        top.center(mid,y+56,cost,r.gold>=fee?Mint:Coral);
        top.center(mid,y+79,ds?"上下选择   A 签约   B 返回补给":"点选后再签约，返回可免费领取补给",Fog);
        return;
    }
    if(a.page==Page::PayConfirm) {
        const auto& buy=a.payment;
        const int left=r.gold-buy.fee;
        const char* names[]={"备用火药","备用盾板","采购灯油","修理船体"};
        const bool roll=buy.action==Op::Roll;
        const char* name=roll?(r.stage==Prize?"重选战后奖励":"重选全部商品"):
                         buy.item>=0?perks[buy.item].name:names[buy.slot];
        strip("确认支出",false);
        const int base=h-96;
        outlook(26,base-26,r.stage==Camp?r.sector():1);
        top.edge(base);
        pageTitle(top,base+10,name,Paper);
        top.center(mid,base+46,Text("持有 ")<<r.gold<<" 金    支付 "<<buy.fee<<" 金    还剩 "<<left<<" 金",Gold);
        Text reason;
        if(buy.action==Op::SignContract)reason<<"签约后放弃本次免费补给";
        else if(roll)reason<<(r.stage==Prize?"放弃这组三选一奖励":"放弃当前全部商品");
        else if(buy.slot==3)reason<<"船体 "<<r.hp<<" → "<<lo(r.maxhp,r.hp+r.repairAmount());
        else if(r.stage==Trade)reason<<"商船限购一件，仍可修理";
        else if(!r.rest)reason<<"可先在休息区领取 6 金补给";
        else reason<<"本次购物后，仍可在港内选购";
        top.center(mid,base+69,reason,Sky);

        // Only list changed effects. No reroll, item pickup or temporary
        // purchase is needed to draw this screen.
        int row=0;
        // Reflux can drop at the same purchase as all four passive bonuses.
        const bool reflux=r.losesReflux(buy.fee);
        const int pitch=reflux?(ds?27:40):(ds?35:51),edge=ds?9:14;
        lower.center(lower.w/2,ds?10:27,"付款后的变化",Gold);
        const auto line=[&](int id,const char* value) {
            const int y=(ds?32:64)+pitch*row++;
            lower.plate({edge,y,lower.w-2*edge,pitch-4},Panel,5);
            if(id<0)lower.icon(Coin,edge+19,y+pitch/2-2,ds?21:28);
            else itemArt(lower,id,edge+19,y+pitch/2-2,ds?23:30);
            lower.text(edge+39,y+pitch/2-8,id<0?r.spell().name:perks[id].name,Paper);
            lower.right(lower.w-edge-9,y+pitch/2-8,value,Coral);
        };
        if(reflux)line(-1,Text("返蓝暂停，还差 ")<<RefluxGold-left<<" 金");
        const bool risk=r.insuranceDrop(buy.fee,buy.item);
        if(risk)line(Insurance,r.insured?"连金少 4 盾，复活已用":"连金盾与复活暂时失效");
        if(buy.item==Ledger && !r.fleetAt(left))line(Ledger,"不足 7 金，暂时无加成");
        else if(r.has(Ledger) && r.fleetBonus()>r.fleetAt(left))
            line(Ledger,Text("连金伤害与盾  +")<<r.fleetBonus()<<" → +"<<r.fleetAt(left));
        if(buy.item==Treasury && !Run::treasuryAt(left))line(Treasury,"不足 5 金，暂时无加成");
        else if(r.has(Treasury) && Run::treasuryAt(r.gold)>Run::treasuryAt(left))
            line(Treasury,Text("每笔伤害  +")<<Run::treasuryAt(r.gold)<<" → +"<<Run::treasuryAt(left));
        if(r.has(Purser) && r.purserMana(r.gold)>r.purserMana(left))line(Purser,"开战法力  +2 → +1");
        if(row<=2) {
            const int y=ds?109:199;
            const int gap=ds?19:27;
            const char* what[]={"下战首段炮伤 +6","下战首回合护盾 +8","结算时多带回 1 灯火","立即修复船体"};
            const auto item=buy.item>=0?r.perkInfo(buy.item):Perk{};
            lower.center(lower.w/2,y,roll?"重选规则":"支付后获得",Fog);
            lower.center(lower.w/2,y+gap,roll?"换掉当前的三项选择":buy.item>=0?item.line1:what[buy.slot],Paper);
            Text detail;
            if(roll)detail<<(r.stage==Prize?"有新选项时可花 1 灯火刷新":"本店不能再次重选");
            else if(buy.item>=0)detail<<item.line2;
            else if(buy.slot==3)detail<<"船体 "<<r.hp<<" → "<<lo(r.maxhp,r.hp+r.repairAmount());
            else if(buy.slot!=2 && r.kit)detail<<"将替换已选的补给";
            else detail<<"商船限购一件，仍可修理";
            lower.center(lower.w/2,y+gap*2,detail,Sky);
        }
        Text note;
        if(risk)note<<"再攒 "<<InsuranceGold-left<<" 金恢复海险"<<(r.insured?"的连金盾":"");
        else if(reflux)note<<"持有 "<<RefluxGold<<" 金即可恢复技能返蓝";
        else note<<"攒回金币可恢复加成";
        lower.center(lower.w/2,lower.h-(ds?63:104),note,Mint);
        return;
    }
    if(a.page==Page::LightConfirm) {
        strip("战后奖励",false);
        ocean(26,h-118,0);
        top.edge(h-92);
        pageTitle(top,h-80,"灯火刷新",Gold);
        top.center(mid,h-42,Text("港口余额  ")<<g.meta.light<<" → "<<g.meta.light-1,Paper);
        top.center(mid,h-21,"本次航程未结算的灯火不受影响",Fog);
        const int y=lower.h/2;
        lower.center(lower.w/2,y-70,"消耗 1 灯火，替换当前三选一奖励",Paper);
        lower.center(lower.w/2,y-43,"每组限一次，刷新后立即保存",Gold);
        return;
    }
    if(a.page==Page::RestArea || a.page==Page::Tuning || a.page==Page::LeaveConfirm) {
        camp();return;
    }
    if(a.page!=Page::Codex)return;
    const int who=a.who,level=a.game.meta.mastery[who];
    const char* tracks[3][2]={{"重炮压制","破蟹连射"},{"盾壁反击","盾炮轮转"},{"赏金火力","财富积累"}};
    ocean(0,h-79,who+1);
    const int size=lo(h-95,114);
    top.plate({mid-size/2-3,(h-79-size)/2-3,size+6,size+6},CaptainInk[who],3);
    top.image(faces[who],mid-size/2,(h-79-size)/2,size,size);
    top.edge(h-79);
    pageTitle(top,h-66,Text(captains[who].name)<<"  /  "<<tracks[who][a.sheet],CaptainInk[who]);
    top.center(mid,h-31,Text("专属遗物  ")<<4+level<<"/6    船长室 "<<level<<"/2    第 "<<a.sheet+1<<" 页",Paper);
    int y=ds?7:14,step=(lower.h-(ds?43:69)-y)/3;
    for(int j=0;j<3;++j) {
        int id=branchItem(who,a.sheet,j);
        const auto item=currentPerk(id);
        const bool unlocked=level>=item.tier;
        int cy=y+step*j+step/2,x=ds?52:66,info=ds?131:151;
        lower.box({9,y+j*step,lower.w-18,step-4},Panel,unlocked?Edge:Brass,4);
        itemArt(lower,id,ds?30:39,cy-2,ds?30:44);
        lower.text(x,cy-20,item.name,unlocked?CaptainInk[who]:Gold);
        Text status;
        if(unlocked)status<<"已开放";
        else status<<"船长室 "<<item.tier<<" 级";
        lower.text(x,cy+2,status,unlocked?Mint:Fog);
        lower.text(info,cy-20,item.line1,Paper);
        lower.text(info,cy+2,item.line2,Fog);
    }
}
} // namespace mh
