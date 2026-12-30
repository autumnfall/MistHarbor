#include "view.hpp"

namespace mh {
namespace {
void badgeLine(Canvas c,int y,int hp,int maxhp,int stars,int allies) {
    c.center(c.w/2,y,Text("船体 ")<<hp<<"/"<<maxhp<<"    本局灯火 "<<stars<<"    船队 "<<allies,Paper);
}
void logTitle(Canvas c,const char* title,const char* line) {
    pageTitle(c,c.h-62,title);
    c.center(c.w/2,c.h-26,line,Fog);
}
void stat(Canvas c,int x,int y,const char* label,int n,Ink color,bool big) {
    c.center(x,y,label,Fog);
    c.center(x,y+(big?22:16),Text()<<n,color,big?2:1);
}
void header(Canvas c,int y,const char* label) {
    int d=textWidth(label)/2+12;
    c.fill(18,y+6,c.w/2-18-d,1,Edge);
    c.fill(c.w/2+d,y+6,c.w/2-18-d,1,Edge);
    c.center(c.w/2,y,label,Gold);
}
const char* locationHint(const Run& r) {
    switch(r.stage) {
    case Salvage:return "旧船舱里传来敲击声，甲板即将坍塌";
    case Storm:return "礁石间闪着金光，抢在巨浪前作决定";
    case Trade:return r.classic?"船员 7 金币   遗物 12 金币   修理 5 金币":
        r.spentAtSea?"已选购 1 件，可继续修理或离开":
        (r.imported(r.offers[0]) || r.imported(r.offers[1]) || r.imported(r.offers[2]))?
            "限购 1 件，特供为两倍价，仅本局开放":"可选购 1 件，另可花 6 金修复 8 船体";
    case SignalTower:return r.kit?"可改换下战补给，或保留补给取金币":"点亮信号灯，选择下战补给或领取金币";
    case Dock:return "潮水退去，船匠们正等你下令";
    default:return "";
    }
}
void archiveInfo(Canvas c,int y,int step,const Game& data) {
    const auto& r=data.run;
    const auto& m=data.meta;
    const int x=c.w/2;
    int levels=0;
    for(int i=0;i<Buildings;++i)levels+=m.rank(i);
    const bool active=r.stage!=End && r.stage!=Idle;
    Text row;
    if(active) {
        row<<(r.dark()?"黑潮 ":"")<<captains[r.captain].name<<"   "<<r.day+1<<"/"<<r.stops()<<"   "
           <<(r.stage==Camp?ports[r.sector()]:r.water())<<"   船体 "<<r.hp<<"/"<<r.maxhp;
    }else row<<(m.voyages?"已回港，暂无进行中的航程":"尚未出港");
    c.center(x,y,row,active?Mint:Paper);
    c.center(x,y+step,Text("灯火 ")<<m.light<<"    港口建设 "<<levels<<"/16    勋章 "<<m.badgeCount()<<"/9",Gold);
    c.center(x,y+step*2,Text("出港 ")<<m.voyages<<"    通关 "<<m.wins<<"    最长连线 "<<m.best,Fog);
}
Text prizeLine(const Run& r,const Strike& s,const Meta& m) {
    if(r.atGate() && r.tasks.done(r.sector())) {
        Text t(missions[r.task()].title);
        t<<(r.tasks.fresh(r.sector())?"  新印":"  交付")<<" +"<<TaskPay<<" 灯火";
        if(r.newStamps(r.sector()))t<<"   传承 +"<<r.newStamps(r.sector())<<" 印";
        if(r.collectionBonus(m))t<<"   +"<<r.collectionBonus(m)<<" 灯火";
        return t;
    }
    if(r.atGate() && r.newStamps(r.sector())) {
        Text t("传承新印 +");
        t<<r.newStamps(r.sector());
        if(r.collectionBonus(m))t<<"    集齐 +"<<r.collectionBonus(m)<<" 灯火";
        if(s.shown)t<<"    金币 +"<<s.bonusGold<<"    修复 +"<<s.bonusHp;
        return t;
    }
    Text t;
    if(r.task() && !r.atGate())t<<missions[r.task()].title<<" "<<r.tasks.progress(r.sector())<<"/"<<missions[r.task()].required;
    else t<<(r.claimedFirst()?"遗物已预领":"战后");
    if(s.shown) {
        t<<"  金币 +"<<s.bonusGold<<"   修复 +"<<s.bonusHp<<"   船体 "<<r.hp<<"/"<<r.maxhp;
    } else t<<"  船体 "<<r.hp<<"/"<<r.maxhp<<"   金币 "<<r.gold;
    return t;
}
}

void View::title() const {
    int w=top.w,h=top.h,mid=w/2;
    int s=ds?4:limit((h+60)/75,3,5);
    int logoY=hi(19,(h-12*s)/5);
    ocean(0,h,0);
    // High-contrast, stepped letterpress shadow stays legible against the setting sun.
    int span=4*12*s+3*(s+1);
    const char* letters[]={"雾","港","猎","团"};
    for(int i=0;i<4;++i) {
        int x=mid-span/2+i*(13*s+1);
        for(int dx=-2;dx<=2;++dx) {
            top.text(x+dx,logoY-2,letters[i],Deep,s);
            top.text(x+dx,logoY+5,letters[i],Deep,s);
        }
        top.text(x,logoY+3,letters[i],rgb(0x9e4a31),s);
        top.text(x,logoY+1,letters[i],Gold,s);
        top.text(x,logoY,letters[i],Paper,s);
    }
    int by=logoY+12*s+5;
    top.plate({mid-90,by,180,20},Deep,6);
    top.center(mid,by+4,"M I S T   H A R B O R",Gold);
    top.diamond(mid-76,by+10,3,Gold);
    top.diamond(mid+76,by+10,3,Gold);
    int size=lo(150,h-by-13);
    int wave=int(a.now/275%8);
    top.image(actors[0],mid-size/2,h-size+dist(4,wave)-3,size,size);
    top.edge(h-1);
    top.plate({top.w-53,h-22,48,17},Deep,4);
    top.right(top.w-11,h-20,Text("v")<<Release,Fog);
    if(!ds && lower.h>=410)lower.center(lower.w/2,lower.h-27,"连起炮弹，击破甲板蟹，再换色续连",Fog);
}

void View::logbook() const {
    const auto& m=g.meta;
    const int mid=top.w/2,center=lower.w/2;
    const int y=top.h-150;
    outlook(0,y,2);
    top.edge(y);
    top.plate({mid-109,y-50,218,45},Deep,5);
    top.center(mid,y-44,Text("航程战报   ")<<m.recorded()<<"/"<<LogLimit<<" 局已归档",Gold);
    top.center(mid,y-25,Text("累计结算 ")<<m.voyages<<"     通关 "<<m.wins,Paper);
    if(!g.entries()) {
        top.center(mid,y+33,"还没有单局战报",Paper);
        top.center(mid,y+62,"新航程自动记录，可中途归港查看",Sky);
        top.center(mid,y+87,Text("保留最近 ")<<LogLimit<<" 局和正在进行的航程",Gold);
        top.center(mid,y+120,"旧版已结算的详细数据无法补记",Fog);
        lower.center(center,ds?64:116,"只保存在本机，不会自动上传",Mint);
        lower.center(center,ds?90:145,"演练和预览不写入记录",Paper);
        return;
    }
    const auto row=g.entry(a.sheet);
    const bool old=!a.sheet && g.recording() && !r.trialRules();
    const auto& t=row.totals;
    const Ink state=row.outcome==Cleared?Mint:row.outcome==Sunk?Coral:Gold;
    top.center(mid,y+10,Text()<<a.sheet+1<<"/"<<a.pages()<<"    "<<tides[row.tide]<<"  "<<captains[row.captain].name<<"    "<<row.result(),state);
    Text where;
    where<<"第 "<<row.stop<<" 站";
    if(row.foe!=255)where<<"    "<<foes[row.foe].name;
    where<<"    船体 "<<row.hull<<"/"<<row.capacity;
    top.center(mid,y+31,where,Paper);
    const char* provision=row.provision();
    if(old && !r.navRules() && row.pack>=FreshDeck)provision=row.pack==FreshDeck?"备用甲板":"修理套件";
    Text load;
    load<<provision<<"    战术 "<<row.training();
    if(!old)load<<"    建设 "<<row.port<<"/16";
    top.center(mid,y+52,load,Sky);
    Text conditions;
    if(!row.orders)conditions<<(old?"旧档快照，未记录的项目留空":"未开启试炼");
    for(int i=0;i<TrialCount;++i)if(row.orders&trialBit(i))conditions<<challenges[i].title<<"  ";
    if(row.detail.edition>=ArtEdition)conditions<<"    主动 "<<ability(row.captain,row.form).name;
    top.center(mid,y+73,conditions,row.orders?Gold:Fog);
    top.center(mid,y+94,Text("回合 ")<<row.turns<<"    最长 "<<row.longest<<" 格    胜 "<<row.wins<<" 战    强敌 "<<row.victories(),Paper);
    Text resources;
    resources<<"余金 "<<row.gold;
    if(!old)resources<<"    支出 "<<t.paid<<"    无伤 "<<t.perfect<<" 战";
    top.center(mid,y+115,resources,Gold);
    Text origin;
    origin<<(old?"旧档":editionName(row.detail.edition))<<"   船员与遗物共 "<<bitCount(row.gear)+bitCount(row.unique)<<" 件";
    top.center(mid,y+136,origin,Fog);
    const int start=ds?13:32,pitch=ds?23:36;
    if(a.logOrders) {
        if(row.detail.edition<TaskEdition) {
            lower.center(center,start+pitch,"本局沿用旧规则，未记录委托和支出降档",Fog);
            lower.center(center,start+pitch*2,"预领后的首胜选择从新航程起记录",Paper);
            return;
        }
        const auto& jobs=row.tasks;
        const int x[]={lower.w/10,lower.w*35/100,lower.w*59/100,lower.w*83/100};
        const char* fields[]={"海域","委托或旗","达标胜场","交付"};
        for(int i=0;i<4;++i)lower.center(x[i],start,fields[i],Sky);
        for(int j=0;j<Sectors;++j) {
            const int id=jobs.id(j),line=start+pitch*(j+1);
            const auto& job=missions[id];
            lower.center(x[0],line,Text("第 ")<<j+1<<" 海",Paper);
            if(!id) {
                lower.center(x[1],line,row.stop>j*Leg?"未接取":"未抵达",Fog);
                for(int i=2;i<4;++i)lower.center(x[i],line,"-",Fog);
                continue;
            }
            lower.center(x[1],line,jobs.paid(j)?job.flag:job.title,jobs.paid(j)?Gold:Paper);
            lower.center(x[2],line,Text()<<jobs.progress(j)<<"/"<<job.required,jobs.ready(j)?Mint:Paper);
            const bool active=row.outcome==InProgress && row.stop<=(j+1)*Leg;
            const char* status=jobs.fresh(j)?"新印":jobs.done(j)?"已交付":!active?"未交付":jobs.ready(j)?"待胜首领":"未达标";
            lower.center(x[3],line,status,jobs.fresh(j)?Gold:jobs.done(j)?Mint:Fog);
        }
        const int v=start+pitch*4;
        lower.fill(13,v-4,lower.w-26,1,Edge);
        Text status;
        if(row.pack>=FirstHeirloom) {
            status<<"首胜 ";
            if(row.detail.edition>=ConvoyEdition && jobs.firstPrize()>=2)status<<"首领战";
            status<<(jobs.firstPrize()?jobs.firstPrizeName():row.outcome==InProgress?"待领取":"未领取")<<"    ";
        }
        status<<"升旗花 "<<jobs.spending()<<"    交付得 "<<TaskPay*jobs.completed()<<" 灯火";
        lower.center(center,v+6,status,Gold);
        Text pay;
        if(row.unique&relicBit(Insurance))pay<<"海险失效 "<<jobs.coverageDrops()<<(jobs.coverageDrops()==7?"+":"")<<" 笔  ";
        if(row.unique&relicBit(Ledger))pay<<"舰队降档 "<<jobs.fleetDrops()<<(jobs.fleetDrops()==7?"+":"")<<" 笔";
        if(!textWidth(pay))pay<<"同海同项首次交付获得新印";
        lower.center(center,v+pitch+6,pay,jobs.coverageDrops() || jobs.fleetDrops()?Coral:Fog);
        return;
    }
    if(a.logDetails) {
        const auto& d=row.detail;
        if(!d.edition) {
            lower.center(center,start+pitch,"本局沿用旧规则，未记录防守明细",Fog);
            lower.center(center,start+2*pitch,"从新航程起，记录平均连格和破蟹数",Paper);
            lower.center(center,start+3*pitch,"落锚、涌潮及最后一击也会入账",Sky);
        }else if(!row.turns) {
            lower.center(center,start+pitch,"尚未出手",Sky);
            lower.center(center,start+2*pitch,"预览与沙漏免费修理不计入回合",Fog);
        }else {
            const int avg=(10*d.cells+row.turns/2)/row.turns;
            lower.center(center,start,Text("每回合 ")<<avg/10<<"."<<avg%10<<" 格    破蟹 "<<d.crabs<<" 只",Sky);
            Text response;
            response<<"解锚 ";
            if(d.anchors)response<<d.secured<<"/"<<d.anchors;else response<<"-";
            response<<"    退潮 ";
            if(d.surges)response<<d.calmed<<"/"<<d.surges;else response<<"-";
            lower.center(center,start+pitch,response,Gold);
            if(row.bosses.volleys)
                lower.center(center,start+2*pitch,Text("击退夜袭 ")<<row.bosses.repelled<<"/"<<row.bosses.volleys<<"    按敌人出手计",Gold);
            else lower.center(center,start+2*pitch,"只统计敌人出手的次数，先击沉不计",Fog);
            lower.fill(13,start+3*pitch-3,lower.w-26,1,Edge);
            lower.center(center,start+3*pitch+6,Text("末笔来袭 ")<<d.incoming<<"    格挡 "<<d.blocked<<"    浮舱 "<<d.buoy,Paper);
            const int net=d.incoming-d.blocked-d.buoy;
            lower.center(center,start+4*pitch+6,Text("穿透伤害 ")<<net<<"    含超出船体的部分",net?Coral:Mint);
            lower.center(center,start+5*pitch+6,"来袭已扣除变招与技能抵消的伤害",Fog);
        }
        return;
    }
    const bool logged=row.detail.edition>=RouteEdition;
    const int cols[]={logged?lower.w/11:lower.w/7,logged?lower.w/4:lower.w*3/7,
                      logged?lower.w*41/100:lower.w*13/20,logged?lower.w*61/100:lower.w*17/20,lower.w*85/100};
    const char* keys[]={"海域","强敌胜","战损","首领战损","入场船体"};
    for(int i=0;i<4+logged;++i)lower.center(cols[i],start,keys[i],Sky);
    for(int j=0;j<Sectors;++j) {
        const int line=start+(j+1)*pitch;
        lower.center(cols[0],line,Text("第 ")<<j+1<<" 海",Paper);
        const bool arrived=row.stop>j*Leg;
        const bool fought=row.stop>(j+1)*Leg || (row.stop==(j+1)*Leg && row.foe!=255);
        const bool values[]={arrived,arrived && !old,fought && !old};
        const int numbers[]={row.elites[j],t.loss[j],t.boss[j]};
        for(int i=0;i<3;++i) {
            Text value;
            if(values[i])value<<numbers[i];else value<<"-";
            lower.center(cols[i+1],line,value,!values[i]?Fog:i?Coral:Gold);
        }
        if(logged) {
            const int hp=row.bosses.hull[j],cap=row.bosses.limit[j];
            if(cap)lower.center(cols[4],line,Text()<<hp<<"/"<<cap,hp==cap?Mint:Paper);
            else lower.center(cols[4],line,"-",Fog);
        }
    }
    const int v=start+pitch*4;
    lower.fill(13,v-4,lower.w-26,1,Edge);
    if(old) {
        lower.center(center,v+9,"旧档仅保留本局进度和累计战绩",Fog);
        lower.center(center,v+pitch+7,"新开航程将记录战损、施法和补给",Paper);
    }else {
        lower.center(center,v+6,Text("施法  低 ")<<t.casts[0]<<"    中 "<<t.casts[1]<<"    高 "<<t.casts[2]<<"    战术 "<<t.lessons<<" 战",Sky);
        Text benefit;
        if(!row.pack)benefit<<"本局未带补给";
        else if(row.pack>=FirstHeirloom)benefit<<"预领专属  "<<row.provision()<<"    首领战 +3 蓝";
        else {
            const char* units[]={"","金","法力","点减伤","金","法力","点修理"};
            static_assert(sizeof units/sizeof *units==FirstHeirloom,"one label per provision");
            benefit<<row.provision()<<"  累计 "<<t.benefit<<" "<<units[row.pack];
        }
        lower.center(center,v+pitch+6,benefit,Mint);
    }

}

void View::medals() const {
    const Meta& m=a.game.meta;
    const int tide=a.sheet,mid=top.w/2,base=top.h-100;
    const bool locked=tide>m.lastTide();
    if(a.showCareer) {
        const auto stats=m.career();
        const int chart=limit((top.h-124)/2,38,112),step=(top.h-chart-66)/3;
        ocean(0,chart,tide==BlackTide?4:tide+1);
        if(!a.message() && !a.saveError) {
            top.plate({mid-89,chart/2-12,178,24},Deep,5);
            top.center(mid,chart/2-6,Text(tides[tide])<<"    船长战绩",Gold);
        }
        top.edge(chart);
        const char* const headings[]={"船长","通关","沉没","放弃","胜率"};
        auto col=[&](int k){return 6+(top.w-12)*(k*2+1)/10;};
        for(int k=0;k<5;++k)top.center(col(k),chart+6,headings[k],Fog);
        for(int who=0;who<3;++who) {
            const auto& entry=stats.cells[tide][who];
            const int row=chart+24+who*step,cy=row+(step-4)/2,y=cy-6;
            top.plate({8,row,top.w-16,step-4},Panel,4);
            top.fill(10,row+4,3,step-12,CaptainInk[who]);
            top.center(col(0),y,captains[who].name,CaptainInk[who]);
            if(!entry.total()) {
                top.center(mid,y,"暂无分项记录",Fog);
                continue;
            }
            top.center(col(1),y,Text()<<entry.wins,Mint);
            top.center(col(2),y,Text()<<entry.sunk,entry.sunk?Coral:Paper);
            top.center(col(3),y,Text()<<entry.retired,Paper);
            if(entry.decided())top.center(col(4),y,Text()<<entry.rate()<<"%",Gold);
            else top.center(col(4),y,"--",Fog);
        }
        const int tracked=stats.total(),missing=m.voyages-tracked;
        top.center(mid,top.h-37,Text("已记录 ")<<tracked<<" 局    旧档无明细 "<<missing<<" 局",missing?Gold:Sky);
        top.center(mid,top.h-19,"胜率只计通关和沉没，放弃单列",Fog);
    }else{
        ocean(0,base,tide==BlackTide?4:tide+1);
        if(!a.message() && !a.saveError) {
            top.plate({mid-77,8,154,23},Deep,4);
            top.center(mid,13,Text("航海勋章    ")<<m.badgeCount()<<"/9",Gold);
        }
        top.edge(base);
        top.center(mid,base+9,Text(tides[tide])<<(locked?"  未解锁":tide==BlackTide?"  +12 灯火":
            tide==High?"  +4 灯火":"  初航"),locked?Fog:tide==BlackTide?Coral:Gold,2);
        top.center(mid,base+42,tide==BlackTide?"首领每击 +4，每海前两胜强敌各减 2":
            tide==High?"第二海域起有铁甲蟹，强敌随本海胜场变强":"任一船长击败夜潮之主，开启涨潮",Paper);
        top.center(mid,base+61,tide==BlackTide?"每海第三胜起强化首领，首关可三修或四盾解锚":
            tide==High?"通关涨潮，可在正式航程挑战黑潮":"每位船长在每种海况下各有一枚勋章",Sky);
        top.center(mid,base+81,a.active()?"航行中，可试打首领，不影响本局":locked?
            (tide==BlackTide?"通关涨潮解锁，现在可以试打首领":"通关平潮解锁，现在可以试打首领"):
            ds?"方向键换海况   A 选船长   Y 试首领":"选择一行海况，再选船长或试打首领",Fog);
    }
    const int y=ds?17:30;
    for(int i=0;i<3;++i) {
        int x=lower.w*(3+i*2)/8;
        const char* name=captains[i].name;
        int left=x-(textWidth(name)+29)/2;
        lower.image(faces[i],left,y-13,26,26);
        lower.text(left+29,y-6,name,CaptainInk[i]);
    }
}

void View::guide() const {
    const bool mana=a.pages()>5;
    if(a.sheet>=5) {
        const int who=a.sheet-6,x=lower.w/2;
        const int start=ds?38:69,step=ds?31:50;
        ocean(0,top.h-77,1,true);
        const int slot=who<0?0:a.helpFrom==Page::Paused && who==r.captain?r.form:a.chosenForm(who);
        logTitle(top,who<0?"法力与技能":ability(who,slot).name,
            who<0?"通常从零开始，法力上限 9 点":captains[who].name);
        header(lower,ds?8:17,Text("航行指南   ")<<a.sheet+1<<"/"<<a.pages());
        if(who<0) {
            const char* tips[]={"每枚闪电金币回 1 蓝，持有金币不变","划线前点技能或按 L，可提前预备",
                "算上这笔，自动放够得着的最高档","依次花 3、6、9 蓝，不足 3 只充能","连线额外回蓝最多 2，战后清空"};
            for(int j=0;j<5;++j)lower.center(x,start+j*step,tips[j],j==1?Gold:Paper);
        }else {
            lower.center(x,start,"点技能预备，再点一次取消",Sky);
            for(int j=0;j<3;++j)
                lower.center(x,start+(j+1)*step,Text()<<(j+1)*3<<" 蓝  "<<ability(who,slot).lines[j],j==2?Gold:Paper);
            const char* notes[]={"齐射不参与破蟹，穿甲最多抵消实际护甲",
                "技能盾能挡伤，巨钳反弹仍要手动连盾","只夺本体剩余攻击，夺取多少就打多少"};
            lower.center(x,start+4*step,slot?ability(who,slot).focus:notes[who],Mint);
        }
        return;
    }
    const char* labels[]={"连线出招","破蟹续连","三段航程","补给港","灯火与成长"};
    const char* subtitles[]={"相邻八方向，斜线也能连","先击沉海兽，本回合免受反击",
        "每关九次三选一，第十站迎战首领","第 10、20 站后靠港，不占用航点","灯火可用于港口建设与局内刷新"};
    int mid=lower.w/2,h=lower.h;
    if(a.sheet>=3)outlook(0,top.h-77,a.sheet==3?0:1);
    else ocean(0,top.h-77,a.sheet==2?0:1,true,a.sheet==2?-1:0);
    logTitle(top,labels[a.sheet],subtitles[a.sheet]);
    header(lower,ds?8:17,Text("航行指南   ")<<a.sheet+1<<"/"<<a.pages());
    const char* tips[5][4]={
        {"每枚炮弹造成 2 点基础伤害","每枚盾挡 2 点，船体上方蓝条是本轮盾",mana?"闪电金币回 1 蓝，点技能或按 L 预备":"每枚金币可带来 1 金币","每枚扳手在来袭前修复 2 点船体"},
        {"甲板蟹通常令本轮来袭增加 3 点","点蟹或移到蟹上按 A，按青标连炮","这段炮伤够破蟹，余伤打到海兽","可停在蟹上，亮格能接成同色三连"},
        {"首战两派各一件专属，另可选船员","狩猎招募船员，强敌与首领给遗物","每三回合敌攻 +1，首领 +2，上限 +6","末关有铁甲蟹，四炮可破 8 点蟹血"},
        {"补给港可购买船员和两类遗物","购物前可重选一次，另有免费休整","修船、整备或领取金币和重选",mana?"两次入港各领 10 金，首段回蓝每战一次":"整备每段生效，单枚基础值不变"},
        {"通关或沉没，每 10 余金换 1 灯火","主动放弃不兑换，仍带回已得灯火","先免费或花 4 金重选，再用 1 灯火","若无普通重选资源，可直接用灯火"}
    };
    static constexpr int pictures[][4]={{0,1,2,3},{4,0,6,1},{6,9,4,10},{9,10,2,3},{5,2,6,5}};
    int start=ds?35:60,step=ds?30:50;
    for(int j=0;j<4;++j) {
        int y=start+j*step;
        lower.icon(pictures[a.sheet][j],ds?27:35,y+6,ds?23:34);
        lower.text(ds?48:65,y,tips[a.sheet][j],Paper);
    }
    int y=h-(ds?90:150);
    if(a.sheet==0) {
        lower.center(mid,y,"按住拖动，至少 3 枚同色，松手确认",Gold);
        lower.center(mid,y+(ds?18:26),"原路退一格撤销，划出棋盘取消",Fog);
    } else if(a.sheet==1) {
        lower.center(mid,y,"续段同色至少 3 枚，蟹不计入，可多连",Gold);
        lower.center(mid,y+(ds?18:26),"续段只连 1～2 枚就松手，整笔取消",Fog);
    } else if(a.sheet==2) {
        lower.center(mid,y,"A 选格或出手。提示后按 Y 比招，按下跟连",Gold);
        lower.center(mid,y+(ds?18:26),"B 撤回   X 提示   Y 洗牌   START 菜单",Fog);
    } else {
        lower.center(mid,y,a.sheet==3?"可先休整再购物，也可先购买再修船":"每组至多一次灯火刷新，确认后才扣款",Gold);
        lower.center(mid,y+(ds?18:26),a.sheet==3?"注意下一段敌人的行动，再决定买什么":"只使用港口余额，战斗洗牌不耗灯火",Fog);
    }
}
// A selected combat lane has an isolated copy of the exact opening state.
// Non-combat cards describe public terms only. Draw neither a reward nor a shop.
void View::details() const {
    const int side=a.focus,n=r.route[r.day][side],w=top.w,x=w/2;
    const bool fight=battleNode(n);
    const int step=top.h>=300?28:top.h>=236?23:20;
    const int base=top.h-5*step-5,y=base+7;
    strip(r.water());
    if(fight)ocean(26,base-26,sky(),true,a.preview.enemy);
    else if(n==Market || n==Haven || n==Beacon)outlook(26,base-26,n==Haven?2:n==Beacon?1:0);
    else ocean(26,base-26,n==Wreck?2:3,true);
    top.edge(base);
    header(lower,ds?10:21,r.lanes()==1?"航道详情":ds?"方向键查看   A 进入   B 返回":"点选航道查看详情，再决定是否进入");
    if(fight) {
        const auto& b=a.preview;
        const int foe=b.enemy;
        int hp=0;
        for(auto piece:b.board)if(piece.type==Crab)hp=piece.hp;
        Text info(foes[foe].name);
        info<<"   生命 "<<b.maxLife<<(b.challenge(DoubleCrab)?"   双蟹各 ":"   蟹血 ")<<hp;
        if(b.raid(10,1) && b.escortArmor())info<<"   每蟹供甲 "<<b.crabArmor(1);
        else if(b.alertArmor())info<<"   增援甲 "<<b.alertArmor();
        else if(n==Elite && b.risingTide() && b.sector())info<<"   本海第 "<<b.elitesCleared()+1<<" 场";
        header(top,y,info);
        for(int j=0;j<3;++j) {
            const int left=6+(w-12)*j/3,width=(w-12)/3-3;
            top.plate({left,y+step-3,width,step-2},j?Panel:rgb(0x592a36),3);
            top.center(left+width/2,y+step+(step-20)/2,
                Text("第 ")<<j+1<<" 击  "<<b.openingAttack(side,j),j?Paper:Coral);
        }
        const int extra=b.crabs()*b.clawDamage(),first=b.damage()+extra;
        Text hit("首轮来袭 ");
        hit<<first<<"  含蟹 "<<extra<<"    自带盾 "<<b.openingShield()<<"    船体 "<<b.hp<<"/"<<b.maxhp;
        top.center(x,y+step*2,hit,first>=b.hp+b.openingShield()?Coral:Paper);
        if(n==Finale && b.escorts()) {
            Text rule("次击夜袭 +");
            rule<<b.raid(10,1)<<"  留 "<<b.raidNeed()<<" 蓝抵消";
            if(b.raidCost())rule<<"  耗 "<<b.raidCost()<<" 蓝";
            else rule<<"  不耗蓝";
            top.center(x,y+step*3,rule,Sky);
        }else top.center(x,y+step*3,b.tactic(foe),Sky);
        Text prize;
        if(n==Finale)prize<<"胜利 +"<<b.battleLights(g.meta)+5+tideBonus(b.hard)<<" 灯火，余金每 10 换 1";
        else {
            const auto reward=r.rewardKind(n);
            prize<<"胜利  "<<(!r.day && !r.claimedFirst()?"专属可选":reward==RewardKind::Supplies?"补给":
                reward==RewardKind::Treasure?"遗物":"船员");
            prize<<"    金币 +"<<b.spoils()+b.bountyGold()<<"   灯火 +"<<b.battleLights(g.meta);
            if(b.atGate())prize<<"   靠港";
            if(b.atGate() && b.clawSupport())prize<<"  强敌 "<<b.elitesCleared()<<" 胜";
            if(n==Elite && r.bossBoost() && !r.pursuit())prize<<"  本海首领每击 -2";
            if(n==Elite && r.warnsAnchor()) {
                prize<<"  首领血+"<<r.anchorLife();
                if(r.nextAnchorAttack())prize<<" 攻+"<<r.nextAnchorAttack();
                prize<<" 锚+"<<r.anchorDamage();
            }else if(n==Elite && r.warnsRaid()) {
                const int each=r.lastHunt()?r.fifthIncrease():int(r.dark());
                if(each)prize<<"  每击+"<<each;
                prize<<" 夜袭-"<<r.raidStep();
            }else if(n==Elite && r.lastHunt()) {
                if(r.risksClaw())prize<<"  血+"<<ClawLife;
                prize<<"  首领攻+"<<r.fifthIncrease();
            }else if(n==Elite && r.risksClaw())prize<<"  巨钳生命 +"<<ClawLife<<" 每击 +"<<ClawAttack;
            else if(b.alertArmor())prize<<(b.linkRules()?"  炮配三盾或四金绕甲":"  炮配盾或金绕甲");
        }
        top.center(x,y+step*4,prize,Gold);
        return;
    }
    header(top,y,Text(locations[n])<<"   船体 "<<r.hp<<"/"<<r.maxhp);
    Text row[4];
    switch(n) {
    case Wreck:
        if(r.rescue>=0)row[0]<<"灯塔侦察  /  "<<perks[r.rescue].name<<"   船体 -4";
        else row[0]<<"船体 -4   "<<(!r.classic && r.rewardKind(n)==RewardKind::Supplies?"灯火 +2":
            r.rewardKind(n)==RewardKind::Treasure?"打捞遗物":"救出船员");
        row[1]<<"打开钱箱   金币 +8";
        row[2]<<"回收木料   船体 "<<r.hp<<" → "<<lo(r.maxhp,r.hp+7);
        row[3]<<(r.hp<=4?"船体不足 5 点，无法冒险打捞":"选择一项，无需战斗");
        break;
    case Squall:
        row[0]<<"船体 -7   "<<(!r.classic && r.rewardKind(n)==RewardKind::Supplies?"灯火 +3":"打捞遗物");
        row[1]<<"强化炮弹   每段伤害 +"<<r.segmentBonus(Shot)<<" → +"<<r.segmentBonus(Shot)+BoostPerRank;
        row[2]<<"强化护盾   每段盾 +"<<r.segmentBonus(Ward)<<" → +"<<r.segmentBonus(Ward)+BoostPerRank;
        if(!r.heirloomRules())row[2]<<"   另得 3 金";
        row[3]<<(r.hp<=7?"船体不足 8 点，仍可免费强化":"只选一项，强化可叠加到本局结束");
        break;
    case Haven:
        row[0]<<"修复 15 点   船体 "<<r.hp<<" → "<<lo(r.maxhp,r.hp+15);
        row[1]<<"强化修理   每段 +"<<r.segmentBonus(Fix)<<" → +"<<r.segmentBonus(Fix)+BoostPerRank<<"   另修复 6 点";
        if(r.manaRules())row[2]<<"每战首段回蓝 +"<<r.coinBoost()<<" → +"<<lo(2,r.coinBoost()+1)<<"   另得 4 金";
        else row[2]<<"强化金币   每段 +"<<r.segmentBonus(Coin)<<" → +"<<r.segmentBonus(Coin)+BoostPerRank<<"   另得 4 金";
        row[3]<<"免费选择一项，不占用补给港休整";
        break;
    case Beacon:
        row[0]<<"炮弹补给   下战首段炮伤 +6";
        row[1]<<"护盾补给   下战首轮护盾 +8";
        row[2]<<"领取金币   金币 +5，保留已有补给";
        row[3]<<(r.kit==PowderKit?"已有炮弹补给，改选护盾会替换":
            r.kit==ShieldKit?"已有护盾补给，改选炮弹会替换":"三选一，战前补给只生效一场");
        break;
    default:
        row[0]<<"船员 7 金    通用遗物 12 金";
        row[1]<<"修理 "<<r.repairCost()<<" 金   修复 "<<r.repairAmount()<<" 点船体";
        row[2]<<(!r.classic && r.sector()==2?"可能出售双倍价的未解锁物品":"可重选货品，修理独立计费");
        row[3]<<(r.classic?"可自由购买，也可不买直接离开":"限购一件，修理不限次，可直接离开");
        break;
    }
    for(int i=0;i<4;++i)top.center(x,y+(i+1)*step,row[i],i==3?Gold:i==0 && (n==Squall || n==Wreck)?Coral:Paper);
}
void View::manifest() const {
    const int mid=top.w/2;
    if(a.fitting())strip(Text("演练配置   /   ")<<a.loadoutName()<<"   仅限对练",false);
    else strip(a.training?"演练配置":"船队日志",!a.training);
    attributes(top,26,r.stats(),r.hp,nullptr,r.manaRules());
    const int y=top.h-104,size=lo(88,top.h-159);
    if(r.manaRules()) {
        const int spacing=(y-48)/4;
        top.center(mid,48+spacing/2-6,Text(r.spell().name)<<"   /   主动   L 预备",Sky);
        for(int k=0;k<3;++k)
            top.center(mid,48+spacing/2-6+(k+1)*spacing,Text()<<(k+1)*3<<" 蓝   "<<r.spell().lines[k],Paper);
    }else top.image(faces[r.captain],mid-size/2,48+(y-48-size)/2,size,size);
    top.center(mid,y,Text(captains[r.captain].trait)<<"  /  被动",CaptainInk[r.captain]);
    top.center(mid,y+18,r.passiveLine(),Paper);
    top.center(mid,y+36,r.bridgeLine(),Sky);
    int row=top.h-42;
    for(int i=0;i<4;++i) {
        int x=top.w*(i*2+1)/8;
        const Piece type=StatOrder[i];
        top.icon(type,x-12,row,22);
        top.text(x+3,row-6,Text("+")<<(r.manaRules() && type==Coin?r.coinBoost():r.segmentBonus(type)),Accent[type]);
    }
    if(a.fitting())top.center(mid,top.h-20,ds?"按 X 切换试装   B 返回，按 A 对练":"点切换试装，试用六组装备或恢复原装",Mint);
    else top.center(mid,top.h-20,r.manaRules()?"炮盾修每段加成，法力每战首段金币加成":"每段额外加成  /  同色连成一段加一次",Fog);
    if(!a.training && r.navRules() && a.sheet==a.pages()-1) {
        const int y=ds?30:52,step=ds?41:65;
        header(lower,ds?6:14,Text("战术与补给   ")<<a.sheet+1<<"/"<<a.pages());
        Text supply(r.supplyName());
        if(r.heirloom()>=0)supply<<"    预领，首领战 +3 蓝";
        else if(r.refit)supply<<"  "<<challenges[r.supply-1].effect;
        else if(r.supply==RepairKit)supply<<"    本海剩 "<<r.buoyLeft()<<"/"<<r.buoyCapacity();
        else if(r.supply==FreshDeck)supply<<"    首强与首领各 +"<<FlaskMana<<" 蓝";
        else if(r.supply==AdvancePay)supply<<"    出港已领 5 金";
        lower.center(lower.w/2,y,supply,Gold);
        for(int i=0;i<Courses;++i) {
            int line=y+23+i*step;
            const int id=classId(r.captain,i);
            const Subject& s=syllabus[id];
            Text name(s.title);
            if(r.course==i+1)name<<(r.stage==Fight && (r.practiced&(1u<<i))?" 已用":" 已装");
            lower.fill(12,line-5,lower.w-24,1,Edge);
            lower.text(13,line,name,r.course==i+1?Mint:Paper);
            lower.text(110,line,s.task,Sky);
            Text status;
            if(g.meta.knows(id))status<<"已学会";
            else if(g.meta.marks[id]>=s.marks)status<<"可研习";
            else status<<g.meta.marks[id]<<"/"<<s.marks<<((r.credited&(1u<<i))?" 本海已记":
                (r.practiced&(1u<<i))?" 胜后记":" 印");
            lower.text(13,line+17,status,Fog);
            lower.text(110,line+17,s.effect,Fog);
        }
        Text foot;
        if(r.trials) {
            for(int i=0;i<TrialCount;++i)if(r.trials&trialBit(i))foot<<challenges[i].title<<"  ";
            foot<<"每位首领 +"<<r.orderBonus()<<" 灯火";
        }else foot<<"每战首次触发所装战术，每海限记各一印";
        lower.center(lower.w/2,y+24+3*step,foot,r.trials?Gold:Fog);
        return;
    }
    header(lower,ds?6:14,Text("船员与遗物   ")<<a.sheet+1<<"/"<<a.pages());
    int found=0;
    for(int slot=0;slot<ItemCount;++slot) {
        int i=(r.unique&deepMask)?(slot+DeepStart)%ItemCount:slot;
        if(!r.has(i))continue;
        int j=found++-4*a.sheet;
        if(j<0 || j>=4)continue;
        const auto p=r.perkInfo(i);
        int y=(ds?23:42)+j*(ds?43:72);
        lower.fill(14,y,lower.w-28,1,Edge);
        itemArt(lower,i,31,y+(ds?20:34),ds?26:36);
        if(isPersonal(i)) {
            lower.text(54,y+(ds?5:17),p.name,CaptainInk[r.captain]);
            lower.text(54,y+(ds?21:37),Text(branchName(i))<<"流",Fog);
        }else if(isDeep(i)) {
            lower.text(54,y+(ds?5:17),p.name,Gold);
            lower.text(54,y+(ds?21:37),isCrew(i)?"深海船员":"深海遗物",Mint);
        }else lower.text(54,y+(ds?13:28),p.name,!isCrew(i)?Gold:Accent[p.color]);
        lower.text(137,y+(ds?5:17),p.line1,Paper);
        lower.text(137,y+(ds?21:37),p.line2,Fog);
    }
    if(!found)lower.center(lower.w/2,lower.h/2-28,"尚无船员或遗物，狩猎胜利后可招募",Fog);
}

void View::review() const {
    const Strike& s=a.strike;
    const auto& f=s.result;
    const int w=top.w,h=top.h,x=w/2;
    strip(Text("战报   第 ")<<r.round+int(f.instant)<<" 回合  "<<s.path.len<<" 格",!a.training);
    const int pitch=h>=283?41:31,base=h-2*pitch-54;
    ocean(26,base-26,sky(),true,r.enemy,false);
    const int cy=(base+26)/2;
    // Compress only contiguous tiles. A crab splits even two shots of
    // the same color into distinct, independently boosted segments.
    int groups=0;
    for(int j=0;j<s.path.len;++j)
        if(!j || s.before[s.path.cell[j]].type!=s.before[s.path.cell[j-1]].type)++groups;
    const int stepW=groups>3?32:44,width=groups*stepW+12;
    top.box({x-width/2,cy-15,width,30},Deep,Brass,5);
    int left=x-groups*stepW/2;
    for(int j=0;j<s.path.len;) {
        const Tile t=s.before[s.path.cell[j]];
        const int start=j++;
        while(j<s.path.len && s.before[s.path.cell[j]].type==t.type)++j;
        const bool crab=t.type==Crab;
        int center=left+stepW/2;
        if(start)top.diamond(left,cy,2,Brass);
        if(crab)top.icon(Crab,center,cy,22);
        else {
            top.icon(t.type,center-6,cy,groups>3?17:21);
            top.center(center+9,cy-6,Text()<<j-start,Accent[t.type]);
        }
        left+=stepW;
    }
    top.fill(0,base,w,h-base,Deep);
    top.edge(base);
    top.text(12,base+8,Text("船体 ")<<s.hp<<" → "<<f.hull,f.hull?Mint:Coral);
    top.right(w-12,base+8,Text(foes[r.enemy].name)<<" "<<s.life<<" → "<<f.foe,Coral);
    const char* const title[Report::Metrics]={"直伤","反击","护盾","受伤","修复","金币","法力"};
    const Ink colors[Report::Metrics]={Gold,Lilac,Sky,Coral,Mint,Gold,Sky};
    const int amounts[Report::Metrics]={f.hit,f.counter,f.shield,f.hurt,f.heal,f.coinDelta,f.nextMana-s.mana};
    for(int j=0;j<Report::Mana;++j) {
        int row=base+26+j/3*pitch;
        int left=7+(w-12)*(j%3)/3,width=(w-12)/3-3;
        bool active=amounts[j]!=0;
        top.plate({left,row,width,pitch-3},Panel,4);
        top.fill(left+2,row+4,2,pitch-11,active?colors[j]:Edge);
        top.text(left+11,row+pitch/2-8,title[j],active?Paper:Fog);
        Text value;
        if(j==Report::Income && amounts[j]>0)value<<"+";
        value<<amounts[j];
        int scale=active && textWidth(value)*2<=width-52?2:1;
        top.right(left+width-10,row+pitch/2-6*scale-2,value,active?colors[j]:Fog,scale);
    }
    Text note;
    if(f.instant)note<<"急修沙漏  修理不消耗回合，敌人未行动";
    else if(f.rescued)note<<"返魂钟生效，保留 10 点船体";
    else if(f.insured)note<<"海险契约生效，扣 10 金保留 6 船体";
    else if(f.raidCost)note<<"击退夜袭  来袭 -"<<f.raidCut<<"   退敌耗 "<<f.raidCost<<" 蓝   余 "<<f.nextMana;
    else if(f.cost) {
        note<<r.spell().name<<"  "<<spellTiers[f.spellTier()]<<"  法力 "<<s.mana<<" +"<<f.charge<<" -"<<f.cost;
        if(f.refund || f.pearl)note<<" 返 "<<f.refund+f.pearl;
        note<<"  余 "<<f.nextMana;
        if(!f.foe || !f.hull)note<<"  战后清空";
        else if(f.relief)note<<"  下笔盾 +"<<f.relief;
    }
    else if(s.bonusHp || s.bonusGold)note<<"战后另得   修复 +"<<s.bonusHp<<"    金币 +"<<s.bonusGold;
    else if(f.drained)note<<"水母吸潮恢复 "<<f.drained<<" 点，现有生命 "<<f.foe;
    else if(f.parried)note<<"反弹 "<<f.parried<<" 已计入反击，本回合格挡 "<<f.blocked;
    else if(f.deflected)note<<"化解 "<<f.deflected<<" 点来袭，另有护盾格挡 "<<f.blocked;
    else if(s.report.amount[Report::Counter][Report::StrongBlock])
        note<<"本笔连盾实挡 "<<f.blocked<<" 点，已计入额外 2 点反击";
    else if(f.convertedShield)note<<"铸甲师将 "<<f.overflow<<" 点溢出修理转为护盾";
    else if(f.reserve)note<<"蓄压舱保留 "<<f.reserve<<" 点护盾至下回合";
    else note<<"来袭 "<<f.incoming<<"   格挡 "<<f.blocked<<"   船体受伤 "<<f.hurt;
    top.center(x,h-20,note,Paper);
    header(lower,ds?7:14,Text("结算明细   ")<<a.sheet+1<<"/"<<a.pages());
    const int y=ds?26:42,step=(lower.h-y-(ds?43:69))/Report::PerPage;
    const int icons[Report::Metrics]={Shot,Shot,Ward,Crab,Fix,Coin,Coin};
    int line=-a.sheet*Report::PerPage;
    for(int j=0;j<Report::Metrics;++j)for(int sort=0;sort<3;++sort)for(int id=0;id<Report::Sources;++id) {
        const int amount=s.report.amount[j][id];
        if(!amount || sort!=(amount<0?2:id<ItemCount?1:0) || line>=Report::PerPage)continue;
        if(line++<0)continue;
        int row=y+(line-1)*step,center=row+(step-2)/2;
        lower.plate({9,row,lower.w-18,step-2},line%2?Panel:Sea,3);
        if(isPersonal(id))itemArt(lower,id,28,center,ds?22:30);
        else lower.icon(icons[j],28,center,ds?20:29);
        const char* label=j==Report::Mana && id==Report::Coins?"闪电金币":
            j==Report::Mana && id==Report::Tune?"首段强化":
            id==Report::Skill && r.course?syllabus[r.activeCourse()].title:s.report.label(id,r.captain,r.form);
        lower.text(50,center-6,label,Paper);
        lower.text(lower.w-128,center-6,title[j],colors[j]);
        const bool beneficial=(amount>0)!=(j==Report::Wound);
        lower.right(lower.w-23,center-6,Text(amount>0?"+":"")<<amount,beneficial?Mint:Coral);
    }
}
void View::menu() const {
    const int h=top.h,mid=top.w/2;
    switch(a.page) {
    case Page::Home:title();break;
    case Page::Logbook:logbook();break;
    case Page::Medals:medals();break;
    case Page::RouteDetails:details();break;
    case Page::Help:guide();break;
    case Page::Inventory:manifest();break;
    case Page::Review:review();break;
    case Page::Replay:replay();break;
    case Page::Archive:case Page::ConfirmImport:case Page::ConfirmExport: {
        const bool importing=a.page==Page::ConfirmImport,exporting=a.page==Page::ConfirmExport;
        const Game& show=importing?a.incoming:g;
        int base=h-93;
        outlook(0,base,0);
        top.edge(base);
        header(top,base+7,importing?(a.fromBackup?"恢复预览":"导入预览"):"本机存档");
        archiveInfo(top,base+29,21,show);
        if(importing) {
            header(lower,ds?10:28,"将被替换的进度");
            archiveInfo(lower,ds?35:70,ds?21:31,g);
            lower.center(lower.w/2,ds?113:193,"两份进度不会合并",Coral);
            lower.center(lower.w/2,ds?136:226,"确认后，上方存档会替换当前进度",Paper);
            lower.center(lower.w/2,ds?157:259,"当前进度将成为新的恢复点",Mint);
            lower.center(lower.w/2,ds?178:292,"沿用本机音乐和音效设置",Fog);
        }else if(exporting) {
            header(lower,ds?18:43,"导出到 SD 卡");
            int offset=ds?52:101,gap=ds?26:40;
            lower.center(lower.w/2,offset,"/3ds/MistHarbor/export.sav",Mint);
            lower.center(lower.w/2,offset+gap,"再次导出会替换上次的副本",Coral);
            lower.center(lower.w/2,offset+gap*2,"不会修改自动存档或恢复点",Paper);
            lower.center(lower.w/2,offset+gap*3,"如需导入，请将文件命名为 import.sav",Fog);
        }
        break;
    }
    case Page::Opponents: {
        const int base=h-108;
        ocean(0,base,sky(),true,r.enemy);
        top.edge(base);
        top.plate({mid-74,6,148,21},Deep,5);
        top.center(mid,10,Text(a.duel()?"对练 ":"一笔入门")<<(a.duel()?tides[a.practiceHigh]:"")<<"    "<<a.target/LessonPage+1<<"/2",Gold);
        const int side=r.choice[r.day];
        top.center(mid,base+10,Text(foes[r.enemy].name)<<"   生命 "<<r.life<<"   攻击 "
            <<r.openingAttack(side,0)<<"/"<<r.openingAttack(side,1)<<"/"<<r.openingAttack(side,2),Coral);
        top.center(mid,base+32,a.duel()?r.tactic(r.enemy):"从甲板蟹旁的火炮起手，练习换色续连",Paper);
        top.center(mid,base+56,Text(captains[r.captain].name)<<"    船体 "<<r.hp<<"    船员与遗物 "<<r.count()<<" 件",Mint);
        if(a.target==DrawSlot)
            top.center(mid,base+81,ds?"A 对练   R 再抽   X 换海况":"点对练开始，也可再抽一签",Gold);
        else if(a.duel())top.center(mid,base+81,Text(a.loadoutName())<<(r.bossBoost()?"  黑潮 +4  ":"   ")<<
            (ds?"Y 配置，按 X 切换试装":"点演练配置可试装联动"),a.loadout?Mint:Fog);
        else top.center(mid,base+81,"点跟连逐格练习，点示例看完整路线",Fog);
        break;
    }
    case Page::Select: {
        int base=h-102;
        ocean(0,base-22,(a.training?a.duel() && a.practiceHigh==BlackTide:a.hard==BlackTide)?4:0,true);
        Stats stats=a.duel()?r.stats():a.training?Stats{}:a.game.meta.opening();
        attributes(top,base-22,stats,a.duel()?r.hp:a.studying(LongChain)?16:a.training?10:stats.hull);
        top.plate({mid-82,9,164,22},Deep,5);
        const int style=a.game.meta.selected[a.who];
        Text title(a.training?"甲板演练  /  选择船长":"选择船长");
        if(!a.training && style)title<<"  /  "<<syllabus[classId(a.who,style-1)].title;
        top.center(mid,14,title,Gold);
        top.edge(base);
        top.center(mid,base+9,Text(captains[a.who].trait)<<"  /  被动",CaptainInk[a.who]);
        top.center(mid,base+27,Text(ability(a.who,a.chosenForm(a.who)).name)<<"  /  主动   3 · 6 · 9 法力",Gold);
        top.center(mid,base+47,captains[a.who].desc,Paper);
        top.center(mid,base+65,captains[a.who].bridge,Mint);
        if(a.duel())top.center(mid,base+83,Text(tides[a.practiceHigh])<<"  /  "<<foes[r.enemy].name<<"   对练一场",Fog);
        else if(a.training)top.center(mid,base+83,Text()<<a.exercise+1<<"/3  "<<exerciseName[a.exercise]
            <<(ds?"    左右换课   X 对练":"    点换课或对手"),Sky);
        else top.center(mid,base+83,a.hard==BlackTide?
            "黑潮  /  每海两胜削弱首领，中后段强敌有增援":a.hard?
            "涨潮  /  第二关起强敌有成长，通关多得 4 灯火":"平潮  /  三段航程，从白帆湾启航",Fog);
        break;
    }
    case Page::DeckChoice:combat(false);board();break;
    case Page::Lighthouse:case Page::FlagConfirm:orders();break;
    case Page::MixColor:case Page::StockChoice:
    case Page::Arts:case Page::ArtConfirm:
    case Page::Folio:case Page::Trials:case Page::Refits:case Page::Academy:case Page::Port:case Page::Codex:case Page::Supplies:case Page::Contracts:case Page::PayConfirm:case Page::LightConfirm:
    case Page::RestArea:case Page::Tuning:case Page::LeaveConfirm:facilities();break;
    case Page::Paused: case Page::Retire:
        strip(a.training?"甲板演练":r.stage==Camp?ports[r.sector()]:r.water(),!a.training);
        ocean(26,h-105,sky(),true);
        pageTitle(top,h-64,a.page==Page::Retire?"放弃航程":"暂时停船");
        if(a.duel())top.center(mid,h-26,Text(foes[r.enemy].name)<<"    已出手 "<<r.turns<<" 次    应对 "<<a.responses<<"/"<<a.warnings,Mint);
        else badgeLine(top,h-26,r.hp,r.maxhp,r.stars,r.count());
        if(a.page==Page::Retire) {
            lower.center(lower.w/2,lower.h/2-58,"确定结束这次航行？",Coral);
            lower.center(lower.w/2,lower.h/2-33,Text("带回 ")<<r.stars<<" 灯火，余金不兑换，不能续玩",Paper);
        }
        break;
    default:break;
    }
}

void View::voyage() const {
    const int h=top.h,w=top.w,mid=w/2;
    const Stage stage=r.stage;
    if(stage==Camp){camp();return;}
    if(stage==Fight || stage==Prize) {
        combat(stage==Prize);
        if(stage==Fight && a.comparing) {
            header(lower,ds?5:11,a.options.hasCommission()?"战术比较   /   赢下本场才计入委托":"战术比较   /   本笔不含战后奖励");
            const char* title[]={"路线","敌人失血","余下船体",r.manaRules()?"剩余法力":"金币变化"};
            for(int i=0;i<4;++i)lower.center(lower.w*(2*i+1)/8,ds?25:42,title[i],Fog);
        }else if(stage==Fight)board();
        else lower.center(lower.w/2,ds?8:17,prizeLine(r,a.strike,g.meta),Gold);
        return;
    }
    if(stage==End) {
        if(a.strike.shown)combat(true);
        else {
            ocean(0,h-80,0,true);
            logTitle(top,"返航","本次航行结束");
        }
        int y=ds?8:18;
        const int x=lower.w/2;
        pageTitle(lower,y,r.win?"凯旋归港":r.hp?"平安返港":"雾海折戟",r.win?Gold:Paper);
        if(r.tasks.completed()) {
            Text awarded;
            if(r.tasks.fresh(2) && g.meta.sealsFor(r.captain,r.task())==7)
                awarded<<"获得称号  "<<missions[r.task()].honor[r.captain];
            else awarded<<"交付 "<<r.tasks.completed()<<" 项    已含 +"<<r.tasks.completed()*TaskPay<<" 灯火";
            if(r.stamps)awarded<<"   传承 +"<<bitCount(r.stamps)<<" 印";
            lower.center(x,y+(ds?31:41),awarded,Mint);
        }else if(r.stamps) {
            Text seals("本局新增 ");
            seals<<bitCount(r.stamps)<<" 印    港口可查看传承";
            lower.center(x,y+(ds?31:41),seals,Mint);
        }else if(a.strike.shown && r.win)lower.center(x,y+(ds?31:41),prizeLine(r,a.strike,g.meta),Mint);
        else lower.center(x,y+(ds?31:41),Text("航点 ")<<r.day+1<<"/"<<r.stops()<<"   "<<r.water(),Fog);
        int row=ds?59:93;
        stat(lower,lower.w/8,row,"胜场",r.fights,Mint,!ds);
        stat(lower,lower.w*3/8,row,"破蟹",r.slain,Coral,!ds);
        stat(lower,lower.w*5/8,row,"最长连线",r.longest,Sky,!ds);
        stat(lower,lower.w*7/8,row,"最高伤害",r.bestDamage,Gold,!ds);
        Text income;
        if(!r.win && r.hp)income<<"主动放弃，余金不兑换";
        else income<<"余金 "<<r.gold<<"   兑换灯火 +"<<r.converted<<"   本局与通关 +"<<r.payout-r.converted;
        lower.center(x,ds?98:163,income,Paper);
        int line=ds?119:195;
        lower.icon(5,x-81,line+10,27);
        lower.center(x+10,line,Text("灯火 +")<<r.payout,Gold,2);
        const int flags=r.tasks.spending(),net=r.payout-r.lightSpent-flags;
        Text balance;
        if(flags)balance<<"刷新 "<<r.lightSpent<<"  战旗 "<<flags<<"   净得 ";
        else balance<<"刷新已花 "<<r.lightSpent<<"    本局净得 ";
        balance<<(net>=0?"+":"")<<net<<"    余额 "<<g.meta.light;
        lower.center(x,line+(ds?32:43),balance,Paper);
        Text note;
        if(!r.win)note<<"灯火可用于港口建设、战术研习和刷新";
        else if(r.trials)note<<"试炼 "<<bitCount(r.trials)<<" 项    已含 +"<<Sectors*r.orderBonus()<<" 灯火    可在港口改装";
        else {
            note<<tides[r.hard]<<" · "<<captains[r.captain].name<<"勋章    ";
            if(r.dark())note<<"含黑潮奖励 +12 灯火";
            else if(r.hard==High)note<<"涨潮 +4，黑潮已解锁";
            else note<<"涨潮已解锁";
        }
        lower.center(x,line+(ds?51:77),note,r.win?Gold:Fog);
        return;
    }
    if(stage==Chart) {
        strip(Text(r.dark()?"黑潮 ":r.risingTide()?"涨潮 ":"第 ")<<r.sector()+1<<" 段  "<<regions[r.sector()]);
        ocean(26,h-130,sky(),true);
        if(r.navRules() && (r.supply>=FreshDeck || r.course || r.trials || r.refit)) {
            top.plate({w-123,32,116,42},Deep,5);
            Text rig;
            if(r.trials)rig<<"试炼 "<<bitCount(r.trials)<<"  ";
            rig<<(r.course?syllabus[r.activeCourse()].title:r.trials?"项":"未装备战术");
            top.center(w-65,38,rig,r.trials?Gold:r.course?Mint:Fog);
            Text stock;
            if(r.refit && r.supply==AdvancePay)stock<<(r.elitesCleared()?"悬赏已领":r.sector()==2?"首强 +3 金":"首强 +2 金");
            else if(r.refit)stock<<r.supplyName();
            else if(r.supply==RepairKit)stock<<"浮舱 "<<r.buoyLeft()<<"/"<<r.buoyCapacity();
            else if(r.supply==FreshDeck)stock<<(r.atGate() || r.elitesCleared()?"首领战":"首强与首领")<<" +"<<FlaskMana<<" 蓝";
            else if(r.gateCargo(2))stock<<"首炮伤+"<<GatePowder<<" 蓝+3";
            else if(r.gateCargo(3))stock<<"次回合盾+"<<GateShield<<" 蓝+3";
            else if(r.convoyRules() && r.tasks.firstPrize()>=2)stock<<(r.tasks.firstPrize()==2?"首领战火药":"首领战盾板");
            else if(r.bindingMana())stock<<"首领战 +"<<r.bindingMana()<<" 蓝";
            else stock<<r.supplyName();
            top.center(w-65,56,stock,Sky);
        }
        if(r.anchorLevel()) {
            top.plate({7,32,96,42},Deep,5);
            top.center(55,38,Text("首领血量 +")<<r.anchorHull(),Gold);
            const int each=r.guardianBoost();
            if(each)top.center(55,56,Text("首领每击 +")<<each,Coral);
            else top.center(55,56,Text("次击落锚 +")<<r.anchorBonus(3,1),Coral);
        }else if(r.raid(10,1) && r.escorts()) {
            top.plate({7,32,96,42},Deep,5);
            top.center(55,38,Text("护航强敌 ")<<r.escorts(),Gold);
            top.center(55,56,Text("每蟹甲 +")<<r.escortArmor(),Coral);
        }else if(r.dark() || (r.atGate() && r.clawSupport())) {
            top.plate({7,32,96,42},Deep,5);
            const auto reinforcements=r.reinforcement();
            if(reinforcements.level && !r.atGate() && r.elitesCleared()<5)
                top.center(55,38,Text("强敌增援甲 ")<<reinforcements.armor,Coral);
            else if(r.clawSupport())top.center(55,38,Text("巨钳生命 +")<<ClawLife*r.clawSupport(),Coral);
            else if(r.elitesCleared()>EliteTarget)top.center(55,38,Text("已胜强敌 ")<<r.elitesCleared(),Gold);
            else top.center(55,38,Text("强敌 ")<<r.elitesCleared()<<"/2",Gold);
            if(r.bossBoost())top.center(55,56,Text("首领每击 +")<<r.guardianBoost(),Coral);
            else if(r.clawSupport())top.center(55,56,Text("巨钳每击 +")<<ClawAttack*r.clawSupport(),Coral);
            else top.center(55,56,"首领已削弱",Mint);
        }else if(r.risingTide() && r.sector() && !r.atGate()) {
            for(int lane=0;lane<r.lanes();++lane)if(r.route[r.day][lane]==Elite) {
                const auto wave=r.reinforcement(r.lineup[r.day][lane]);
                if(!wave.life)break;
                top.plate({7,32,148,42},Deep,5);
                top.center(81,38,Text("本海第 ")<<r.elitesCleared()+1<<" 场强敌",Gold);
                top.center(81,56,Text("已含 血 +")<<wave.life<<"  攻 +"<<wave.attack,Coral);
                break;
            }
        }
        top.edge(h-104);
        badgeLine(top,h-95,r.hp,r.maxhp,r.stars,r.count());
        Text preview;
        if(r.kit)preview<<(r.kit==PowderKit?"下战首段炮 +6":"下战首轮盾 +8")<<"   ";
        bool warn=false;
        if(r.risksClaw() || r.lastHunt() || r.warnsAnchor() || r.warnsRaid())for(int i=0;i<r.lanes();++i)warn|=r.route[r.day][i]==Elite;
        if(warn && r.warnsAnchor()) {
            preview<<"再胜强敌，首领血+"<<r.anchorLife();
            if(r.nextAnchorAttack())preview<<" 每击+"<<r.nextAnchorAttack();
            preview<<" 次击另+"<<r.anchorDamage();
        }else if(warn && r.warnsRaid()) {
            const int each=r.lastHunt()?r.fifthIncrease():int(r.dark());
            if(r.convoyRules()){
                preview<<"胜后";
                if(each)preview<<" 终王攻+"<<each;
                preview<<" 夜袭-"<<r.raidStep()<<" 需蓝-1 蟹甲-"<<(r.dark()?2:1);
            }else{
                preview<<"再胜强敌，终王";
                if(each)preview<<"每击 +"<<each<<"  ";
                preview<<"夜袭 -"<<r.raidStep();
            }
        }else if(warn && r.lastHunt()) {
            preview<<"第五场强敌获胜，"<<(r.risksClaw()?"巨钳血+12":"首领")<<"每击 +"<<r.fifthIncrease();
        }else if(warn) {
            preview<<"再胜强敌，巨钳血+"<<ClawLife<<" 每击+"<<ClawAttack;
            if(r.promised>=0)preview<<"  预留"<<perks[r.promised].name;
        }
        else if(r.atGate() && r.anchorLevel())
            preview<<"次击落锚 +"<<r.anchorBonus(3,1)<<"，三修或四盾可解";
        else if(r.raid(10,1)) {
            preview<<"次击夜袭 +"<<r.raid(10,1)<<"  留 "<<r.raidNeed()<<" 蓝抵消";
            if(r.raidCost())preview<<"  耗 "<<r.raidCost()<<" 蓝";
        }
        else if(r.trialRules() && r.hard && r.atGate() && r.elitesCleared()==5)
            preview<<"已胜五场强敌，首领每击含额外 +"<<FifthAttack;
        else if(r.promised>=0)preview<<"下港预留  "<<perks[r.promised].name;
        else if(r.navRules() && r.dark() && r.sector()==2 && r.elitesCleared()>=EliteTarget) {
            bool risky=false;
            for(int i=0;i<r.lanes();++i)risky|=r.route[r.day][i]==Elite;
            if(risky)preview<<"再胜强敌，终王每击 +1";
            else preview<<"终王每击 +"<<r.pursuit()<<"   三金或施法退潮";
        }
        else if(r.sector()==2)preview<<"关底  夜潮之主";
        else preview<<"过关后靠港  "<<ports[r.sector()];
        top.center(mid,h-76,preview,warn?Coral:r.promised>=0?Sky:Gold);
        const int y=h-41,spots=r.leg(),pitch=(w-54)/(spots-1);
        const int start=r.sector()*spots;
        for(int j=0;j<spots;++j) {
            const int x=mid+((2*j-spots+1)*pitch)/2,i=start+j;
            if(j+1<spots)for(int d=12;d<pitch-10;d+=5)top.fill(x+d,y,3,2,i<r.day?Mint:Edge);
            if(i<r.day) {
                top.diamond(x,y,9,Mint);
                top.diamond(x,y,7,Sea);
                top.diamond(x,y,3,Mint);
            }else if(i==r.day)wheel(top,x,y,14,Gold);
            else if(j==spots-1)top.icon(11,x,y,21);
            else if(r.route[i][0]==Market || r.route[i][1]==Market || (!r.classic && r.route[i][2]==Market))
                top.icon(9,x,y,18);
            else {top.diamond(x,y,6,Edge);top.diamond(x,y,4,Sea);}
            top.center(x,y+17,Text()<<i+1,i<=r.day?Paper:Fog);
        }
        Text caption(r.water());
        caption<<"   /   "<<(r.day+1==r.stops()?"最后一战":
            r.atGate()?"守关首领":r.lanes()==1?"前往下一战":r.lanes()==3?"航道三选一":"选择航道");
        if(r.canSign())caption<<"   /   可接灯塔委托";
        else if(r.task()) {
            caption<<"   /   ";
            if(r.tasks.ready(r.sector()))caption<<"击败首领交付";
            else if(r.atGate())caption<<"委托未达成";
            else caption<<(r.flag(r.task())?missions[r.task()].flag:"已接委托");
        }
        header(lower,ds?10:21,caption);
        return;
    }
    strip(r.water());
    int scene=stage==Storm?3:stage==Salvage?2:0;
    if(stage==Trade || stage==Dock || stage==SignalTower)
        outlook(26,h-125,stage==Dock?2:stage==SignalTower?1:0);
    else ocean(26,h-125,scene,true);
    top.edge(h-99);
    if(stage==Trade)insuranceNotice();
    pageTitle(top,h-85,locations[r.node()]);
    top.center(mid,h-50,locationHint(r),Fog);
    badgeLine(top,h-24,r.hp,r.maxhp,r.stars,r.count());
}
} // namespace mh
